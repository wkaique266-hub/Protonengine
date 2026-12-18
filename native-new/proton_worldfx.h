// Procedural geometry and bounded CPU particle effects; data remains in world.json.
float fractf(float x){return x-floorf(x);}
float rand01(unsigned x){x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;x^=x>>16;return (x&0xffffff)/16777216.f;}
float terrainNoise(float x,float z,unsigned seed){int a=int(floorf(x)),b=int(floorf(z));float u=fractf(x),v=fractf(z);u=u*u*(3-2*u);v=v*v*(3-2*v);auto h=[&](int i,int j){return rand01(unsigned(i)*73856093U^unsigned(j)*19349663U^seed);};return (h(a,b)*(1-u)+h(a+1,b)*u)*(1-v)+(h(a,b+1)*(1-u)+h(a+1,b+1)*u)*v;}
const char* terrainName(int i){const char* a[]={"montanhas","colinas","ilha","vale","canion","planicie","dunas","vulcao"};return a[std::max(0,std::min(7,i))];}
int terrainIndex(const Obj&o){auto name=o.raw.get("terrainStyle").str("montanhas");for(int i=0;i<8;i++)if(name==terrainName(i))return i;return 0;}
float terrainHeight(const Obj&o,float x,float z){unsigned seed=o.raw.get("terrainSeed").integer(321);float n=0,amp=.52f,f=4;for(int i=0;i<4;i++){n+=terrainNoise((x+.5f)*f,(z+.5f)*f,seed+i*73)*amp;f*=2.01f;amp*=.5f;}float r=hypotf(x,z),val=0;switch(terrainIndex(o)){
 case 0:val=powf(n,2.2f)*1.5f;break;case 1:val=.19f*n+.05f*cosf(12*x)*cosf(8*z);break;
 case 2:val=(.53f-r)*(.9f+n)-.06f;break;case 3:val=std::max(.01f,fabsf(x+.09f*sinf(z*13))-.10f)*1.05f+n*.10f;break;
 case 4:val=clamp((fabsf(x+.07f*sinf(z*12))-.12f)*4,0,.62f)+n*.08f;break;case 5:val=n*.045f;break;
 case 6:val=.07f+.15f*powf(.5f+.5f*sinf(x*24+z*10+3*n),1.6f)+n*.05f;break;
 case 7:val=std::max(0.f,.64f-r*1.22f)+n*.07f-.46f*expf(-r*r*105);break;
 }return val*clamp(float(o.raw.get("terrainAmplitude").number(1)),.05f,5.f);}
bool nativeTerrain(const Obj&o){return o.raw.get("nativeTerrain").boolean(false);}
float nativeGround(const Obj&o,float wx,float wz){if(!nativeTerrain(o)||fabsf(o.s.x)<1e-4||fabsf(o.s.z)<1e-4)return NAN;float yaw=-o.rot.y*PI/180,dx=wx-o.p.x,dz=wz-o.p.z;float x=(cosf(yaw)*dx+sinf(yaw)*dz)/o.s.x,z=(-sinf(yaw)*dx+cosf(yaw)*dz)/o.s.z;if(fabsf(x)>.5f||fabsf(z)>.5f)return NAN;return o.p.y+terrainHeight(o,x,z)*o.s.y;}
void terrainMesh(const Obj&o,std::vector<Vertex>&v,int n){n=std::max(12,std::min(n,80));std::vector<V3> grid((n+1)*(n+1));std::vector<C> cs(grid.size());for(int z=0;z<=n;z++)for(int x=0;x<=n;x++){int i=z*(n+1)+x;float a=float(x)/n-.5f,b=float(z)/n-.5f,h=terrainHeight(o,a,b);grid[i]={a,h,b};float sl=hypotf(terrainHeight(o,a+.01f,b)-h,terrainHeight(o,a,b+.01f)-h)*80;int style=terrainIndex(o);C c=style==6?rgb(0xc3a779):style==7?rgb(0x5a4b44):style==4?rgb(0xb3865d):h<.06f&&style==2?rgb(0xd6c394):rgb(0x6b8850);if(sl>.48f&&style!=6)c=rgb(0x85796b);if(h>.55&&style==0)c=rgb(0xe2e3df);float f=.85f+.24f*terrainNoise(a*65,b*65,o.id);cs[i]=c.shade(f);}
 auto tri=[&](int a,int b,int c){for(int i:{a,b,c})Gfx::point(v,grid[i],cs[i]);};for(int z=0;z<n;z++)for(int x=0;x<n;x++){int a=z*(n+1)+x,b=a+1,c=a+n+1,d=c+1;tri(a,c,b);tri(b,c,d);}}
const char* particleName(int i){static const char*a[]={"fogo","fumaca","explosao","explosao_pequena","faiscas","chuva","neve","poeira","sangue","magia","portal","fumaca_arma","impacto_bala","vapor","folhas","vaga_lumes"};return a[std::max(0,std::min(15,i))];}
int particleIndex(const Obj&o){std::string s=o.raw.get("particlePreset").str(o.raw.get("effect").str("fogo"));for(int i=0;i<16;i++)if(s==particleName(i))return i;return 0;}
void particleMesh(const Obj&o,V3 eye,float time,bool playing,std::vector<Vertex>&v){
 int kind=particleIndex(o);bool falling=kind==5||kind==6||kind==14,smoke=kind==1||kind==7||kind==11||kind==13,burst=kind==2||kind==3||kind==8||kind==12;int count=int(clamp(o.raw.get("particleCount").number(falling?180:48),1,350));float mult=clamp(o.raw.get("particleSize").number(1),.05f,8),speed=clamp(o.raw.get("particleSpeed").number(1),.01f,8);bool loop=o.raw.get("particleLoop").boolean(!burst);if(!o.raw.get("particlePlay").boolean(true))return;
 V3 f=unit(eye-o.p),right=unit(cross({0,1,0},f)),up=unit(cross(f,right));float t=playing?time*speed:.85f;float spread=falling?5.f:smoke?.45f:.6f;
 auto random=[&](int a,int b){return rand01(unsigned(o.id)*13671U+unsigned(a)*131071U+unsigned(b)*4567U);};
 for(int i=0;i<count;i++){float life=falling?(kind==5?.85f:5.f):smoke?3.f:burst?1.6f:1.3f;life*=.75f+random(i,0)*.5f;float u=loop?fractf(t/life+random(i,1)):t/life;if(u<0||u>=1)continue;float a=random(i,2)*2*PI,r=random(i,3)*spread;V3 p=o.p+V3{cosf(a)*r,0,sinf(a)*r};float alpha=(1-u)*.8f,size=.09f;
 C c=rgb(0xff7a28);if(falling){p.y+=(1-u)*6.f;p.x+=sinf(u*5+a)*.25f;size=kind==5?.035f:.075f;c=kind==14?rgb(0xb1a04d):kind==5?rgb(0xb2d5ff):WHITE;alpha=.65f;}
 else if(smoke){p.y+=u*2.5f;p.x+=sinf(a+u*2)*u;size=.14f+u*.65f;c=rgb(kind==13?0xd1e0e9:0x737777);alpha*=.45f;}
 else if(burst||kind==4){float vel=1.3f+random(i,4)*3;p=o.p+V3{cosf(a)*vel*u,vel*u-2.1f*u*u,sinf(a)*vel*u};size=kind==4?.045f:.12f+u*.13f;c=kind==8?rgb(0xb02b28):rgb(0xffbf57);}
 else if(kind==9||kind==10||kind==15){float ph=a+t*.9f;p=o.p+V3{cosf(ph)*(.55f+r),sinf(ph)*.65f+u*.45f,sinf(ph)*(.55f+r)};c=rgb(kind==15?0xe1f28a:kind==10?0xa58cff:0x55e4fd);size=.065f+random(i,4)*.12f;alpha=.5f+.4f*sinf(t*3+a);}
 else{p.y+=u*1.8f;p.x+=sinf(u*7+a)*.14f;p.z+=cosf(u*7+a)*.14f;size=.15f*(1-u)+.035f;c={1,.25f+.65f*(1-u),.04f,1};}
 size*=mult*std::max(.1f,(fabsf(o.s.x)+fabsf(o.s.y)+fabsf(o.s.z))/3);if(o.tintCustom){c.r*=o.tint.r;c.g*=o.tint.g;c.b*=o.tint.b;}c.a=alpha;C edge=c;edge.a=0;
 float height=kind==5?size*7:kind==4?size*3:size;V3 a0=p-right*size-up*height,b=p+right*size-up*height,d=p-right*size+up*height,e=p+right*size+up*height;
 for(auto pair:{std::pair<V3,V3>{a0,b},{b,e},{e,d},{d,a0}}){Gfx::point(v,p,c);Gfx::point(v,pair.first,edge);Gfx::point(v,pair.second,edge);}
 }}
