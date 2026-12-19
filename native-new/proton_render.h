// Native GLES2 scene renderer. UI is composited separately at device resolution.
struct RenderConfig {
 int fps=60, resolution=100, texture=1024, shadow=1024, shadowDistance=28, reflect=100, aniso=2,historyMiB=256,reflectionHz=30;
 bool fpsDisplay=false,vsync=true,nearest=false,fb16=false,fakeShadow=true,reflection=true,mips=true,tex16=false,sky=true,clouds=true,planarWater=true,turboCloudCache=false,diskHistory=true,adaptiveFPS=false,advancedCulling=true,backfaceCulling=true,diskGeometry=true,compactModels=true;
 J json() const {J j=J::object();
#define SET(k) j[#k]=k
 SET(fps);SET(resolution);SET(texture);SET(shadow);SET(shadowDistance);SET(reflect);SET(aniso);SET(fpsDisplay);SET(vsync);SET(nearest);SET(fb16);SET(fakeShadow);SET(reflection);SET(mips);SET(tex16);SET(sky);SET(clouds);SET(planarWater);SET(turboCloudCache);SET(diskHistory);SET(adaptiveFPS);SET(advancedCulling);SET(backfaceCulling);SET(historyMiB);SET(diskGeometry);SET(compactModels);SET(reflectionHz);
#undef SET
 return j;}
 void load(const J&j){
#define I(k,lo,hi) k=int(clamp(j.get(#k).number(k),lo,hi))
#define B(k) k=j.get(#k).boolean(k)
 I(fps,0,200);I(resolution,25,150);I(texture,256,2048);I(shadow,0,2048);I(shadowDistance,14,80);I(reflect,50,200);I(aniso,0,8);I(historyMiB,96,2048);I(reflectionHz,0,60);
 B(fpsDisplay);B(vsync);B(nearest);B(fb16);B(fakeShadow);B(reflection);B(mips);B(tex16);B(sky);B(clouds);B(planarWater);B(turboCloudCache);B(diskHistory);B(adaptiveFPS);B(advancedCulling);B(backfaceCulling);B(diskGeometry);B(compactModels);
#undef I
#undef B
 }
 void preset(int i){int f=fps;bool show=fpsDisplay,sync=vsync,disk=diskHistory,ac=advancedCulling,bc=backfaceCulling,dg=diskGeometry,cm=compactModels;int mem=historyMiB,rhz=reflectionHz;*this=RenderConfig();fps=f;fpsDisplay=show;vsync=sync;diskHistory=disk;historyMiB=mem;advancedCulling=ac;backfaceCulling=bc;diskGeometry=dg;compactModels=cm;reflectionHz=rhz;
  if(i==0){resolution=75;texture=512;shadow=0;reflection=false;planarWater=false;aniso=0;clouds=false;fb16=true;}
  if(i==2){resolution=100;texture=2048;shadow=2048;shadowDistance=50;aniso=4;}
 }
};
C envColor(const J& j,const char* key,unsigned fallback){auto s=j.get(key).str();return s.size()==7&&s[0]=='#'&&s.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos?rgb(std::strtoul(s.c_str()+1,nullptr,16)):rgb(fallback);}
float envNum(const J&j,const char*k,float d,float lo,float hi){return clamp(float(j.get(k).number(d)),lo,hi);}
M inverseMatrix(const M&m){float a[4][8]{};for(int i=0;i<4;i++){for(int k=0;k<4;k++)a[i][k]=m.m[k*4+i];a[i][4+i]=1;}
 for(int i=0;i<4;i++){int p=i;for(int j=i+1;j<4;j++)if(fabsf(a[j][i])>fabsf(a[p][i]))p=j;if(fabsf(a[p][i])<1e-9f)return M::identity();for(int k=0;k<8;k++)std::swap(a[p][k],a[i][k]);float v=a[i][i];for(int k=0;k<8;k++)a[i][k]/=v;for(int j=0;j<4;j++)if(j!=i){float x=a[j][i];for(int k=0;k<8;k++)a[j][k]-=x*a[i][k];}}
 M r;for(int i=0;i<4;i++)for(int k=0;k<4;k++)r.m[k*4+i]=a[i][k+4];return r;}
struct EnvironmentRender{
 C zen,horizon,ground,sunColor,fogColor;V3 sun,eye;float cloud=0.55f,cloudSpeed=.3f,sunSize=1,exposure=1,daylight=1,fog=0,fogNear=12,fogFar=70,stars=0,brightness=1,contrast=1,saturation=1,vignette=0,grain=0,scan=0,poster=0;bool sky=true,clouds=true,sunEnabled=true;
 EnvironmentRender(const J&j,const RenderConfig&cfg,float time,V3 camera):eye(camera){
  zen=envColor(j,"zenith",0x296bc9);horizon=envColor(j,"horizon",0xc2dbf5);ground=envColor(j,"ground",0x5d6670);sunColor=envColor(j,"sunColor",0xffedc9);fogColor=envColor(j,"fogColor",0xc2dbf5);
  cloud=envNum(j,"clouds",.60f,0,1);cloudSpeed=envNum(j,"cloudSpeed",.3f,0,3);sunSize=envNum(j,"sunSize",1,0,8);exposure=envNum(j,"exposure",1,.1f,3);
  float alt=envNum(j,"sunElevation",48,-85,85),azi=envNum(j,"sunAzimuth",47,-360,360);
  if(j.get("dayNight").boolean(false)){float hour=fmodf(envNum(j,"dayStart",12,0,24)+time*24/envNum(j,"dayLength",180,10,86400),24);alt=75*sinf((hour-6)*PI/12);azi=hour*15;}
  alt*=PI/180;azi*=PI/180;sun=unit({cosf(alt)*sinf(azi),sinf(alt),cosf(alt)*cosf(azi)});daylight=clamp((sun.y+.12f)*3.5f,envNum(j,"nightBrightness",.12f,.03f,.5f),1.f);
  sky=cfg.sky&&j.get("skyEnabled").boolean(true);clouds=cfg.clouds&&j.get("cloudsEnabled").boolean(true);sunEnabled=j.get("sunEnabled").boolean(true);
  stars=j.get("starsEnabled").boolean(true)?std::max(envNum(j,"stars",0,0,1),clamp(1-daylight,0,1)):0;fog=j.get("fog").boolean(false)?envNum(j,"fogDensity",.5f,0,1):0;fogNear=envNum(j,"fogStart",30,0,2000);fogFar=std::max(fogNear+1,envNum(j,"fogEnd",140,1,4000));
  auto style=j.get("graphicsStyle").str("off");
  if(style=="cinematic"){contrast=1.13;saturation=.9;vignette=.32f;}else if(style=="ps2"){contrast=1.12;saturation=.82;poster=32;scan=.06;}else if(style=="ps1"){contrast=1.08;saturation=.82;poster=16;grain=.025;scan=.1;}else if(style=="retro"){contrast=1.15;saturation=1.22;poster=12;scan=.15;grain=.035;}
  if(j.get("postEnabled").boolean(true)){brightness=1+envNum(j,"brightness",0,-.5f,.5f);contrast=envNum(j,"contrast",contrast,.2f,2);saturation=envNum(j,"saturation",saturation,0,2);vignette=envNum(j,"vignette",vignette,0,1);grain=envNum(j,"grain",grain,0,.25);scan=envNum(j,"scanlines",scan,0,.5);poster=envNum(j,"colorLevels",poster,0,64);}else{brightness=contrast=saturation=1;vignette=grain=scan=poster=0;}
 }
};
struct RenderTarget {
 GLuint fb=0,tex=0,depth=0;int w=0,h=0;bool low=false;
 void reset(){if(fb)glDeleteFramebuffers(1,&fb);if(tex)glDeleteTextures(1,&tex);if(depth)glDeleteRenderbuffers(1,&depth);fb=tex=depth=0;w=h=0;}
 bool ensure(int a,int b,bool rgb16){if(fb&&w==a&&h==b&&low==rgb16)return true;reset();w=a;h=b;low=rgb16;
 glGenTextures(1,&tex);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex);GLenum fmt=low?GL_RGB:GL_RGBA;glTexImage2D(GL_TEXTURE_2D,0,fmt,w,h,0,fmt,low?GL_UNSIGNED_SHORT_5_6_5:GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glGenFramebuffers(1,&fb);glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);glGenRenderbuffers(1,&depth);glBindRenderbuffer(GL_RENDERBUFFER,depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,w,h);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);bool ok=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;glBindFramebuffer(GL_FRAMEBUFFER,0);if(!ok)reset();return ok;}
};
struct LitVert {V3 p,n;C c;float u,v;V3 tangent;float tangentSign;};
struct SceneLight {V3 p;C color;float range=0,power=1;};
struct MaterialMaps {std::array<GLuint,5> id{};};
// Conservative homogeneous frustum test. A box crossing any plane is kept.
static bool clipVisible(const M&m,V3 lo,V3 hi){
 unsigned outside=63;
 for(int i=0;i<8&&outside;i++){
  V3 q{(i&1)?hi.x:lo.x,(i&2)?hi.y:lo.y,(i&4)?hi.z:lo.z};
  float x=m.m[0]*q.x+m.m[4]*q.y+m.m[8]*q.z+m.m[12],y=m.m[1]*q.x+m.m[5]*q.y+m.m[9]*q.z+m.m[13],z=m.m[2]*q.x+m.m[6]*q.y+m.m[10]*q.z+m.m[14],w=m.m[3]*q.x+m.m[7]*q.y+m.m[11]*q.z+m.m[15];
  float eps=1e-4f*(1+fabsf(w));unsigned flags=(x < -w-eps?1:0)|(x > w+eps?2:0)|(y < -w-eps?4:0)|(y > w+eps?8:0)|(z < -w-eps?16:0)|(z > w+eps?32:0);outside&=flags;
 }return outside==0;
}
// Six homogeneous clip planes calculated once per pass. Positive/negative
// support vertices give conservative outside/inside tests; no perspective divide.
struct FrustumPlanes {
 struct Plane {float x,y,z,w;};std::array<Plane,6> planes{};Plane clipW{};
 explicit FrustumPlanes(const M&m){clipW={m.m[3],m.m[7],m.m[11],m.m[15]};for(int i=0;i<6;i++){int row=i/2;float sign=i%2?-1.f:1.f;planes[i]={m.m[3]+sign*m.m[row],m.m[7]+sign*m.m[4+row],m.m[11]+sign*m.m[8+row],m.m[15]+sign*m.m[12+row]};}}
 int classify(V3 lo,V3 hi)const{if(!std::isfinite(lo.x+lo.y+lo.z+hi.x+hi.y+hi.z))return 0;float ax=std::max(fabsf(lo.x),fabsf(hi.x)),ay=std::max(fabsf(lo.y),fabsf(hi.y)),az=std::max(fabsf(lo.z),fabsf(hi.z));float eps=1e-4f*(1+fabsf(clipW.x)*ax+fabsf(clipW.y)*ay+fabsf(clipW.z)*az+fabsf(clipW.w));bool inside=true;for(auto&p:planes){float positive=p.x*(p.x>=0?hi.x:lo.x)+p.y*(p.y>=0?hi.y:lo.y)+p.z*(p.z>=0?hi.z:lo.z)+p.w;float negative=p.x*(p.x>=0?lo.x:hi.x)+p.y*(p.y>=0?lo.y:hi.y)+p.z*(p.z>=0?lo.z:hi.z)+p.w;float safe=eps+1e-6f*(fabsf(p.x)*ax+fabsf(p.y)*ay+fabsf(p.z)*az+fabsf(p.w));if(positive < -safe)return -1;if(!(negative>safe))inside=false;}return inside?1:0;}
};
struct Batch {int start,count;GLuint tex;int material;bool cast,transparent;float roughness,metal;MaterialMaps maps{};bool receive=true;float reflect=.12f,tx=1,ty=1,glass=.2f,waveHeight=.16f,waveSpeed=1,waveLength=1,waveDir=0,waveFoam=1,groundDetail=0;V3 center{},lo{},hi{};GLuint vbo=0;bool backface=false;int cacheTex=-1;};
// Derived world-space geometry, never project data. Binary cache is ABI/version
// specific and contains no GPU handles. CPU staging can be uploaded from mmap.
struct DiskMeshCache{
 struct Record{uint64_t magic,key;uint32_t verts,parts,stride,metaStride,crc,reserved;};
 struct Part{uint32_t start,count;int32_t material,texIndex;uint32_t transparent;float rough,metal;V3 center,lo,hi;};
 static constexpr uint64_t magic=0x31314d48534e5450ULL;
 static constexpr size_t maxRecord=24u*1024*1024,maxFiles=4096,reserve=256u*1024*1024,frameWrites=12u*1024*1024;
 struct Entry{size_t size;uint64_t stamp;};
 struct Read{std::unique_ptr<pio::MappedFile> file;Record header{};const unsigned char* meta=nullptr;const void* verts=nullptr;};
 std::string folder;std::map<uint64_t,Entry> files;size_t bytes=0,budget=0,writtenFrame=0;uint64_t stamp=0,hits=0,misses=0,writes=0,evicted=0,invalid=0,readBytes=0,writeBytes=0;bool enabled=true;
 std::string path(uint64_t key)const{char n[32];snprintf(n,sizeof(n),"%016llx.pmesh",(unsigned long long)key);return folder+"/"+n;}
 void open(const std::string&dir){folder=dir;files.clear();bytes=stamp=0;std::error_code ec;std::filesystem::create_directories(folder,ec);if(ec)return;
  struct Found{uint64_t key;size_t bytes;std::filesystem::file_time_type time;};std::vector<Found> found;
  for(std::filesystem::directory_iterator it(folder,ec),end;!ec&&it!=end;it.increment(ec)){auto n=it->path().filename().string();if(n.size()==26&&n.substr(16)==".pmesh.tmp"&&n.substr(0,16).find_first_not_of("0123456789abcdef")==std::string::npos){std::filesystem::remove(it->path(),ec);ec.clear();continue;}if(n.size()!=22||n.substr(16)!=".pmesh"||n.substr(0,16).find_first_not_of("0123456789abcdef")!=std::string::npos||it->is_symlink(ec)||!it->is_regular_file(ec))continue;auto size=it->file_size(ec);if(ec){ec.clear();continue;}if(size<sizeof(Record)||size>maxRecord){std::filesystem::remove(it->path(),ec);ec.clear();continue;}auto t=it->last_write_time(ec);if(ec){ec.clear();t={};}found.push_back({std::strtoull(n.substr(0,16).c_str(),nullptr,16),size_t(size),t});}
  std::sort(found.begin(),found.end(),[](const Found&a,const Found&b){return a.time<b.time;});for(auto&x:found){files[x.key]={x.bytes,++stamp};bytes+=x.bytes;}
 }
 bool erase(uint64_t key){auto i=files.find(key);if(i==files.end())return true;std::error_code ec;std::filesystem::remove(path(key),ec);if(ec)return false;bytes-=i->second.size;files.erase(i);return true;}
 bool trim(size_t cap,size_t limit=maxFiles){while(bytes>cap||files.size()>limit){if(files.empty())return bytes<=cap;auto i=std::min_element(files.begin(),files.end(),[](const auto&a,const auto&b){return a.second.stamp<b.second.stamp;});if(!erase(i->first))return false;evicted++;}return true;}
 void configure(bool on,size_t cap){enabled=on;budget=cap;if(!folder.empty())trim(cap);}
 void beginFrame(){writtenFrame=0;}
 void clear(){trim(0);}
 size_t availableBudget()const{if(folder.empty())return 0;std::error_code ec;auto s=std::filesystem::space(folder,ec);if(ec)return 0;uint64_t available=s.available;return std::min<uint64_t>(budget,available+bytes>reserve?available+bytes-reserve:0);}
 static uint32_t crc(const void*data,size_t n,uint32_t seed=0){return uint32_t(crc32(seed,static_cast<const unsigned char*>(data),uInt(n)));}
 bool load(uint64_t key,Read&out,size_t maxVertices){if(!enabled||folder.empty())return false;auto i=files.find(key);if(i==files.end()){misses++;return false;}
  auto f=std::make_unique<pio::MappedFile>(path(key),maxRecord);auto b=f->view;Record h{};bool ok=b.size()>=sizeof(h);if(ok)memcpy(&h,b.data(),sizeof(h));
  size_t meta=size_t(h.parts)*sizeof(Part),vert=size_t(h.verts)*sizeof(LitVert);ok=ok&&h.magic==magic&&h.key==key&&h.stride==sizeof(LitVert)&&h.metaStride==sizeof(Part)&&h.parts>0&&h.parts<=4096&&h.verts>0&&h.verts<=1800000&&sizeof(h)+meta+vert==b.size();
  if(ok)ok=crc(b.data()+sizeof(h),meta+vert)==h.crc;
  size_t running=0;for(uint32_t j=0;ok&&j<h.parts;j++){Part p{};memcpy(&p,b.data()+sizeof(h)+j*sizeof(p),sizeof(p));ok=p.start==running&&p.count>0&&p.count%3==0&&p.count<=h.verts-running&&p.material>=0&&p.material<=7&&p.transparent<=1&&std::isfinite(p.rough+p.metal+p.center.x+p.center.y+p.center.z+p.lo.x+p.lo.y+p.lo.z+p.hi.x+p.hi.y+p.hi.z)&&p.lo.x<=p.hi.x&&p.lo.y<=p.hi.y&&p.lo.z<=p.hi.z;running+=p.count;}
  if(!ok||running!=h.verts){f.reset();erase(key);invalid++;misses++;return false;}
  if(h.verts>maxVertices){misses++;return false;}i=files.find(key);if(i!=files.end())i->second.stamp=++stamp;std::error_code ec;std::filesystem::last_write_time(path(key),std::filesystem::file_time_type::clock::now(),ec);
  hits++;readBytes+=b.size();out.header=h;out.meta=b.data()+sizeof(h);out.verts=b.data()+sizeof(h)+meta;out.file=std::move(f);return true;
 }
 bool store(uint64_t key,const std::vector<LitVert>&v,const std::vector<Batch>&b,size_t first){if(!enabled||folder.empty()||v.empty()||v.size()>1800000||b.size()<=first||b.size()-first>4096||files.count(key))return false;
  std::vector<Part> parts;parts.reserve(b.size()-first);size_t running=0;
  for(size_t j=first;j<b.size();j++){const auto&q=b[j];if(q.start<0||size_t(q.start)!=running||q.count<=0||size_t(q.count)>v.size()-running)return false;parts.push_back({uint32_t(q.start),uint32_t(q.count),q.material,q.cacheTex,uint32_t(q.transparent),q.roughness,q.metal,q.center,q.lo,q.hi});running+=q.count;}if(running!=v.size())return false;
  size_t meta=parts.size()*sizeof(Part),vert=v.size()*sizeof(LitVert),n=sizeof(Record)+meta+vert;if(n>maxRecord||(writtenFrame&&writtenFrame+n>frameWrites))return false;
  size_t allowed=availableBudget();if(n>allowed||!trim(allowed-n,maxFiles-1))return false;
  Record h{magic,key,uint32_t(v.size()),uint32_t(parts.size()),sizeof(LitVert),sizeof(Part),crc(v.data(),vert,crc(parts.data(),meta)),0};
  auto dst=path(key),tmp=dst+".tmp";int fd=::open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600);if(fd<0)return false;
  auto writeAll=[&](const void*p,size_t count){const char*c=static_cast<const char*>(p);while(count){ssize_t n=::write(fd,c,count);if(n<0&&errno==EINTR)continue;if(n<=0)return false;c+=n;count-=size_t(n);}return true;};
  bool ok=writeAll(&h,sizeof(h))&&writeAll(parts.data(),meta)&&writeAll(v.data(),vert);if(::close(fd)!=0)ok=false;
  if(!ok||::rename(tmp.c_str(),dst.c_str())!=0){::unlink(tmp.c_str());return false;}files[key]={n,++stamp};bytes+=n;writtenFrame+=n;writes++;writeBytes+=n;return true;
 }
};

struct SceneRender {
 GLuint skyProgram=0,skyBase=0,litProgram=0,litSimple=0,litSimpleBase=0,litSolid=0,litFast=0,litSolidField=0,litFastField=0,shadowProgram=0,postProgram=0,buffer=0,quadBuffer=0,noiseTex=0;
 bool noiseOK=false,noiseEnabled=false,noiseAttempted=false,simpleEnabled=true;uint64_t simpleDraws=0,fullDraws=0,solidDraws=0,fastDraws=0;
 const char*skyVS=nullptr,*skyFS=nullptr,*litVS=nullptr,*litFS=nullptr,*quadVS=nullptr;
RenderTarget target,shadow,waterReflection;M reflectionVP=M::identity();float reflectionY=0;bool hasPlanar=false;std::vector<LitVert> vertices;std::vector<Batch> batches;M lightVP=M::identity();bool hasShadow=false,ok=false,attempted=false;int activeW=0,activeH=0;
 uint64_t uploads=0,meshHits=0,shadowUpdates=0,shadowHits=0,planarUpdates=0,planarSkipped=0,culled=0,drawCalls=0;
 // Cached spatial BVH over resident batch bounds; original order is never
 // changed. Shadow/reflection/main passes query their own view matrices.
 struct CullNode{V3 lo{},hi{};int begin=0,end=0,left=-1,right=-1;};
 std::vector<CullNode> cullTree;std::vector<int> cullOrder;std::vector<unsigned char> visibility;M visibilityMatrix{};uint64_t treeRevision=~uint64_t(0),visibilityRevision=~uint64_t(0);
 struct MaskCache{M m{};uint64_t revision=~uint64_t(0),stamp=0;bool advanced=false;size_t rejected=0;std::vector<unsigned char> mask;};std::array<MaskCache,3> passCache;uint64_t passStamp=0;bool visibilityAdvanced=false;size_t cachedCulled=0;uint64_t treeBuilds=0,treeRefits=0,lastTreeBuild=~uint64_t(0),frustumTests=0,frustumRejected=0,frustumAccepted=0,backfaceTriangles=0,visibilityHits=0;
 int buildCullNode(int begin,int end){int n=int(cullTree.size());cullTree.emplace_back();CullNode q;q.begin=begin;q.end=end;q.lo={1e30f,1e30f,1e30f};q.hi={-1e30f,-1e30f,-1e30f};for(int i=begin;i<end;i++){const auto&b=batches[cullOrder[i]];q.lo={std::min(q.lo.x,b.lo.x),std::min(q.lo.y,b.lo.y),std::min(q.lo.z,b.lo.z)};q.hi={std::max(q.hi.x,b.hi.x),std::max(q.hi.y,b.hi.y),std::max(q.hi.z,b.hi.z)};}if(end-begin>8){V3 d=q.hi-q.lo;int axis=d.x>=d.y&&d.x>=d.z?0:d.y>=d.z?1:2;auto c=[&](int i){const auto&b=batches[i];return axis==0?b.lo.x+b.hi.x:axis==1?b.lo.y+b.hi.y:b.lo.z+b.hi.z;};int mid=(begin+end)/2;std::nth_element(cullOrder.begin()+begin,cullOrder.begin()+mid,cullOrder.begin()+end,[&](int a,int b){return c(a)<c(b);});q.left=buildCullNode(begin,mid);q.right=buildCullNode(mid,end);}cullTree[n]=q;return n;}
 // Geometry updates rebuild object slots; refit stable-size trees in linear
 // time, then periodically rebalance to handle moving objects.
 void refitCullNode(int n){auto&q=cullTree[n];auto include=[&](V3 lo,V3 hi){q.lo={std::min(q.lo.x,lo.x),std::min(q.lo.y,lo.y),std::min(q.lo.z,lo.z)};q.hi={std::max(q.hi.x,hi.x),std::max(q.hi.y,hi.y),std::max(q.hi.z,hi.z)};};q.lo={1e30f,1e30f,1e30f};q.hi={-1e30f,-1e30f,-1e30f};if(q.left>=0){refitCullNode(q.left);refitCullNode(q.right);include(cullTree[q.left].lo,cullTree[q.left].hi);include(cullTree[q.right].lo,cullTree[q.right].hi);}else for(int i=q.begin;i<q.end;i++){auto&b=batches[cullOrder[i]];include(b.lo,b.hi);}}
 void queryCullNode(int n,const FrustumPlanes&f){const auto&q=cullTree[n];frustumTests++;int r=f.classify(q.lo,q.hi);if(r<0){frustumRejected+=q.end-q.begin;return;}if(r>0){frustumAccepted+=q.end-q.begin;for(int i=q.begin;i<q.end;i++)visibility[cullOrder[i]]=1;return;}if(q.left>=0){queryCullNode(q.left,f);queryCullNode(q.right,f);return;}for(int i=q.begin;i<q.end;i++){int k=cullOrder[i];frustumTests++;if(f.classify(batches[k].lo,batches[k].hi)>=0)visibility[k]=1;else frustumRejected++;}}
 void prepareVisibility(const M&m,bool advanced){if(visibilityRevision==meshRevision&&visibilityAdvanced==advanced&&visibility.size()==batches.size()&&!memcmp(visibilityMatrix.m,m.m,sizeof(m.m))){visibilityHits++;culled+=cachedCulled;frustumRejected+=cachedCulled;return;}for(auto&slot:passCache)if(slot.revision==meshRevision&&slot.advanced==advanced&&slot.mask.size()==batches.size()&&!memcmp(slot.m.m,m.m,sizeof(m.m))){slot.stamp=++passStamp;visibilityRevision=meshRevision;visibilityAdvanced=advanced;visibilityMatrix=m;visibility=slot.mask;cachedCulled=slot.rejected;visibilityHits++;culled+=cachedCulled;frustumRejected+=cachedCulled;return;}visibilityRevision=meshRevision;visibilityAdvanced=advanced;visibilityMatrix=m;visibility.assign(batches.size(),0);FrustumPlanes f(m);if(advanced&&batches.size()>=64){if(treeRevision!=meshRevision||cullOrder.size()!=batches.size()){treeRevision=meshRevision;if(cullTree.empty()||cullOrder.size()!=batches.size()||meshRevision-lastTreeBuild>=32){cullTree.clear();cullOrder.resize(batches.size());for(int i=0;i<int(batches.size());i++)cullOrder[i]=i;buildCullNode(0,batches.size());lastTreeBuild=meshRevision;treeBuilds++;}else{refitCullNode(0);treeRefits++;}}queryCullNode(0,f);}else for(size_t i=0;i<batches.size();i++){frustumTests++;auto&b=batches[i];if(advanced?f.classify(b.lo,b.hi)>=0:clipVisible(m,b.lo,b.hi))visibility[i]=1;else frustumRejected++;}cachedCulled=std::count(visibility.begin(),visibility.end(),0);culled+=cachedCulled;auto&slot=*std::min_element(passCache.begin(),passCache.end(),[](const MaskCache&a,const MaskCache&b){return a.stamp<b.stamp;});slot.m=m;slot.revision=meshRevision;slot.advanced=advanced;slot.rejected=cachedCulled;slot.mask=visibility;slot.stamp=++passStamp;}
 bool passVisible(const Batch&b)const{return visibility[&b-batches.data()]!=0;}
 bool canCullBack(const Batch&b,V3 eye,bool enabled)const{if(!enabled||!b.backface)return false;constexpr float pad=.25f;return eye.x<b.lo.x-pad||eye.x>b.hi.x+pad||eye.y<b.lo.y-pad||eye.y>b.hi.y+pad||eye.z<b.lo.z-pad||eye.z>b.hi.z+pad;}
 uint64_t meshRevision=0,shadowRevision=~uint64_t(0);int shadowSize=0,shadowRange=0;V3 shadowFocus{},shadowSun{};
 size_t gpuVertexCount=0;bool direct=false;
 // Separate resident GPU geometry per object. Only changed objects are uploaded.
 struct MeshSlot{uint64_t key=0;GLuint vbo=0;size_t count=0,offset=0;int page=-1;bool valid=false;std::vector<Batch> parts;};
 struct Span{size_t start,count;};
 struct Page{GLuint vbo=0;size_t capacity=0,live=0;std::vector<Span> free;};
 std::vector<Page> pages;
 uint64_t staticPageUploads=0,mergedDraws=0;
 size_t arenaBytes()const{size_t n=0;for(auto&pg:pages)n+=pg.capacity*sizeof(LitVert);for(auto&v:slots)if(v.second.page<0)n+=v.second.count*sizeof(LitVert);return n+fakeCount*sizeof(LitVert);}
 void freeSlot(MeshSlot&slot){
  if(slot.page>=0){auto&pg=pages[slot.page];pg.live--;if(!pg.live){if(pg.vbo)glDeleteBuffers(1,&pg.vbo);pg=Page{};}else{
    pg.free.push_back({slot.offset,slot.count});std::sort(pg.free.begin(),pg.free.end(),[](Span a,Span b){return a.start<b.start;});
    std::vector<Span> merged;for(auto r:pg.free){if(!merged.empty()&&merged.back().start+merged.back().count==r.start)merged.back().count+=r.count;else merged.push_back(r);}pg.free.swap(merged);
   }
  }else if(slot.vbo)glDeleteBuffers(1,&slot.vbo);
  slot.vbo=0;slot.page=-1;slot.offset=0;slot.count=0;slot.parts.clear();slot.valid=false;
 }
 void allocateStatic(MeshSlot&slot,size_t count){
  if(count>32768)return;int chosen=-1;size_t span=0;int vacant=-1;
  for(int i=0;i<int(pages.size());i++){auto&pg=pages[i];if(!pg.vbo){if(vacant<0)vacant=i;continue;}for(size_t j=0;j<pg.free.size();j++)if(pg.free[j].count>=count){chosen=i;span=j;break;}if(chosen>=0)break;}
  if(chosen<0){chosen=vacant>=0?vacant:int(pages.size());if(vacant<0)pages.emplace_back();auto&pg=pages[chosen];pg.capacity=std::max(count,pages.size()==1?size_t(8192):size_t(32768));glGenBuffers(1,&pg.vbo);glBindBuffer(GL_ARRAY_BUFFER,pg.vbo);glBufferData(GL_ARRAY_BUFFER,pg.capacity*sizeof(LitVert),nullptr,GL_STATIC_DRAW);pg.free.push_back({0,pg.capacity});span=0;}
  auto&pg=pages[chosen];slot.page=chosen;slot.vbo=pg.vbo;slot.offset=pg.free[span].start;pg.free[span].start+=count;pg.free[span].count-=count;if(!pg.free[span].count)pg.free.erase(pg.free.begin()+span);pg.live++;
 }

 std::map<int,MeshSlot> slots;std::set<int> usedSlots;
 size_t firstBatch=0,fakeCount=0;bool truncated=false;
 uint64_t objectUploads=0,objectHits=0,bytesUploaded=0;
 void releaseMeshes(){for(auto&v:slots)if(v.second.page<0&&v.second.vbo)glDeleteBuffers(1,&v.second.vbo);for(auto&pg:pages)if(pg.vbo)glDeleteBuffers(1,&pg.vbo);pages.clear();slots.clear();usedSlots.clear();if(buffer&&fakeCount){glBindBuffer(GL_ARRAY_BUFFER,buffer);glBufferData(GL_ARRAY_BUFFER,0,nullptr,GL_DYNAMIC_DRAW);}fakeCount=0;shadowRevision=~uint64_t(0);}
 bool reuseObject(int id,uint64_t key){
  usedSlots.insert(id);auto i=slots.find(id);
  if(i==slots.end()||!i->second.valid||i->second.key!=key||gpuVertexCount+i->second.count>1800000)return false;
  auto&slot=i->second;batches.insert(batches.end(),slot.parts.begin(),slot.parts.end());gpuVertexCount+=slot.count;objectHits++;return true;
 }
 void beginObject(){vertices.clear();firstBatch=batches.size();truncated=false;}
 void commitObject(int id,uint64_t key,const void* staging,size_t count){auto found=slots.find(id);bool newSlot=found==slots.end();auto&slot=slots[id];
  // A changed object leaves its static page and gets an orphanable stream VBO.
  // This avoids stalling or reallocating a whole page when a single mesh moves.
  if(slot.page>=0)freeSlot(slot);slot.key=key;slot.count=count;slot.valid=!truncated;
  if(slot.count){if(newSlot)allocateStatic(slot,slot.count);
   if(slot.page>=0){glBindBuffer(GL_ARRAY_BUFFER,slot.vbo);glBufferSubData(GL_ARRAY_BUFFER,slot.offset*sizeof(LitVert),slot.count*sizeof(LitVert),staging);staticPageUploads++;}
   else {if(!slot.vbo)glGenBuffers(1,&slot.vbo);glBindBuffer(GL_ARRAY_BUFFER,slot.vbo);glBufferData(GL_ARRAY_BUFFER,slot.count*sizeof(LitVert),staging,GL_DYNAMIC_DRAW);}
   objectUploads++;bytesUploaded+=slot.count*sizeof(LitVert);
  }else if(slot.vbo){glDeleteBuffers(1,&slot.vbo);slot.vbo=0;}
  for(size_t i=firstBatch;i<batches.size();i++){batches[i].vbo=slot.vbo;batches[i].start+=int(slot.offset);}
  slot.parts.assign(batches.begin()+firstBatch,batches.end());gpuVertexCount+=slot.count;trimStaging();
 }
 bool restoreDiskObject(DiskMeshCache&cache,uint64_t diskKey,int id,uint64_t key,const Obj&o,const MaterialMaps&maps,GLModel*model){DiskMeshCache::Read data;if(!cache.load(diskKey,data,1800000-gpuVertexCount))return false;beginObject();
  for(uint32_t i=0;i<data.header.parts;i++){DiskMeshCache::Part part{};memcpy(&part,data.meta+i*sizeof(part),sizeof(part));GLuint tex=maps.id[0];if(model&&!tex)tex=model->texture(part.texIndex);Batch b{int(part.start),int(part.count),tex,part.material,true,bool(part.transparent),part.rough,part.metal};applyMaterial(b,o,maps,part.center);b.lo=part.lo;b.hi=part.hi;b.cacheTex=part.texIndex;batches.push_back(b);}commitObject(id,key,data.verts,data.header.verts);return true;
 }
 void endObject(int id,uint64_t key,DiskMeshCache*cache=nullptr,uint64_t diskKey=0){if(cache&&!truncated)try{cache->store(diskKey,vertices,batches,firstBatch);}catch(...){/* optional cache never blocks rendering */}commitObject(id,key,vertices.data(),vertices.size());}
 void trimStaging(){if(vertices.capacity()*sizeof(LitVert)>8u*1024u*1024u)std::vector<LitVert>().swap(vertices);else vertices.clear();}
 struct ObjectScope{SceneRender&r;int id;uint64_t key,diskKey;DiskMeshCache*cache;ObjectScope(SceneRender&a,int i,uint64_t k,DiskMeshCache*c=nullptr,uint64_t dk=0):r(a),id(i),key(k),diskKey(dk),cache(c){r.beginObject();}~ObjectScope(){r.endObject(id,key,cache,diskKey);}};

 std::map<std::pair<GLuint,std::string>,GLint> uniforms;
 GLint loc(GLuint p,const char*n){auto k=std::make_pair(p,std::string(n));auto i=uniforms.find(k);if(i!=uniforms.end())return i->second;return uniforms.emplace(std::move(k),glGetUniformLocation(p,n)).first->second;}
 static bool same(V3 a,V3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
 void batchBounds(Batch&b){if(b.count<=0)return;b.lo=b.hi=vertices[b.start].p;for(int i=b.start+1;i<b.start+b.count;i++){auto v=vertices[i].p;b.lo={std::min(b.lo.x,v.x),std::min(b.lo.y,v.y),std::min(b.lo.z,v.z)};b.hi={std::max(b.hi.x,v.x),std::max(b.hi.y,v.y),std::max(b.hi.z,v.z)};}}
 bool visible(const Batch&b,const M&m){bool yes=clipVisible(m,b.lo,b.hi);if(!yes)culled++;return yes;}

 static GLuint make(const char*v,const char*f){GLuint a=Gfx::shader(GL_VERTEX_SHADER,v),b=Gfx::shader(GL_FRAGMENT_SHADER,f);if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return 0;}GLuint p=glCreateProgram();glAttachShader(p,a);glAttachShader(p,b);glLinkProgram(p);glDeleteShader(a);glDeleteShader(b);GLint linked=0;glGetProgramiv(p,GL_LINK_STATUS,&linked);if(!linked){glDeleteProgram(p);return 0;}return p;}
 bool init(){if(ok)return true;if(attempted)return false;attempted=true;
 const char* quad=R"(attribute vec2 pos;varying vec2 uv;void main(){uv=pos;gl_Position=vec4(pos,0.,1.);})";
 const char*skyVertex=R"(attribute vec2 pos;varying vec2 uv;void main(){uv=pos;gl_Position=vec4(pos,1.,1.);})";
 const char*skyFragment=R"(#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec2 uv;uniform vec3 forward,right,up,zen,horizon,ground,sun,sunColor;uniform float cloud,exposure,day,stars,enabled,sunOn,time,sunSize,cloudSpeed,usePanorama;uniform sampler2D panorama;
#ifdef PROTON_LUT
uniform sampler2D noiseAtlas;
#endif
 float hash(vec2 p){p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+19.19);return fract(p.x*p.y);}
 float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
 float cloudLow(vec2 p){
#ifdef PROTON_LUT
 vec2 q=(p+32.)/64.;
 if(q.x>.0005&&q.x<.9995&&q.y>.0005&&q.y<.9995){vec2 v=texture2D(noiseAtlas,q).rg;return dot(v,vec2(.9961089494,.0038910506));}
#endif
 return noise(p)*.49+noise(p*2.03)*.25+noise(p*4.11)*.14;
}
float fbm(vec2 p){return cloudLow(p)+noise(p*8.05)*.075+noise(p*16.1)*.045;}
 void main(){vec3 d=normalize(forward+right*uv.x+up*uv.y);if(usePanorama>.5){vec2 eq=vec2(atan(d.z,d.x)/6.283185+.5,.5-asin(clamp(d.y,-1.,1.))/3.141593);float dith=(hash(gl_FragCoord.xy)-.5)/255.;gl_FragColor=vec4(clamp(mix(horizon,texture2D(panorama,eq).rgb,enabled)*exposure+dith,0.,1.),1.);return;}float y=d.y;vec3 col=mix(horizon,zen,pow(max(0.,y),.52));col=mix(col,ground,(1.-smoothstep(-.45,0.,y)));col*=mix(vec3(.07,.10,.21),vec3(1.),day);
 float sd=max(0.,dot(d,sun));col+=sunOn*sunColor*(pow(sd,24.)*.19+pow(sd,190.)*.30+smoothstep(1.-.0014*sunSize,1.-.0007*sunSize,sd)*1.35)*max(.04,day);
 if(y>.002&&cloud>.01){vec2 p=d.xz/(y+.20)*5.5+vec2(time*.04*cloudSpeed,2.6);float n=fbm(p);float threshold=.68-cloud*.38;float c=smoothstep(threshold-.035,threshold+.12,n)*smoothstep(.002,.075,y);float edge=fbm(p+sun.xz*.13);float lighting=clamp(.55+(n-edge)*2.8+(n-threshold)*1.4,0.,1.);vec3 cc=mix(vec3(.49,.55,.66),vec3(1.,.99,.96),lighting)*mix(.25,1.,day);cc=mix(cc,cc*sunColor,.32*pow(sd,3.));col=mix(col,cc,c*.96);}
 if(stars>.01&&y>0.){vec2 p=d.xz/(y+.45)*180.;float n=hash(floor(p));float s=(1.-smoothstep(.07,.28,length(fract(p)-.5)))*step(.992,n);col+=s*stars*vec3(.85,.92,1.);}
 float dither=(hash(gl_FragCoord.xy)-.5)/255.;gl_FragColor=vec4(clamp(mix(horizon,col,enabled)*exposure+dither,0.,1.),1.);}
 )";
 skyBase=make(skyVertex,skyFragment);skyProgram=skyBase;
 shadowProgram=make(R"(attribute vec3 p;uniform mat4 m;void main(){gl_Position=m*vec4(p,1.);})",
 R"(#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
void main(){float z=min(gl_FragCoord.z,.9999)*255.;gl_FragColor=vec4(floor(z)/255.,fract(z),0.,1.);})");
 const char*litVertex=R"(attribute vec3 p,n;attribute vec4 color,tangent;attribute vec2 coord;uniform mat4 m,sm;varying vec3 wp,norm;varying vec4 c,shadowPos,tan;varying vec2 uv;void main(){wp=p;norm=n;c=color;uv=coord;tan=tangent;shadowPos=sm*vec4(p,1.);gl_Position=m*vec4(p,1.);})";
 const char*litFragment=R"(#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec3 wp,norm;varying vec4 c,shadowPos,tan;varying vec2 uv;
uniform sampler2D image,shadowMap,envMap,planarMap;
#ifndef PROTON_SIMPLE
uniform sampler2D mapNormal,mapRough,mapMetal,mapAO;
#endif
#ifdef PROTON_LUT
uniform sampler2D noiseAtlas;
#endif
uniform mat4 reflectedVP;
uniform vec3 eye,sun,sunColor,skyColor,horizonColor,groundColor,fogColor;
uniform vec4 lights[7],lightColors[7],mapFlags,materialInfo,waveInfo;
uniform float lightCount,useTex,mat,shadowOn,shadowStep,shadowReceive,reflectivity,day,sunPower,fog,fogNear,fogFar,rough,metal,time,panoramaOn,cloudAmount,skyExposure,waveFoam,groundDetail,planarOn,reflectionY,reflectionPass;
float sat(float x){return clamp(x,0.,1.);}
float hash(vec2 p){p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+19.19);return fract(p.x*p.y);}
float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
return mix(mix(hash(i),hash(i+vec2(1.,0.)),f.x),mix(hash(i+vec2(0.,1.)),hash(i+vec2(1.,1.)),f.x),f.y);}
float cloudLowRef(vec2 p){
#ifdef PROTON_LUT
 vec2 q=(p+32.)/64.;
 if(q.x>.0005&&q.x<.9995&&q.y>.0005&&q.y<.9995){vec2 v=texture2D(noiseAtlas,q).ba;return dot(v,vec2(.9961089494,.0038910506));}
#endif
 return noise(p)*.53+noise(p*2.03)*.27+noise(p*4.11)*.13;
}
vec3 skyRef(vec3 r,float roughness){vec3 e;if(panoramaOn>.5){vec2 q=vec2(atan(r.z,r.x)*.159154943+.5,.5-asin(clamp(r.y,-1.,1.))*.318309886);e=texture2D(envMap,q,roughness*3.).rgb;}else{e=mix(horizonColor,skyColor,pow(max(0.,r.y),.52));e=mix(e,groundColor,1.-smoothstep(-.45,0.,r.y));if(r.y>.025&&cloudAmount>.05&&roughness<.65){vec2 p=r.xz/(r.y+.20)*5.5+vec2(time*.012,2.6);float f=cloudLowRef(p)+noise(p*8.05)*.07;float cloud=smoothstep(.65-cloudAmount*.38,.79-cloudAmount*.36,f)*smoothstep(.025,.12,r.y);e=mix(e,vec3(.92,.94,.97),cloud*(1.-roughness*.8));}e*=mix(vec3(.12,.18,.35),vec3(1.),day);float mu=max(0.,dot(r,sun));e+=sunColor*(pow(mu,mix(220.,8.,roughness))*.8+pow(mu,8.)*.10)*day;}
return max(e*skyExposure,vec3(0.));}
float shadowTap(vec2 q,float z){vec2 p=texture2D(shadowMap,q).rg;return step(z,p.x+p.y/255.);}
float sceneShadow(vec3 p,float nd){if(shadowOn<.5||shadowReceive<.5||p.x<.001||p.x>.999||p.y<.001||p.y>.999||p.z<=0.||p.z>=1.)return 1.;float z=p.z-max(.00065,.0022*(1.-nd));float rad=shadowStep*1.6;vec2 e=vec2(rad,0.);float v=shadowTap(p.xy,z)*2.;v+=shadowTap(p.xy+e,z)+shadowTap(p.xy-e,z)+shadowTap(p.xy+e.yx,z)+shadowTap(p.xy-e.yx,z);v+=shadowTap(p.xy+vec2(rad,rad),z)+shadowTap(p.xy+vec2(-rad,rad),z)+shadowTap(p.xy+vec2(rad,-rad),z)+shadowTap(p.xy-vec2(rad,rad),z);float edge=max(abs(p.x-.5),abs(p.y-.5))*2.;return mix(v*.1,1.,smoothstep(.83,1.,edge));}
vec3 fresnel(vec3 f0,float hv){float x=1.-sat(hv),x2=x*x;return f0+(1.-f0)*x2*x2*x;}
vec3 brdf(vec3 N,vec3 V,vec3 L,vec3 radiance,vec3 albedo,float r,float m,vec3 f0){float nv=max(.03,dot(N,V)),nl=max(0.,dot(N,L));if(nl<=0.)return vec3(0.);vec3 H=normalize(L+V+vec3(.000001));float nh=max(0.,dot(N,H)),vh=max(0.,dot(V,H));float a=r*r,a2=a*a,d=nh*nh*(a2-1.)+1.;float D=a2/max(.0001,3.14159*d*d);float k=(r+1.)*(r+1.)*.125;float vis=(nv/(nv*(1.-k)+k))*(nl/(nl*(1.-k)+k));vec3 F=fresnel(f0,vh);vec3 diff=(1.-F)*(1.-m)*albedo*.31831;return (diff+min(vec3(4.),D*vis*F/max(.01,4.*nv*nl)))*radiance*nl;}
vec3 tone(vec3 v){v=max(v,vec3(0.));return sqrt(clamp((v*(2.51*v+.03))/(v*(2.43*v+.59)+.14),0.,1.));}
void main(){
#ifndef PROTON_SOLID
if(reflectionPass>.5&&wp.y<reflectionY+.014)discard;
#endif
vec2 q=uv*materialInfo.xy;if(abs(materialInfo.x-1.)+abs(materialInfo.y-1.)>.001)q=fract(q);vec4 base=c;
#ifndef PROTON_SOLID
if(useTex>.5)base*=texture2D(image,q);if(base.a<.01)discard;
if((mat>.5&&mat<1.5)||mat>6.5){gl_FragColor=base;return;}
#endif
vec3 N=normalize(norm);if(gl_FrontFacing==(reflectionPass>.5))N=-N;vec3 V=normalize(eye-wp);float r=clamp(rough,.075,1.),m=sat(metal),ao=1.;

#ifndef PROTON_SIMPLE
if(mapFlags.x>.5){vec3 T=normalize(tan.xyz-N*dot(N,tan.xyz));vec3 B=normalize(cross(N,T))*tan.w;vec3 nm=texture2D(mapNormal,q).xyz*2.-1.;N=normalize(T*nm.x+B*nm.y+N*nm.z);}
if(mapFlags.y>.5)r=clamp(texture2D(mapRough,q).r,.075,1.);
if(mapFlags.z>.5)m=sat(texture2D(mapMetal,q).r);
if(mapFlags.w>.5)ao=texture2D(mapAO,q).r;
#endif
if(mat>2.5&&mat<3.5){m=max(.88,m);r=min(r,.25);}if(mat>5.5&&mat<6.5){m=1.;r=.08;}
vec3 RGB=base.rgb;if(groundDetail>.5){float n=noise(wp.xz*2.7)*.63+noise(wp.xz*8.)*.27+noise(wp.xz*15.)*.10;RGB*=mix(.82+ .30*n,1.,smoothstep(9.,32.,length(eye-wp)));}
vec3 albedo=RGB*RGB, F0=mix(vec3(.04),albedo,m);

#if !defined(PROTON_SOLID) && !defined(PROTON_FAST)
if(mat>1.5&&mat<2.5){float angle=waveInfo.w;vec2 d=vec2(cos(angle),sin(angle)),d2=vec2(-d.y,d.x);float w=max(.1,waveInfo.z),a=dot(wp.xz,d)*6.283/w+time*waveInfo.y*1.6,b=dot(wp.xz,d2)*10.2/w-time*waveInfo.y*1.05;float amp=min(.8,waveInfo.x)*.32;float gx=(cos(a)*d.x+.45*cos(b)*d2.x)*amp,gz=(cos(a)*d.y+.45*cos(b)*d2.y)*amp;N=normalize(N+vec3(-gx,0.,-gz));r=.12;vec3 R=reflect(-V,N);float F=.025+.975*pow(1.-sat(dot(N,V)),5.);vec3 e=skyRef(R,r);if(planarOn>.5&&abs(wp.y-reflectionY)<.08){vec4 rp=reflectedVP*vec4(wp,1.);vec2 rq=rp.xy/max(.001,rp.w)*.5+.5+vec2(N.x,N.z)*.045;vec2 safe=clamp(rq,vec2(.004),vec2(.996));float edge=smoothstep(0.,.05,min(min(rq.x,1.-rq.x),min(rq.y,1.-rq.y)));e=mix(e,texture2D(planarMap,safe).rgb,edge*.96);}float sparkle=pow(max(0.,dot(reflect(-sun,N),V)),180.)*sunPower*day;vec3 body=mix(vec3(.018,.14,.20),RGB*.45,.5);float sw=sceneShadow(shadowPos.xyz/shadowPos.w*.5+.5,max(0.,dot(N,sun)));float foam=smoothstep(.88,.999,sin(a)*.65+sin(b)*.35)*min(.30,waveFoam*.055)*sat(waveInfo.x*2.);vec3 wc=mix(body*(.65+.35*sw),e,clamp(.28+F*.65,0.,1.))*mix(.45,1.,day);wc+=sunColor*sparkle*.72*sw+foam;float f=smoothstep(fogNear,fogFar,length(eye-wp))*fog;gl_FragColor=vec4(mix(clamp(wc,0.,1.),fogColor,f),base.a);return;}
#endif
float nd=max(0.,dot(N,sun));

#ifndef PROTON_SOLID
if(mat>3.5&&mat<6.5){float fogMix=smoothstep(fogNear,fogFar,length(eye-wp))*fog;vec3 lit;
if(mat<4.5){float sh=sceneShadow(shadowPos.xyz/shadowPos.w*.5+.5,nd);lit=RGB*(.32+floor(nd*4.)*.18*sh);}
else if(mat<5.5){float f=.04+.96*pow(1.-sat(dot(N,V)),5.);vec3 e=skyRef(reflect(-V,N),.12);lit=mix(RGB*.72,e,.22+f*.70);base.a=clamp(materialInfo.w+f*(1.-materialInfo.w),.04,1.);}
else lit=skyRef(reflect(-V,N),.04);
gl_FragColor=vec4(mix(lit,fogColor,fogMix),base.a);return;}
#endif
#ifdef PROTON_FAST
gl_FragColor=base;return;
#else
float sh=sceneShadow(shadowPos.xyz/shadowPos.w*.5+.5,nd);
vec3 ambUp=mix(vec3(.43,.49,.58),horizonColor*horizonColor,.48),ambDown=mix(vec3(.17,.18,.20),groundColor*groundColor,.55);
vec3 ambient=mix(ambDown,ambUp,N.y*.5+.5)*mix(.23,1.,day);
vec3 outColor=albedo*(1.-m)*ambient*ao;
outColor+=brdf(N,V,sun,sunColor*sunColor*sunPower*day*2.7,albedo,r,m,F0)*sh;

#ifndef PROTON_SIMPLE
for(int i=0;i<7;i++){if(float(i)<lightCount){vec3 L=lights[i].xyz-wp*step(.001,lights[i].w);float pd=length(L);float att=lights[i].w>0.?pow(max(0.,1.-pd/lights[i].w),2.):1.;outColor+=brdf(N,V,normalize(L+vec3(.00001)),lightColors[i].rgb*lightColors[i].a*att*2.6,albedo,r,m,F0);}}
#endif
if(reflectivity>.001){vec3 R=reflect(-V,N);vec3 e=skyRef(R,r);e*=e;vec3 F=fresnel(F0,max(0.,dot(N,V)));float refl=clamp(materialInfo.z*reflectivity,0.,1.5);float factor=(.12+refl*.68)*(1.-r*.45);outColor+=e*F*factor*ao+e*albedo*m*(.30+refl*.40)*(1.-r*.62)*ao;}
vec3 lit=tone(outColor);
float fogMix=smoothstep(fogNear,fogFar,length(eye-wp))*fog;gl_FragColor=vec4(mix(lit,fogColor,fogMix),base.a);
#endif
}
 )";
 litProgram=make(litVertex,litFragment);std::string simpleSrc=std::string("#define PROTON_SIMPLE 1\n")+litFragment;litSimpleBase=make(litVertex,simpleSrc.c_str());litSimple=litSimpleBase;
 std::string solidSrc=std::string("#define PROTON_SIMPLE 1\n#define PROTON_SOLID 1\n")+litFragment;litSolid=make(litVertex,solidSrc.c_str());
 std::string fastSrc=std::string("#define PROTON_SIMPLE 1\n#define PROTON_FAST 1\n")+litFragment;litFast=make(litVertex,fastSrc.c_str());
 skyVS=skyVertex;skyFS=skyFragment;litVS=litVertex;litFS=litFragment;quadVS=quad;
 postProgram=make(quad,R"(precision mediump float;varying vec2 uv;uniform sampler2D image;uniform float brightness,contrast,saturation,vignette,grain,scan,poster,time;void main(){vec2 t=uv*.5+.5;vec3 c=texture2D(image,t).rgb;float lum=dot(c,vec3(.299,.587,.114));c=mix(vec3(lum),c,saturation);c=(c-.5)*contrast+.5;c*=brightness;c*=1.-vignette*smoothstep(.15,1.4,dot(uv,uv));float noise=fract(sin(dot(mod(gl_FragCoord.xy,256.),vec2(12.98,78.23))+time)*4375.);c+=(noise-.5)*grain;c*=1.-scan*mod(gl_FragCoord.y,2.);if(poster>1.)c=floor(c*poster+.5)/poster;gl_FragColor=vec4(clamp(c,0.,1.),1.);})");
 glGenBuffers(1,&buffer);glGenBuffers(1,&quadBuffer);glBindBuffer(GL_ARRAY_BUFFER,quadBuffer);const float q[]={-1,-1,1,-1,1,1,-1,-1,1,1,-1,1};glBufferData(GL_ARRAY_BUFFER,sizeof(q),q,GL_STATIC_DRAW);
 ok=skyBase&&litProgram&&shadowProgram&&postProgram&&buffer&&quadBuffer;
 if(ok&&noiseEnabled)prepareCloudCache();
 return ok;}
 void prepareCloudCache(){
  if(!ok||noiseAttempted)return;noiseAttempted=true;if(!createNoiseAtlas(quadVS))return;
  std::string fs=std::string("#define PROTON_LUT 1\n")+skyFS;GLuint sp=make(skyVS,fs.c_str());if(sp)skyProgram=sp;
  if(litSimpleBase){std::string ls=std::string("#define PROTON_LUT 1\n#define PROTON_SIMPLE 1\n")+litFS;GLuint lp=make(litVS,ls.c_str());if(lp)litSimple=lp;}
  if(litSolid){std::string ls=std::string("#define PROTON_LUT 1\n#define PROTON_SIMPLE 1\n#define PROTON_SOLID 1\n")+litFS;litSolidField=make(litVS,ls.c_str());}
  if(litFast){std::string ls=std::string("#define PROTON_LUT 1\n#define PROTON_SIMPLE 1\n#define PROTON_FAST 1\n")+litFS;litFastField=make(litVS,ls.c_str());}
 }
 void disableCloudCache(){
  if(noiseTex)glDeleteTextures(1,&noiseTex);noiseTex=0;noiseOK=noiseAttempted=false;
  for(GLuint p:{skyProgram!=skyBase?skyProgram:0u,litSimple!=litSimpleBase?litSimple:0u,litSolidField,litFastField})if(p)glDeleteProgram(p);
  skyProgram=skyBase;litSimple=litSimpleBase;litSolidField=litFastField=0;uniforms.clear();
 }
 bool createNoiseAtlas(const char*quadSrc){
  // Immutable cloud low-frequency field. Highest frequency octaves stay analytic, animation is continuous.
  GLint maxTex=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTex);if(maxTex<1024)return false;
  const char*hashFrag=R"(precision highp float;
   float hash(vec2 p){p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+19.19);return fract(p.x*p.y);}
   float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1.,0.)),f.x),mix(hash(i+vec2(0.,1.)),hash(i+vec2(1.,1.)),f.x),f.y);}
   vec2 pack16(float h){float v=floor(h*65535.+.5);return vec2(floor(v/256.),mod(v,256.))/255.;}
   void main(){vec2 p=gl_FragCoord.xy*(64./1024.)-32.;float a=noise(p),b=noise(p*2.03),c=noise(p*4.11);
   gl_FragColor=vec4(pack16(a*.49+b*.25+c*.14),pack16(a*.53+b*.27+c*.13));})";
  GLuint prog=make(quadSrc,hashFrag);if(!prog)return false;
  GLuint fb=0;glGenTextures(1,&noiseTex);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,noiseTex);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1024,1024,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1,&fb);glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,noiseTex,0);
  noiseOK=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
  if(noiseOK){glViewport(0,0,1024,1024);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_DITHER);glUseProgram(prog);quad(prog);glEnable(GL_DITHER);}
  glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteFramebuffers(1,&fb);glDeleteProgram(prog);if(!noiseOK){glDeleteTextures(1,&noiseTex);noiseTex=0;}return noiseOK;
 }
 void reset(){releaseMeshes();target.reset();shadow.reset();waterReflection.reset();hasPlanar=false;for(auto p:std::set<GLuint>{skyProgram,skyBase,litProgram,litSimple,litSimpleBase,litSolid,litFast,litSolidField,litFastField,shadowProgram,postProgram})if(p)glDeleteProgram(p);if(noiseTex)glDeleteTextures(1,&noiseTex);noiseTex=0;noiseOK=noiseAttempted=false;skyBase=litSimple=litSimpleBase=litSolid=litFast=litSolidField=litFastField=0;if(buffer)glDeleteBuffers(1,&buffer);if(quadBuffer)glDeleteBuffers(1,&quadBuffer);skyProgram=litProgram=shadowProgram=postProgram=buffer=quadBuffer=0;ok=false;attempted=false;clear();std::vector<LitVert>().swap(vertices);uniforms.clear();shadowRevision=~uint64_t(0);}
 void u(GLuint p,const char*n,float x){glUniform1f(loc(p,n),x);}
 void u(GLuint p,const char*n,V3 x){glUniform3f(loc(p,n),x.x,x.y,x.z);}
 void u(GLuint p,const char*n,C x){glUniform3f(loc(p,n),x.r,x.g,x.b);}
 void u(GLuint p,const char*n,const M&x){glUniformMatrix4fv(loc(p,n),1,GL_FALSE,x.m);}
 void sampler(GLuint p,const char*n,int x){glUniform1i(loc(p,n),x);}
 void quad(GLuint p){glBindBuffer(GL_ARRAY_BUFFER,quadBuffer);GLint a=glGetAttribLocation(p,"pos");glEnableVertexAttribArray(a);glVertexAttribPointer(a,2,GL_FLOAT,GL_FALSE,0,nullptr);glDrawArrays(GL_TRIANGLES,0,6);}
 void clear(){vertices.clear();batches.clear();usedSlots.clear();gpuVertexCount=0;meshRevision++;}
 int material(const Obj&o){auto s=o.raw.get("surface").str("default");if(s=="water")return 2;if(s=="metal")return 3;if(s=="toon")return 4;if(s=="glass")return 5;if(s=="mirror")return 6;return o.material=="basic"?1:0;}
 static V3 fallbackTangent(V3 n){return unit(cross(fabsf(n.y)<.96f?V3{0,1,0}:V3{1,0,0},n));}
 static V3 triangleTangent(V3 a,V3 b,V3 c,float u0,float v0,float u1,float v1,float u2,float v2,V3 normal,float&sign){V3 e1=b-a,e2=c-a;float du1=u1-u0,dv1=v1-v0,du2=u2-u0,dv2=v2-v0,det=du1*dv2-du2*dv1;sign=1;if(fabsf(det)<1e-7)return fallbackTangent(normal);V3 t=unit((e1*dv2-e2*dv1)*(1/det)),bt=(e2*du1-e1*du2)*(1/det);sign=dot(cross(normal,t),bt)<0?-1:1;return t;}
 void applyMaterial(Batch&b,const Obj&o,const MaterialMaps&maps,V3 center){b.maps=maps;b.center=center;b.backface=(((o.kind==0||o.kind==1||o.kind==3||o.kind==4||o.kind==5)&&!b.tex)||(o.kind==11&&o.raw.get("nativeClosedMesh").boolean(false)))&&!b.transparent&&b.material!=2&&b.material!=5&&b.material!=7&&o.s.x>0&&o.s.y>0&&o.s.z>0&&!o.raw.get("doubleSided").boolean(false)&&(!o.tintCustom||o.tint.a>=.99f);b.cast=b.cast&&o.raw.get("castShadow").boolean(true)&&b.material!=2&&b.material!=5;b.receive=o.raw.get("receiveShadow").boolean(true);b.reflect=envNum(o.raw,"reflect",.12f,0,1.5);b.tx=envNum(o.raw,"tileX",1,.01f,64);b.ty=envNum(o.raw,"tileY",1,.01f,64);b.glass=envNum(o.raw,"glassOpacity",.2,.05,.9);b.waveHeight=envNum(o.raw,"waveHeight",.16,-1,4);if(b.waveHeight<0)b.waveHeight=.16f;b.waveSpeed=envNum(o.raw,"waveSpeed",1,0,4);b.waveLength=envNum(o.raw,"waveLength",1,.1,20);b.waveDir=envNum(o.raw,"waveDir",0,-360,360)*PI/180;b.waveFoam=envNum(o.raw,"waveFoam",1,0,4);b.groundDetail=o.raw.get("nativeGroundDetail").boolean(false)?1:0;}
 void append(const std::vector<Vertex>&v,const M&tr,GLuint tex,int mat,bool cast=true,float rough=.62f,float metal=0,bool smooth=false,const Obj* obj=nullptr,const MaterialMaps&maps={}){if(v.empty())return;if(gpuVertexCount+vertices.size()+v.size()>1800000){truncated=true;return;}int start=vertices.size();V3 center=transform(tr,{0,0,0});
  for(size_t k=0;k+2<v.size();k+=3){V3 p[3];for(int j=0;j<3;j++){auto&a=v[k+j];p[j]=transform(tr,{a.x,a.y,a.z});}V3 n=unit(cross(p[1]-p[0],p[2]-p[0]));float sign=1;V3 t=maps.id[1]?triangleTangent(p[0],p[1],p[2],v[k].u,v[k].v,v[k+1].u,v[k+1].v,v[k+2].u,v[k+2].v,n,sign):fallbackTangent(n);for(int j=0;j<3;j++){auto&a=v[k+j];V3 nn=n;if(smooth)nn=unit(p[j]-center);vertices.push_back({p[j],nn,{a.r,a.g,a.b,a.a},a.u,a.v,t,sign});}}
  if(int(vertices.size())>start){Batch b{start,int(vertices.size())-start,tex,mat,cast,mat==5||mat==7,rough,metal};b.center=center;if(obj)applyMaterial(b,*obj,maps,center);batchBounds(b);batches.push_back(b);}
 }
 void model(GLModel&model,const M&tr,const Obj&o,float t,GLuint overrideTexture=0,const MaterialMaps&maps={}){auto mats=model.pose(o.animPlay?o.animClip:-1,t,o.animLoop);for(auto&p:model.parts){if(gpuVertexCount+vertices.size()+p.idx.size()>1800000){truncated=true;continue;}auto pos=model.positions(p,mats);for(auto&x:pos)x=transform(tr,x);std::vector<V3> normals(pos.size());for(size_t k=0;k+2<p.idx.size();k+=3){unsigned a=p.idx[k],b=p.idx[k+1],c=p.idx[k+2];V3 n=cross(pos[b]-pos[a],pos[c]-pos[a]);for(unsigned i:{a,b,c})normals[i]=normals[i]+n;}for(auto&n:normals)n=unit(n);int start=vertices.size();C c=p.tint;if(o.tintCustom){c.r*=o.tint.r;c.g*=o.tint.g;c.b*=o.tint.b;}for(size_t k=0;k+2<p.idx.size();k+=3){auto a=p.idx[k],b=p.idx[k+1],d=p.idx[k+2];float sign=1;V3 tn=unit(cross(pos[b]-pos[a],pos[d]-pos[a]));V3 tangent=maps.id[1]?triangleTangent(pos[a],pos[b],pos[d],p.verts[a].u,p.verts[a].v,p.verts[b].u,p.verts[b].v,p.verts[d].u,p.verts[d].v,tn,sign):fallbackTangent(tn);for(auto i:{a,b,d}){auto&x=p.verts[i];vertices.push_back({pos[i],normals[i],c,x.u,x.v,tangent,sign});}}int mat=material(o);Batch b{start,int(vertices.size())-start,overrideTexture?overrideTexture:model.texture(p.tex),mat,true,mat==5||c.a<.99f,envNum(o.raw,"roughness",p.roughness,0,1),envNum(o.raw,"metallic",p.metallic,0,1)};b.cacheTex=p.tex;applyMaterial(b,o,maps,transform(tr,{0,0,0}));batchBounds(b);batches.push_back(b);}}
 void attribute(GLuint p,const char*n,int size,int offset){GLint a=glGetAttribLocation(p,n);if(a<0)return;glEnableVertexAttribArray(a);glVertexAttribPointer(a,size,GL_FLOAT,GL_FALSE,sizeof(LitVert),(void*)(intptr_t)offset);}
 void shadowPass(const EnvironmentRender&e,const RenderConfig&cfg,V3 focus,bool enabled,uint64_t casterKey){if(cfg.shadow<=0){hasShadow=false;shadow.reset();shadowRevision=~uint64_t(0);return;}if(!enabled||!e.sunEnabled||e.sun.y<.08f||!gpuVertexCount){hasShadow=false;return;}int n=cfg.shadow;
 if(shadow.fb&&shadowRevision==casterKey&&shadowSize==n&&shadowRange==cfg.shadowDistance&&same(shadowFocus,focus)&&same(shadowSun,e.sun)){hasShadow=true;shadowHits++;return;}
 hasShadow=false;if(!shadow.ensure(n,n,false))return;shadowRevision=casterKey;shadowSize=n;shadowRange=cfg.shadowDistance;shadowFocus=focus;shadowSun=e.sun;shadowUpdates++;
 float range=cfg.shadowDistance*.5f;V3 s=e.sun;if(fabsf(s.y)>.98f)s=unit(s+V3{.02f,0,0});M ort=M::identity();ort.m[0]=ort.m[5]=1/range;ort.m[10]=-2/(range*5);ort.m[14]=-1;lightVP=ort*lookAt(focus+s*range*2.5f,focus);glBindFramebuffer(GL_FRAMEBUFFER,shadow.fb);glViewport(0,0,n,n);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glUseProgram(shadowProgram);u(shadowProgram,"m",lightVP);GLuint bound=0,current=0;int first=0,count=0;
 auto emit=[&](){if(!count)return;if(bound!=current){glBindBuffer(GL_ARRAY_BUFFER,current);attribute(shadowProgram,"p",3,0);bound=current;}glDrawArrays(GL_TRIANGLES,first,count);drawCalls++;count=0;};
 glDisable(GL_CULL_FACE);prepareVisibility(lightVP,cfg.advancedCulling);for(auto&b:batches)if(b.cast&&!b.transparent&&passVisible(b)){GLuint vb=b.vbo?b.vbo:buffer;if(count&&current==vb&&first+count==b.start){count+=b.count;mergedDraws++;}else{emit();current=vb;first=b.start;count=b.count;}}emit();glBindFramebuffer(GL_FRAMEBUFFER,0);hasShadow=true;
 }
 void upload(){// Remaining staging data is the combined contact-shadow mesh.
  for(auto it=slots.begin();it!=slots.end();){if(!usedSlots.count(it->first)){freeSlot(it->second);it=slots.erase(it);}else ++it;}
  if(!vertices.empty()||fakeCount){glBindBuffer(GL_ARRAY_BUFFER,buffer);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(LitVert),vertices.data(),GL_DYNAMIC_DRAW);bytesUploaded+=vertices.size()*sizeof(LitVert);}
  fakeCount=vertices.size();gpuVertexCount+=fakeCount;uploads++;trimStaging();
 }
 void beginFrame(){drawCalls=culled=frustumTests=frustumRejected=frustumAccepted=backfaceTriangles=visibilityHits=0;}

 bool start(int x,int y,int w,int h,const RenderConfig&cfg,const EnvironmentRender&e){int a=std::min(2560,std::max(1,w*cfg.resolution/100)),b=std::min(1600,std::max(1,h*cfg.resolution/100));direct=cfg.resolution==100&&!cfg.fb16&&a==w&&b==h&&e.brightness==1&&e.contrast==1&&e.saturation==1&&e.vignette==0&&e.grain==0&&e.scan==0&&e.poster==0;
 if(direct&&target.fb)target.reset();bool off=!direct&&target.ensure(a,b,cfg.fb16);glBindFramebuffer(GL_FRAMEBUFFER,off?target.fb:0);activeW=off?a:w;activeH=off?b:h;glViewport(off?0:x,off?0:y,activeW,activeH);glEnable(GL_SCISSOR_TEST);glScissor(off?0:x,off?0:y,activeW,activeH);glClearColor(.3f,.4f,.5f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);return off;}
 void drawSky(const M&m,const EnvironmentRender&e,float time,GLuint panorama=0,bool behind=false){if(behind){glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);}else glDisable(GL_DEPTH_TEST);GLuint program=noiseEnabled?skyProgram:skyBase;glUseProgram(program);if(program!=skyBase&&noiseTex){glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,noiseTex);sampler(program,"noiseAtlas",1);glActiveTexture(GL_TEXTURE0);}M inv=inverseMatrix(m);auto ray=[&](float x,float y){V3 p[2];for(int i=0;i<2;i++){float z=i?.5f:-1.f,w=inv.m[3]*x+inv.m[7]*y+inv.m[11]*z+inv.m[15];p[i]={(inv.m[0]*x+inv.m[4]*y+inv.m[8]*z+inv.m[12])/w,(inv.m[1]*x+inv.m[5]*y+inv.m[9]*z+inv.m[13])/w,(inv.m[2]*x+inv.m[6]*y+inv.m[10]*z+inv.m[14])/w};}return p[1]-p[0];};V3 f=ray(0,0),r=ray(1,0)-f,up=ray(0,1)-f;float len=sqrtf(dot(f,f));if(len<1e-6)len=1;u(program,"forward",f*(1/len));u(program,"right",r*(1/len));u(program,"up",up*(1/len));u(program,"zen",e.zen);u(program,"horizon",e.horizon);u(program,"ground",e.ground);u(program,"sun",e.sun);u(program,"sunColor",e.sunColor);u(program,"cloud",e.clouds?e.cloud:0);u(program,"exposure",e.exposure);u(program,"day",e.daylight);u(program,"stars",e.stars);u(program,"enabled",e.sky?1.f:0.f);u(program,"sunOn",e.sunEnabled?1.f:0.f);u(program,"time",fmodf(time,4096));u(program,"sunSize",std::max(.01f,e.sunSize));u(program,"cloudSpeed",e.cloudSpeed);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,panorama);sampler(program,"panorama",0);u(program,"usePanorama",panorama?1.f:0.f);quad(program);if(behind){glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glDisable(GL_DEPTH_TEST);}}
 void draw(const M&m,const EnvironmentRender&e,const RenderConfig&cfg,const std::vector<SceneLight>&lights,float sunPower,float t,GLuint panorama=0,bool reflectPass=false,int layer=0){if(!gpuVertexCount)return;if(layer==2&&std::none_of(batches.begin(),batches.end(),[](const Batch&b){return b.transparent;}))return;glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);prepareVisibility(m,cfg.advancedCulling);bool simple=simpleEnabled&&litSimpleBase&&lights.empty();bool solid=simple&&!reflectPass&&litSolid,fast=simple&&litFast;
 for(auto&b:batches){if((layer==1&&b.transparent)||(layer==2&&!b.transparent)||(reflectPass&&(b.transparent||b.material==2||b.hi.y<reflectionY+.014f))||!passVisible(b))continue;
  for(int i=1;i<5;i++)if(b.maps.id[i])simple=false;
  if(b.transparent||b.tex||!(b.material==0||b.material==3))solid=false;
  if(!(b.material==1||b.material==4||b.material==5||b.material==6||b.material==7))fast=false;
 }
 solid=solid&&simple;fast=fast&&simple;GLuint p=litProgram;bool field=false;
 if(simple){simpleDraws++;
  if(solid){solidDraws++;field=noiseEnabled&&litSolidField;p=field?litSolidField:litSolid;}
  else if(fast){fastDraws++;field=noiseEnabled&&litFastField;p=field?litFastField:litFast;}
  else{field=noiseEnabled&&litSimple!=litSimpleBase;p=field?litSimple:litSimpleBase;}
 }else fullDraws++;
 glUseProgram(p);if(field&&noiseTex){glActiveTexture(GL_TEXTURE0+3);glBindTexture(GL_TEXTURE_2D,noiseTex);sampler(p,"noiseAtlas",3);glActiveTexture(GL_TEXTURE0);}
 u(p,"m",m);u(p,"sm",lightVP);u(p,"eye",e.eye);u(p,"sun",e.sun);u(p,"sunColor",e.sunColor);u(p,"skyColor",e.zen);u(p,"horizonColor",e.horizon);u(p,"groundColor",e.ground);u(p,"sunPower",e.sunEnabled?sunPower:0.f);u(p,"day",e.daylight);u(p,"fogColor",e.fogColor);u(p,"fog",e.fog);u(p,"fogNear",e.fogNear);u(p,"fogFar",e.fogFar);u(p,"time",fmodf(t,4096));u(p,"shadowOn",hasShadow?1.f:0.f);u(p,"shadowStep",hasShadow?1.f/shadow.w:0.f);u(p,"reflectivity",cfg.reflection?cfg.reflect/100.f:0.f);u(p,"skyExposure",e.exposure);u(p,"cloudAmount",cfg.clouds?e.cloud:0);u(p,"panoramaOn",panorama?1.f:0.f);u(p,"reflectedVP",reflectionVP);u(p,"reflectionY",reflectionY);u(p,"planarOn",hasPlanar&&!reflectPass?1.f:0.f);u(p,"reflectionPass",reflectPass?1.f:0.f);
 if(!simple){u(p,"lightCount",float(std::min(size_t(7),lights.size())));for(int i=0;i<7;i++){SceneLight l=i<int(lights.size())?lights[i]:SceneLight{};auto idx=std::to_string(i);glUniform4f(loc(p,("lights["+idx+"]").c_str()),l.p.x,l.p.y,l.p.z,l.range);glUniform4f(loc(p,("lightColors["+idx+"]").c_str()),l.color.r*l.color.r,l.color.g*l.color.g,l.color.b*l.color.b,l.power);}}
 sampler(p,"image",0);sampler(p,"shadowMap",1);sampler(p,"envMap",2);sampler(p,"planarMap",7);const char* names[]={"mapNormal","mapRough","mapMetal","mapAO"};if(!simple)for(int i=0;i<4;i++)sampler(p,names[i],3+i);
 glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,shadow.tex);glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,panorama);glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,hasPlanar&&!reflectPass?waterReflection.tex:0);glActiveTexture(GL_TEXTURE0);
 GLuint boundVbo=0;
 std::array<GLuint,5> bound;bound.fill(~GLuint(0));
 bool culling=false;glCullFace(reflectPass?GL_FRONT:GL_BACK);auto batch=[&](const Batch&b,bool cull){if(cull!=culling){if(cull)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);culling=cull;}if(cull)backfaceTriangles+=b.count/3;GLuint vb=b.vbo?b.vbo:buffer;if(boundVbo!=vb){glBindBuffer(GL_ARRAY_BUFFER,vb);attribute(p,"p",3,0);attribute(p,"n",3,12);attribute(p,"color",4,24);attribute(p,"coord",2,40);attribute(p,"tangent",4,48);boundVbo=vb;}if(bound[0]!=b.tex){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,b.tex);bound[0]=b.tex;}u(p,"useTex",b.tex?1.f:0.f);u(p,"mat",float(b.material));u(p,"rough",b.roughness);u(p,"metal",b.metal);u(p,"shadowReceive",b.receive?1.f:0.f);u(p,"groundDetail",b.groundDetail);u(p,"waveFoam",b.waveFoam);glUniform4f(loc(p,"materialInfo"),b.tx,b.ty,b.reflect,b.glass);glUniform4f(loc(p,"waveInfo"),b.waveHeight,b.waveSpeed,b.waveLength,b.waveDir);if(!simple)for(int i=1;i<=4;i++)if(bound[i]!=b.maps.id[i]){glActiveTexture(GL_TEXTURE0+i+2);glBindTexture(GL_TEXTURE_2D,b.maps.id[i]);bound[i]=b.maps.id[i];}if(!simple)glUniform4f(loc(p,"mapFlags"),b.maps.id[1]?1.f:0.f,b.maps.id[2]?1.f:0.f,b.maps.id[3]?1.f:0.f,b.maps.id[4]?1.f:0.f);glDrawArrays(GL_TRIANGLES,b.start,b.count);drawCalls++;};
 auto sameMaterial=[](const Batch&a,const Batch&b){return a.vbo==b.vbo&&a.start+a.count==b.start&&a.tex==b.tex&&a.material==b.material&&a.roughness==b.roughness&&a.metal==b.metal&&a.maps.id==b.maps.id&&a.receive==b.receive&&a.reflect==b.reflect&&a.tx==b.tx&&a.ty==b.ty&&a.glass==b.glass&&a.waveHeight==b.waveHeight&&a.waveSpeed==b.waveSpeed&&a.waveLength==b.waveLength&&a.waveDir==b.waveDir&&a.waveFoam==b.waveFoam&&a.groundDetail==b.groundDetail;};
 Batch pending{};bool have=false,pendingCull=false;
 if(layer!=2)for(auto&b:batches)if(!b.transparent&&(!reflectPass||(b.material!=2&&b.hi.y>=reflectionY+.014f))&&passVisible(b)){bool c=canCullBack(b,e.eye,cfg.backfaceCulling)&&(!reflectPass||b.lo.y>=reflectionY+.02f);if(have&&pendingCull==c&&sameMaterial(pending,b)){pending.count+=b.count;mergedDraws++;}else{if(have)batch(pending,pendingCull);pending=b;pendingCull=c;have=true;}}if(have)batch(pending,pendingCull);std::vector<const Batch*> transparent;if(layer!=1)for(auto&b:batches)if(b.transparent&&!reflectPass&&passVisible(b))transparent.push_back(&b);std::stable_sort(transparent.begin(),transparent.end(),[&](const Batch*a,const Batch*b){return dot(a->center-e.eye,a->center-e.eye)>dot(b->center-e.eye,b->center-e.eye);});
 if(!transparent.empty()){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);for(auto*b:transparent)batch(*b,false);}glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glCullFace(GL_BACK);glDisable(GL_DEPTH_TEST);glActiveTexture(GL_TEXTURE0);
 }
 // One horizontal reflection plane per frame (bounded half-resolution target).
 // World-space clipping is performed in the material shader; no scene mutation.
 uint64_t planarHits=0,lastPlanarKey=~uint64_t(0),lastPlanarMesh=~uint64_t(0),lastPlanarShadow=~uint64_t(0);M lastPlanarView{};float lastPlanarTime=-1,lastPlanarY=0;
 void renderPlanar(const M&m,const EnvironmentRender&e,const RenderConfig&cfg,const std::vector<SceneLight>&lights,float sunPower,float t,GLuint panorama,int screenW,int screenH,float planeY,uint64_t visualKey=0){bool previous=hasPlanar;hasPlanar=false;if(!cfg.planarWater||!cfg.reflection||cfg.resolution<=75){waterReflection.reset();return;}if(!std::isfinite(planeY)||e.eye.y<=planeY+.05f){planarSkipped++;return;}int w=std::max(1,std::min(1024,screenW/2)),h=std::max(1,std::min(768,screenH/2));if(cfg.reflectionHz>0&&previous&&waterReflection.fb&&waterReflection.w==w&&waterReflection.h==h&&lastPlanarKey==visualKey&&lastPlanarMesh==meshRevision&&lastPlanarShadow==shadowUpdates&&lastPlanarY==planeY&&!memcmp(m.m,lastPlanarView.m,sizeof(m.m))&&t>=lastPlanarTime&&t-lastPlanarTime<1.f/cfg.reflectionHz){hasPlanar=true;planarHits++;return;}planarUpdates++;if(!waterReflection.ensure(w,h,false))return;lastPlanarKey=visualKey;lastPlanarMesh=meshRevision;lastPlanarShadow=shadowUpdates;lastPlanarY=planeY;lastPlanarView=m;lastPlanarTime=t;reflectionY=planeY;M mirror=M::identity();mirror.m[5]=-1;mirror.m[13]=2*planeY;reflectionVP=m*mirror;EnvironmentRender reflected=e;reflected.eye.y=2*planeY-e.eye.y;glBindFramebuffer(GL_FRAMEBUFFER,waterReflection.fb);glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDepthMask(GL_TRUE);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);draw(reflectionVP,reflected,cfg,lights,sunPower,t,panorama,true,1);drawSky(reflectionVP,reflected,t,panorama,true);glBindFramebuffer(GL_FRAMEBUFFER,0);glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,waterReflection.tex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glActiveTexture(GL_TEXTURE0);hasPlanar=true;}
 void finish(bool off,int x,int y,int w,int h,const EnvironmentRender&e,const RenderConfig&cfg,float time){if(!off)return;glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(x,y,w,h);glDisable(GL_DEPTH_TEST);glUseProgram(postProgram);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,target.tex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,cfg.nearest?GL_NEAREST:GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,cfg.nearest?GL_NEAREST:GL_LINEAR);sampler(postProgram,"image",0);u(postProgram,"brightness",e.brightness);u(postProgram,"contrast",e.contrast);u(postProgram,"saturation",e.saturation);u(postProgram,"vignette",e.vignette);u(postProgram,"grain",e.grain);u(postProgram,"scan",e.scan);u(postProgram,"poster",e.poster);u(postProgram,"time",fmodf(time,4096));quad(postProgram);}
};
