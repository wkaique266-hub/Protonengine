// Native GLES2 scene renderer. UI is composited separately at device resolution.
struct RenderConfig {
 int fps=60, resolution=100, texture=1024, shadow=1024, shadowDistance=28, reflect=100, aniso=2;
 bool fpsDisplay=false,vsync=true,nearest=false,fb16=false,fakeShadow=true,reflection=true,mips=true,tex16=false,sky=true,clouds=true;
 J json() const {J j=J::object();
#define SET(k) j[#k]=k
 SET(fps);SET(resolution);SET(texture);SET(shadow);SET(shadowDistance);SET(reflect);SET(aniso);SET(fpsDisplay);SET(vsync);SET(nearest);SET(fb16);SET(fakeShadow);SET(reflection);SET(mips);SET(tex16);SET(sky);SET(clouds);
#undef SET
 return j;}
 void load(const J&j){
#define I(k,lo,hi) k=int(clamp(j.get(#k).number(k),lo,hi))
#define B(k) k=j.get(#k).boolean(k)
 I(fps,0,200);I(resolution,25,150);I(texture,256,2048);I(shadow,0,2048);I(shadowDistance,14,80);I(reflect,50,200);I(aniso,0,8);
 B(fpsDisplay);B(vsync);B(nearest);B(fb16);B(fakeShadow);B(reflection);B(mips);B(tex16);B(sky);B(clouds);
#undef I
#undef B
 }
 void preset(int i){int f=fps;bool show=fpsDisplay,sync=vsync;*this=RenderConfig();fps=f;fpsDisplay=show;vsync=sync;
  if(i==0){resolution=75;texture=512;shadow=0;reflection=false;aniso=0;clouds=false;fb16=true;}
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
struct LitVert {V3 p,n;C c;float u,v;};
struct Batch {int start,count;GLuint tex;int material;bool cast,transparent;float roughness,metal;};
struct SceneRender {
 GLuint skyProgram=0,litProgram=0,shadowProgram=0,postProgram=0,buffer=0,quadBuffer=0;RenderTarget target,shadow;std::vector<LitVert> vertices;std::vector<Batch> batches;M lightVP=M::identity();bool hasShadow=false,ok=false,attempted=false;int activeW=0,activeH=0;
 static GLuint make(const char*v,const char*f){GLuint a=Gfx::shader(GL_VERTEX_SHADER,v),b=Gfx::shader(GL_FRAGMENT_SHADER,f);if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return 0;}GLuint p=glCreateProgram();glAttachShader(p,a);glAttachShader(p,b);glLinkProgram(p);glDeleteShader(a);glDeleteShader(b);GLint linked=0;glGetProgramiv(p,GL_LINK_STATUS,&linked);if(!linked){glDeleteProgram(p);return 0;}return p;}
 bool init(){if(ok)return true;if(attempted)return false;attempted=true;
 const char* quad=R"(attribute vec2 pos;varying vec2 uv;void main(){uv=pos;gl_Position=vec4(pos,0.,1.);})";
 skyProgram=make(quad,R"(#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec2 uv;uniform vec3 forward,right,up,zen,horizon,ground,sun,sunColor;uniform float cloud,exposure,day,stars,enabled,sunOn,time,sunSize,cloudSpeed,usePanorama;uniform sampler2D panorama;
 float hash(vec2 p){p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+19.19);return fract(p.x*p.y);}
 float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
 float fbm(vec2 p){return noise(p)*.49+noise(p*2.03)*.25+noise(p*4.11)*.14+noise(p*8.05)*.075+noise(p*16.1)*.045;}
 void main(){vec3 d=normalize(forward+right*uv.x+up*uv.y);float y=d.y;vec3 col=mix(horizon,zen,pow(max(0.,y),.52));col=mix(col,ground,(1.-smoothstep(-.45,0.,y)));col*=mix(vec3(.07,.10,.21),vec3(1.),day);
 float sd=max(0.,dot(d,sun));col+=sunOn*sunColor*(pow(sd,24.)*.19+pow(sd,190.)*.30+smoothstep(1.-.0014*sunSize,1.-.0007*sunSize,sd)*1.35)*max(.04,day);
 if(y>.002&&cloud>.01){vec2 p=d.xz/(y+.20)*5.5+vec2(time*.04*cloudSpeed,2.6);float n=fbm(p);float threshold=.68-cloud*.38;float c=smoothstep(threshold-.035,threshold+.12,n)*smoothstep(.002,.075,y);float edge=fbm(p+sun.xz*.13);float lighting=clamp(.55+(n-edge)*2.8+(n-threshold)*1.4,0.,1.);vec3 cc=mix(vec3(.49,.55,.66),vec3(1.,.99,.96),lighting)*mix(.25,1.,day);cc=mix(cc,cc*sunColor,.32*pow(sd,3.));col=mix(col,cc,c*.96);}
 if(stars>.01&&y>0.){vec2 p=d.xz/(y+.45)*180.;float n=hash(floor(p));float s=(1.-smoothstep(.07,.28,length(fract(p)-.5)))*step(.992,n);col+=s*stars*vec3(.85,.92,1.);}
 if(usePanorama>.5){vec2 eq=vec2(atan(d.z,d.x)/6.283185+.5,.5-asin(clamp(d.y,-1.,1.))/3.141593);col=texture2D(panorama,eq).rgb;}float dither=(hash(gl_FragCoord.xy)-.5)/255.;gl_FragColor=vec4(clamp(mix(horizon,col,enabled)*exposure+dither,0.,1.),1.);}
 )");
 shadowProgram=make(R"(attribute vec3 p;uniform mat4 m;void main(){gl_Position=m*vec4(p,1.);})",
 R"(precision mediump float;void main(){float z=min(gl_FragCoord.z,.9999)*255.;gl_FragColor=vec4(floor(z)/255.,fract(z),0.,1.);})");
 litProgram=make(R"(attribute vec3 p,n;attribute vec4 color;attribute vec2 coord;uniform mat4 m,sm;varying vec3 wp,norm;varying vec4 c,shadowPos;varying vec2 uv;void main(){wp=p;norm=n;c=color;uv=coord;shadowPos=sm*vec4(p,1.);gl_Position=m*vec4(p,1.);})",
 R"(precision mediump float;varying vec3 wp,norm;varying vec4 c,shadowPos;varying vec2 uv;uniform sampler2D image,shadowMap;uniform vec3 eye,sun,sunColor,skyColor,fogColor,pointPos,pointColor;uniform float useTex,mat,shadowOn,shadowStep,reflectivity,day,sunPower,pointPower,pointRange,fog,fogNear,fogFar,rough,metal,time;
 float lookup(vec2 uv,float z){vec2 p=texture2D(shadowMap,uv).rg;return step(z,p.x+p.y/255.);}
 void main(){vec4 base=c;if(useTex>.5)base*=texture2D(image,uv);if(base.a<.01)discard;vec3 N=normalize(norm);if(!gl_FrontFacing)N=-N;vec3 V=normalize(eye-wp);float nd=max(0.,dot(N,sun));vec3 p=shadowPos.xyz/shadowPos.w*.5+.5;float sh=1.;
 if(shadowOn>.5&&p.x>0.001&&p.x<.999&&p.y>.001&&p.y<.999&&p.z>0.&&p.z<1.){float z=p.z-max(.0012,.003*(1.-nd));vec2 e=vec2(shadowStep,0.);sh=.25*(lookup(p.xy+e,z)+lookup(p.xy-e,z)+lookup(p.xy+e.yx,z)+lookup(p.xy-e.yx,z));sh=mix(.34,1.,sh);}
 vec3 L=pointPos-wp;float pd=length(L);float pl=pointPower*max(0.,1.-pd/max(.1,pointRange));pl*=pl*max(0.,dot(N,normalize(L)));
 vec3 ambient=mix(vec3(.19,.23,.34),vec3(.45,.46,.49),day)*(.8+max(0.,N.y)*.23);
 vec3 direct=sunColor*nd*sh*sunPower*.74*day;vec3 lit=base.rgb*(ambient+direct+pointColor*pl);
 vec3 H=normalize(sun+V);float spec=pow(max(0.,dot(N,H)),mix(100.,6.,rough))*sh*day;
 vec3 ref=mix(vec3(.32,.34,.38),mix(vec3(.68,.78,.89),skyColor,.4),smoothstep(-.35,.6,reflect(-V,N).y))*(.28+.72*day);ref=mix(vec3(.24)*day,ref,clamp(reflectivity,0.,1.));
 lit+=mix(vec3(.12),base.rgb,metal)*spec*reflectivity*(.18+metal*.5);
 if(mat>.5&&mat<1.5)lit=base.rgb;
 if(mat>1.5&&mat<2.5){float wave=sin(wp.x*3.+time*1.2)*cos(wp.z*3.5-time);vec3 wn=normalize(N+vec3(wave*.18,0.,sin(wp.z*5.+time)*.12));float fres=pow(1.-max(0.,dot(wn,V)),3.);lit=mix(vec3(.025,.24,.32),ref,.34+fres*.6)+spec*.5;lit+=wave*.025;}
 if(mat>2.5&&mat<3.5)lit=mix(base.rgb*.38,ref*base.rgb,.70)+spec*.95;
 if(mat>3.5&&mat<4.5)lit=base.rgb*(.30+floor(nd*4.)*.18*sh);
 if(mat>4.5&&mat<5.5){float fres=pow(1.-max(0.,dot(N,V)),3.);lit=mix(base.rgb,ref,.45+fres*.4);base.a=.26+fres*.50;}
 if(mat>5.5&&mat<6.5)lit=ref*.95+spec*.4;
 if(mat>6.5)lit=base.rgb;
 float f=smoothstep(fogNear,fogFar,length(eye-wp))*fog;lit=mix(lit,fogColor,f);
 gl_FragColor=vec4(clamp(lit,0.,1.),base.a);}
 )");
 postProgram=make(quad,R"(precision mediump float;varying vec2 uv;uniform sampler2D image;uniform float brightness,contrast,saturation,vignette,grain,scan,poster,time;void main(){vec2 t=uv*.5+.5;vec3 c=texture2D(image,t).rgb;float lum=dot(c,vec3(.299,.587,.114));c=mix(vec3(lum),c,saturation);c=(c-.5)*contrast+.5;c*=brightness;c*=1.-vignette*smoothstep(.15,1.4,dot(uv,uv));float noise=fract(sin(dot(mod(gl_FragCoord.xy,256.),vec2(12.98,78.23))+time)*4375.);c+=(noise-.5)*grain;c*=1.-scan*mod(gl_FragCoord.y,2.);if(poster>1.)c=floor(c*poster+.5)/poster;gl_FragColor=vec4(clamp(c,0.,1.),1.);})");
 glGenBuffers(1,&buffer);glGenBuffers(1,&quadBuffer);glBindBuffer(GL_ARRAY_BUFFER,quadBuffer);const float q[]={-1,-1,1,-1,1,1,-1,-1,1,1,-1,1};glBufferData(GL_ARRAY_BUFFER,sizeof(q),q,GL_STATIC_DRAW);
 ok=skyProgram&&litProgram&&shadowProgram&&postProgram&&buffer&&quadBuffer;return ok;}
 void reset(){target.reset();shadow.reset();for(auto p:{skyProgram,litProgram,shadowProgram,postProgram})if(p)glDeleteProgram(p);if(buffer)glDeleteBuffers(1,&buffer);if(quadBuffer)glDeleteBuffers(1,&quadBuffer);skyProgram=litProgram=shadowProgram=postProgram=buffer=quadBuffer=0;ok=false;attempted=false;vertices.clear();batches.clear();}
 static void u(GLuint p,const char*n,float x){glUniform1f(glGetUniformLocation(p,n),x);}
 static void u(GLuint p,const char*n,V3 x){glUniform3f(glGetUniformLocation(p,n),x.x,x.y,x.z);}
 static void u(GLuint p,const char*n,C x){glUniform3f(glGetUniformLocation(p,n),x.r,x.g,x.b);}
 static void u(GLuint p,const char*n,const M&x){glUniformMatrix4fv(glGetUniformLocation(p,n),1,GL_FALSE,x.m);}
 static void sampler(GLuint p,const char*n,int x){glUniform1i(glGetUniformLocation(p,n),x);}
 void quad(GLuint p){glBindBuffer(GL_ARRAY_BUFFER,quadBuffer);GLint a=glGetAttribLocation(p,"pos");glEnableVertexAttribArray(a);glVertexAttribPointer(a,2,GL_FLOAT,GL_FALSE,0,nullptr);glDrawArrays(GL_TRIANGLES,0,6);}
 void clear(){vertices.clear();batches.clear();}
 int material(const Obj&o){auto s=o.raw.get("surface").str("default");if(s=="water")return 2;if(s=="metal")return 3;if(s=="toon")return 4;if(s=="glass")return 5;if(s=="mirror")return 6;return o.material=="basic"?1:0;}
 void append(const std::vector<Vertex>&v,const M&tr,GLuint tex,int mat,bool cast=true,float rough=.62f,float metal=0,bool smooth=false){if(v.empty()||vertices.size()+v.size()>1800000)return;int start=vertices.size();
  for(size_t k=0;k+2<v.size();k+=3){V3 p[3];for(int j=0;j<3;j++){auto&a=v[k+j];p[j]=transform(tr,{a.x,a.y,a.z});}V3 n=unit(cross(p[1]-p[0],p[2]-p[0]));for(int j=0;j<3;j++){auto&a=v[k+j];V3 nn=n;if(smooth){V3 center=transform(tr,{0,0,0});nn=unit(p[j]-center);}vertices.push_back({p[j],nn,{a.r,a.g,a.b,a.a},a.u,a.v});}}
  if(int(vertices.size())>start)batches.push_back({start,int(vertices.size())-start,tex,mat,cast,mat==5||mat==7,rough,metal});
 }
 void model(GLModel&model,const M&tr,const Obj&o,float t,GLuint overrideTexture=0){auto mats=model.pose(o.animPlay?o.animClip:-1,t,o.animLoop);for(auto&p:model.parts){if(vertices.size()+p.idx.size()>1800000)continue;auto pos=model.positions(p,mats);for(auto&x:pos)x=transform(tr,x);std::vector<V3> normals(pos.size());for(size_t k=0;k+2<p.idx.size();k+=3){unsigned a=p.idx[k],b=p.idx[k+1],c=p.idx[k+2];V3 n=cross(pos[b]-pos[a],pos[c]-pos[a]);for(unsigned i:{a,b,c})normals[i]=normals[i]+n;}for(auto&n:normals)n=unit(n);int start=vertices.size();C c=p.tint;if(o.tintCustom){c.r*=o.tint.r;c.g*=o.tint.g;c.b*=o.tint.b;}for(auto i:p.idx){auto&x=p.verts[i];vertices.push_back({pos[i],normals[i],c,x.u,x.v});}int mat=material(o);batches.push_back({start,int(vertices.size())-start,overrideTexture?overrideTexture:model.texture(p.tex),mat,true,mat==5||c.a<.99f,envNum(o.raw,"roughness",p.roughness,0,1),envNum(o.raw,"metallic",p.metallic,0,1)});}}
 void attribute(GLuint p,const char*n,int size,int offset){GLint a=glGetAttribLocation(p,n);if(a<0)return;glEnableVertexAttribArray(a);glVertexAttribPointer(a,size,GL_FLOAT,GL_FALSE,sizeof(LitVert),(void*)(intptr_t)offset);}
 void shadowPass(const EnvironmentRender&e,const RenderConfig&cfg,V3 focus){hasShadow=false;if(cfg.shadow<=0){shadow.reset();return;}if(!e.sunEnabled||e.sun.y<.08f||vertices.empty())return;int n=cfg.shadow;if(!shadow.ensure(n,n,false))return;
 float range=cfg.shadowDistance*.5f;V3 s=e.sun;if(fabsf(s.y)>.98f)s=unit(s+V3{.02f,0,0});M ort=M::identity();ort.m[0]=ort.m[5]=1/range;ort.m[10]=-2/(range*5);ort.m[14]=-1;lightVP=ort*lookAt(focus+s*range*2.5f,focus);glBindFramebuffer(GL_FRAMEBUFFER,shadow.fb);glViewport(0,0,n,n);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glUseProgram(shadowProgram);u(shadowProgram,"m",lightVP);glBindBuffer(GL_ARRAY_BUFFER,buffer);attribute(shadowProgram,"p",3,0);for(auto&b:batches)if(b.cast&&!b.transparent)glDrawArrays(GL_TRIANGLES,b.start,b.count);glBindFramebuffer(GL_FRAMEBUFFER,0);hasShadow=true;
 }
 void upload(){glBindBuffer(GL_ARRAY_BUFFER,buffer);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(LitVert),vertices.data(),GL_STREAM_DRAW);}
 bool start(int x,int y,int w,int h,const RenderConfig&cfg){int a=std::min(2560,std::max(1,w*cfg.resolution/100)),b=std::min(1600,std::max(1,h*cfg.resolution/100));bool off=target.ensure(a,b,cfg.fb16);glBindFramebuffer(GL_FRAMEBUFFER,off?target.fb:0);activeW=off?a:w;activeH=off?b:h;glViewport(off?0:x,off?0:y,activeW,activeH);glEnable(GL_SCISSOR_TEST);glScissor(off?0:x,off?0:y,activeW,activeH);glClearColor(.3f,.4f,.5f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);return off;}
 void drawSky(const M&m,const EnvironmentRender&e,float time,GLuint panorama=0){glDisable(GL_DEPTH_TEST);glUseProgram(skyProgram);M inv=inverseMatrix(m);auto ray=[&](float x,float y){V3 p[2];for(int i=0;i<2;i++){float z=i?.5f:-1.f,w=inv.m[3]*x+inv.m[7]*y+inv.m[11]*z+inv.m[15];p[i]={(inv.m[0]*x+inv.m[4]*y+inv.m[8]*z+inv.m[12])/w,(inv.m[1]*x+inv.m[5]*y+inv.m[9]*z+inv.m[13])/w,(inv.m[2]*x+inv.m[6]*y+inv.m[10]*z+inv.m[14])/w};}return p[1]-p[0];};V3 f=ray(0,0),r=ray(1,0)-f,up=ray(0,1)-f;float len=sqrtf(dot(f,f));if(len<1e-6)len=1;u(skyProgram,"forward",f*(1/len));u(skyProgram,"right",r*(1/len));u(skyProgram,"up",up*(1/len));u(skyProgram,"zen",e.zen);u(skyProgram,"horizon",e.horizon);u(skyProgram,"ground",e.ground);u(skyProgram,"sun",e.sun);u(skyProgram,"sunColor",e.sunColor);u(skyProgram,"cloud",e.clouds?e.cloud:0);u(skyProgram,"exposure",e.exposure);u(skyProgram,"day",e.daylight);u(skyProgram,"stars",e.stars);u(skyProgram,"enabled",e.sky?1.f:0.f);u(skyProgram,"sunOn",e.sunEnabled?1.f:0.f);u(skyProgram,"time",fmodf(time,4096));u(skyProgram,"sunSize",std::max(.01f,e.sunSize));u(skyProgram,"cloudSpeed",e.cloudSpeed);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,panorama);sampler(skyProgram,"panorama",0);u(skyProgram,"usePanorama",panorama?1.f:0.f);quad(skyProgram);}
 void draw(const M&m,const EnvironmentRender&e,const RenderConfig&cfg,V3 pp,C pc,float power,float range,float sunPower,float t){if(vertices.empty())return;glEnable(GL_DEPTH_TEST);glUseProgram(litProgram);u(litProgram,"m",m);u(litProgram,"sm",lightVP);u(litProgram,"eye",e.eye);u(litProgram,"sun",e.sun);u(litProgram,"sunColor",e.sunColor);u(litProgram,"skyColor",e.zen);u(litProgram,"pointPos",pp);u(litProgram,"pointColor",pc);u(litProgram,"pointPower",power);u(litProgram,"pointRange",range);u(litProgram,"sunPower",e.sunEnabled?sunPower:0.f);u(litProgram,"day",e.daylight);u(litProgram,"fogColor",e.fogColor);u(litProgram,"fog",e.fog);u(litProgram,"fogNear",e.fogNear);u(litProgram,"fogFar",e.fogFar);u(litProgram,"time",fmodf(t,4096));u(litProgram,"shadowOn",hasShadow?1.f:0.f);u(litProgram,"shadowStep",hasShadow?1.f/shadow.w:0.f);u(litProgram,"reflectivity",cfg.reflection?cfg.reflect/100.f:0.f);sampler(litProgram,"image",0);sampler(litProgram,"shadowMap",2);glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,shadow.tex);glActiveTexture(GL_TEXTURE0);glBindBuffer(GL_ARRAY_BUFFER,buffer);attribute(litProgram,"p",3,0);attribute(litProgram,"n",3,12);attribute(litProgram,"color",4,24);attribute(litProgram,"coord",2,40);
 for(int i=0;i<2;i++){if(i){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);}for(auto&b:batches){if(b.transparent!=bool(i))continue;glBindTexture(GL_TEXTURE_2D,b.tex);u(litProgram,"useTex",b.tex?1.f:0.f);u(litProgram,"mat",float(b.material));u(litProgram,"rough",b.roughness);u(litProgram,"metal",b.metal);glDrawArrays(GL_TRIANGLES,b.start,b.count);}}glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);
 }
 void finish(bool off,int x,int y,int w,int h,const EnvironmentRender&e,const RenderConfig&cfg,float time){if(!off)return;glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(x,y,w,h);glDisable(GL_DEPTH_TEST);glUseProgram(postProgram);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,target.tex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,cfg.nearest?GL_NEAREST:GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,cfg.nearest?GL_NEAREST:GL_LINEAR);sampler(postProgram,"image",0);u(postProgram,"brightness",e.brightness);u(postProgram,"contrast",e.contrast);u(postProgram,"saturation",e.saturation);u(postProgram,"vignette",e.vignette);u(postProgram,"grain",e.grain);u(postProgram,"scan",e.scan);u(postProgram,"poster",e.poster);u(postProgram,"time",fmodf(time,4096));quad(postProgram);}
};
