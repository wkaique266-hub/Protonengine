#include <android/native_activity.h>
#include <android/window.h>
#include <android/keycodes.h>
#include <time.h>
#include <android/native_window.h>
#include <android/input.h>
#include <android/looper.h>
#include <android/choreographer.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "glyphs.h"

namespace proton {
constexpr float PI=3.14159265358979f;
float clamp(float x,float a,float b){return std::max(a,std::min(x,b));}
struct V3{
 float x=0,y=0,z=0;
 V3 operator+(V3 b)const{return{x+b.x,y+b.y,z+b.z};}
 V3 operator-(V3 b)const{return{x-b.x,y-b.y,z-b.z};}
 V3 operator*(float s)const{return{x*s,y*s,z*s};}
};
float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V3 cross(V3 a,V3 b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
V3 unit(V3 a){float l=std::sqrt(dot(a,a));return l>1e-7f?a*(1.f/l):V3{0,1,0};}
struct M{float m[16]{};static M identity(){M a;a.m[0]=a.m[5]=a.m[10]=a.m[15]=1;return a;}};
M operator*(const M&a,const M&b){M r;for(int c=0;c<4;c++)for(int k=0;k<4;k++)for(int j=0;j<4;j++)r.m[c*4+j]+=a.m[k*4+j]*b.m[c*4+k];return r;}
M translate(V3 p){M m=M::identity();m.m[12]=p.x;m.m[13]=p.y;m.m[14]=p.z;return m;}
M scale(V3 p){M m=M::identity();m.m[0]=p.x;m.m[5]=p.y;m.m[10]=p.z;return m;}
M rotate(V3 d){
 float x=d.x*PI/180,y=d.y*PI/180,z=d.z*PI/180;
 M a=M::identity(),b=a,c=a;
 a.m[5]=a.m[10]=cosf(x);a.m[6]=sinf(x);a.m[9]=-sinf(x);
 b.m[0]=b.m[10]=cosf(y);b.m[2]=-sinf(y);b.m[8]=sinf(y);
 c.m[0]=c.m[5]=cosf(z);c.m[1]=sinf(z);c.m[4]=-sinf(z);return c*b*a;
}
M perspective(float aspect){M m;float f=1.f/tanf(48.f*PI/360.f);m.m[0]=f/aspect;m.m[5]=f;m.m[10]=-1.001f;m.m[11]=-1;m.m[14]=-.2001f;return m;}
M lookAt(V3 eye,V3 target){
 V3 f=unit(target-eye),s=unit(cross(f,{0,1,0})),u=cross(s,f);
 M m=M::identity();m.m[0]=s.x;m.m[4]=s.y;m.m[8]=s.z;m.m[1]=u.x;m.m[5]=u.y;m.m[9]=u.z;
 m.m[2]=-f.x;m.m[6]=-f.y;m.m[10]=-f.z;m.m[12]=-dot(s,eye);m.m[13]=-dot(u,eye);m.m[14]=dot(f,eye);return m;
}
M ortho(float w,float h){M m=M::identity();m.m[0]=2/w;m.m[5]=-2/h;m.m[12]=-1;m.m[13]=1;return m;}
struct C{float r,g,b,a;C shade(float f)const{return{r*f,g*f,b*f,a};}};
C rgb(unsigned c){return{((c>>16)&255)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,1};}
const C BG=rgb(0x13171c),PANEL=rgb(0x20262d),BORDER=rgb(0x353e47),TEXT=rgb(0xe5ebf0),MUTED=rgb(0x9da9b5),ACC=rgb(0x31c7d8),FIELD=rgb(0x161c22);
struct Vertex{float x,y,z,r,g,b,a;};
struct R{float x,y,w,h;bool inside(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}};
struct Gfx{
 GLuint prog=0,vbo=0;GLint pos=-1,col=-1,matrix=-1;std::vector<Vertex> ui;
 static GLuint shader(GLenum type,const char*s){
  GLuint sh=glCreateShader(type);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);
  GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char log[512];glGetShaderInfoLog(sh,sizeof log,nullptr,log);__android_log_print(ANDROID_LOG_ERROR,"Proton","shader: %s",log);glDeleteShader(sh);return 0;}return sh;
 }
 bool init(){
  const char*vs="attribute vec3 p;attribute vec4 color;uniform mat4 m;varying vec4 c;void main(){gl_Position=m*vec4(p,1.);c=color;}";
  const char*fs="precision mediump float;varying vec4 c;void main(){gl_FragColor=c;}";
  GLuint a=shader(GL_VERTEX_SHADER,vs),b=shader(GL_FRAGMENT_SHADER,fs);
  if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return false;}
  prog=glCreateProgram();glAttachShader(prog,a);glAttachShader(prog,b);glLinkProgram(prog);glDeleteShader(a);glDeleteShader(b);
  GLint ok=0;glGetProgramiv(prog,GL_LINK_STATUS,&ok);if(!ok)return false;
  pos=glGetAttribLocation(prog,"p");col=glGetAttribLocation(prog,"color");matrix=glGetUniformLocation(prog,"m");glGenBuffers(1,&vbo);ui.reserve(140000);return vbo!=0;
 }
 void reset(){if(vbo)glDeleteBuffers(1,&vbo);if(prog)glDeleteProgram(prog);vbo=prog=0;ui.clear();}
 static void point(std::vector<Vertex>&v,V3 p,C c){v.push_back({p.x,p.y,p.z,c.r,c.g,c.b,c.a});}
 void draw(const std::vector<Vertex>&v,const M&m,GLenum mode=GL_TRIANGLES){
  if(v.empty()||!prog)return;glUseProgram(prog);glUniformMatrix4fv(matrix,1,GL_FALSE,m.m);glBindBuffer(GL_ARRAY_BUFFER,vbo);
  glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(Vertex),v.data(),GL_STREAM_DRAW);glEnableVertexAttribArray(pos);glEnableVertexAttribArray(col);
  glVertexAttribPointer(pos,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glVertexAttribPointer(col,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)12);glDrawArrays(mode,0,(GLsizei)v.size());
 }
 void tri(float x,float y,float a,float b,float c,float d,C k){point(ui,{x,y,0},k);point(ui,{a,b,0},k);point(ui,{c,d,0},k);}
 void rect(R r,C c){tri(r.x,r.y,r.x+r.w,r.y,r.x+r.w,r.y+r.h,c);tri(r.x,r.y,r.x+r.w,r.y+r.h,r.x,r.y+r.h,c);}
 void border(R r,C c,float t=1){rect({r.x,r.y,r.w,t},c);rect({r.x,r.y+r.h-t,r.w,t},c);rect({r.x,r.y,t,r.h},c);rect({r.x+r.w-t,r.y,t,r.h},c);}
 float textWidth(const std::string&s,float sc){return s.size()*6*sc;}
 void text(float x,float y,const std::string&s,float sc,C c){
  for(unsigned char ch:s){if(ch<32||ch>126)ch='?';const unsigned char*g=glyphs[ch-32];for(int j=0;j<8;j++)for(int i=0;i<5;i++)if(g[j]&(1<<i))rect({x+i*sc,y+j*sc,sc,sc},c);x+=6*sc;}
 }
 void center(R r,const std::string&s,float sc,C c){text(r.x+(r.w-textWidth(s,sc))/2,r.y+(r.h-8*sc)/2,s,sc,c);}
 void button(R r,const std::string&s,bool selected=false){rect(r,selected?rgb(0x164953):FIELD);border(r,selected?ACC:BORDER);center(r,s,1.65f,selected?ACC:TEXT);}
 void flush(float w,float h){draw(ui,ortho(w,h));ui.clear();}
};
struct Obj{int id=0,kind=0,color=0;V3 p{0,.5f,0},rot{},s{1,1,1};float velocity=0;};
const char* kindNames[]={"Cubo","Esfera","Plano","Piramide"};
const C colors[]={rgb(0x63bdd1),rgb(0xf2a75e),rgb(0x9bc873),rgb(0xc0a0f3),rgb(0xcdd4dc),rgb(0x7b8391)};
constexpr int maxObjs=48,maxProjects=12;
struct Project{int number;std::string name;int objects;};
struct App{
 ANativeActivity*a=nullptr;ANativeWindow*win=nullptr;AInputQueue*queue=nullptr;EGLDisplay display=EGL_NO_DISPLAY;EGLSurface surface=EGL_NO_SURFACE;EGLContext context=EGL_NO_CONTEXT;
 Gfx g;int px=0,py=0;float W=1280,H=720,ratio=1;bool ready=false,resumed=false,frameQueued=false,home=true,playing=false,dirty=false;
 std::vector<Obj> objects,backup;std::vector<Project> projects;int selected=-1,nextId=1,project=0,mode=0,scroll=0;
 float yaw=42,pitch=26,dist=9,touchX=0,touchY=0,lastX=0,lastY=0,pinch=0;bool drag=false,inViewport=false;
 double now=0,lastFrame=0;std::string notice;double noticeUntil=0;R view{},left{},right{},bottom{};
 std::string dir;
 explicit App(ANativeActivity*act):a(act),dir(act->internalDataPath?act->internalDataPath:""){objects.reserve(maxObjs);readProjects();}
 std::string path(int n){return dir+"/proton-"+std::to_string(n)+".scene";}
 std::string projectName(int n){return "Projeto "+(n<10?std::string("0"):std::string())+std::to_string(n);}
 void readProjects(){projects.clear();for(int n=1;n<=maxProjects;n++){FILE*f=fopen(path(n).c_str(),"r");if(!f)continue;int magic=0,count=0,id=1;if(fscanf(f,"PROTON1 %d %d",&count,&id)==2&&count>=0&&count<=maxObjs)projects.push_back({n,projectName(n),count});fclose(f);}}
 bool save(){if(project==0||playing)return false;std::string p=path(project),tmp=p+".tmp";FILE*f=fopen(tmp.c_str(),"w");if(!f)return false;
  bool ok=fprintf(f,"PROTON1 %zu %d\n",objects.size(),nextId)>0;
  for(const auto&o:objects)ok=ok&&fprintf(f,"%d %d %d %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g\n",o.id,o.kind,o.color,o.p.x,o.p.y,o.p.z,o.rot.x,o.rot.y,o.rot.z,o.s.x,o.s.y,o.s.z)>0;
  if(fclose(f)!=0)ok=false;if(!ok||rename(tmp.c_str(),p.c_str())!=0){remove(tmp.c_str());return false;}dirty=false;return true;
 }
 void load(int n){
  std::vector<Obj> data;FILE*f=fopen(path(n).c_str(),"r");if(!f){message("Falha ao abrir");return;}int count=0,ni=1;
  bool ok=fscanf(f,"PROTON1 %d %d",&count,&ni)==2&&count>=0&&count<=maxObjs&&ni>=1&&ni<1000000;
  for(int i=0;ok&&i<count;i++){Obj o;ok=fscanf(f,"%d %d %d %f %f %f %f %f %f %f %f %f",&o.id,&o.kind,&o.color,&o.p.x,&o.p.y,&o.p.z,&o.rot.x,&o.rot.y,&o.rot.z,&o.s.x,&o.s.y,&o.s.z)==12&&o.kind>=0&&o.kind<4&&o.color>=0&&o.color<6&&o.id>0;float vals[]={o.p.x,o.p.y,o.p.z,o.rot.x,o.rot.y,o.rot.z,o.s.x,o.s.y,o.s.z};for(float v:vals)if(!std::isfinite(v)||fabsf(v)>10000)ok=false;if(ok&&o.s.x>0&&o.s.y>0&&o.s.z>0)data.push_back(o);else ok=false;}
  fclose(f);if(!ok){message("Cena invalida");return;}objects=std::move(data);nextId=ni;project=n;selected=objects.empty()?-1:0;home=false;dirty=false;playing=false;scroll=0;yaw=42;pitch=26;dist=9;
 }
 void create(){int n=1;for(;n<=maxProjects;n++){bool found=false;for(auto&p:projects)if(p.number==n)found=true;if(!found)break;}if(n>maxProjects){message("Limite de projetos");return;}
  project=n;objects.clear();nextId=1;home=false;playing=false;scroll=0;mode=0;yaw=42;pitch=26;dist=9;add(2);objects.back().s={8,1,8};objects.back().color=5;add(0);objects.back().color=0;selected=(int)objects.size()-1;dirty=true;
  if(save())message("Projeto criado");else message("Erro ao salvar");
 }
 void add(int k){if(objects.size()>=maxObjs){message("Limite de objetos");return;}Obj o;o.id=nextId++;o.kind=k;o.color=k==2?5:k%5;o.p={0,k==2?0.f:.5f,0};o.p.x=k==2?0.f:float(objects.size()%4)*.65f;objects.push_back(o);selected=(int)objects.size()-1;scroll=std::max(0,selected-8);dirty=true;}
 Obj*sel(){return selected>=0&&selected<(int)objects.size()?&objects[selected]:nullptr;}
 void message(const std::string&s){timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);now=ts.tv_sec+ts.tv_nsec*1e-9;notice=s;noticeUntil=now+3.0;}
 bool setup(ANativeWindow*w){
  win=w;display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr))return false;
  EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
  EGLConfig cfg;EGLint n=0;if(!eglChooseConfig(display,attrs,&cfg,1,&n)||!n)return false;
  EGLint format;eglGetConfigAttrib(display,cfg,EGL_NATIVE_VISUAL_ID,&format);ANativeWindow_setBuffersGeometry(win,0,0,format);
  surface=eglCreateWindowSurface(display,cfg,win,nullptr);EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ctx);
  if(surface==EGL_NO_SURFACE||context==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,context))return false;
  eglSwapInterval(display,1);ready=g.init();return ready;
 }
 void teardown(){if(display!=EGL_NO_DISPLAY){if(context!=EGL_NO_CONTEXT&&surface!=EGL_NO_SURFACE&&eglMakeCurrent(display,surface,surface,context))g.reset();eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);eglTerminate(display);}display=EGL_NO_DISPLAY;surface=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;ready=false;win=nullptr;g.prog=g.vbo=0;}
 void layout(){float lw=clamp(W*.185f,190,248),rw=clamp(W*.245f,248,310);if(W-lw-rw<280){lw=W*.20f;rw=W*.24f;}left={0,100,lw,H-210};right={W-rw,100,rw,H-210};view={lw+1,100,W-lw-rw-2,H-210};bottom={0,H-110,W,110};}
 M vp(){float ya=yaw*PI/180,pi=pitch*PI/180;V3 target{0,.55f,0};V3 eye=target+V3{dist*cosf(pi)*sinf(ya),dist*sinf(pi),dist*cosf(pi)*cosf(ya)};return perspective(view.w/view.h)*lookAt(eye,target);}
 bool screen(V3 p,float&x,float&y){M m=vp();float w=m.m[3]*p.x+m.m[7]*p.y+m.m[11]*p.z+m.m[15];if(w<=.01f)return false;float xx=(m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12])/w,yy=(m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13])/w;x=view.x+(xx+1)*view.w*.5f;y=view.y+(1-yy)*view.h*.5f;return true;}
 static void line3(std::vector<Vertex>&v,V3 a,V3 b,C c){Gfx::point(v,a,c);Gfx::point(v,b,c);}
 static void tri3(std::vector<Vertex>&v,V3 a,V3 b,V3 c,C k){V3 normal=unit(cross(b-a,c-a));V3 light=unit({.5f,1.f,.7f});float l=.58f+.42f*std::max(0.f,dot(normal,light));C h=k.shade(l);Gfx::point(v,a,h);Gfx::point(v,b,h);Gfx::point(v,c,h);}
 static void quad(std::vector<Vertex>&v,V3 a,V3 b,V3 c,V3 d,C col){tri3(v,a,b,c,col);tri3(v,a,c,d,col);}
 static void mesh(std::vector<Vertex>&v,int k,C col){
  if(k==2){quad(v,{-.5f,0,-.5f},{-.5f,0,.5f},{.5f,0,.5f},{.5f,0,-.5f},col);return;}
  if(k==1){constexpr int N=16,M=10;auto p=[](int a,int b){float t=a*PI/M,ph=b*2*PI/N;return V3{.5f*sinf(t)*cosf(ph),.5f*cosf(t),.5f*sinf(t)*sinf(ph)};};for(int i=0;i<M;i++)for(int j=0;j<N;j++)quad(v,p(i,j),p(i+1,j),p(i+1,j+1),p(i,j+1),col);return;}
  if(k==3){V3 t{0,.5f,0},a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f};tri3(v,a,b,t,col);tri3(v,b,c,t,col);tri3(v,c,d,t,col);tri3(v,d,a,t,col);quad(v,d,c,b,a,col);return;}
  V3 a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f},e{-.5f,.5f,-.5f},f{.5f,.5f,-.5f},h{.5f,.5f,.5f},i{-.5f,.5f,.5f};quad(v,a,e,f,b,col);quad(v,b,f,h,c,col);quad(v,c,h,i,d,col);quad(v,d,i,e,a,col);quad(v,e,i,h,f,col);quad(v,d,a,b,c,col);
 }
 void scene(){
  int x=(int)(view.x*ratio),y=py-(int)((view.y+view.h)*ratio),w=(int)(view.w*ratio),h=(int)(view.h*ratio);
  if(w<1||h<1)return;glViewport(x,y,w,h);glScissor(x,y,w,h);glEnable(GL_SCISSOR_TEST);glClearColor(.102f,.13f,.157f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);
  M m=vp();std::vector<Vertex> v;v.reserve(2048);
  for(auto&o:objects){v.clear();mesh(v,o.kind,colors[o.color]);g.draw(v,m*translate(o.p)*rotate(o.rot)*scale(o.s));}
  v.clear();for(int i=-12;i<=12;i++){C c=i==0?rgb(0x56636e):rgb(0x39444d);line3(v,{float(i),.004f,-12},{float(i),.004f,12},c);line3(v,{-12,.004f,float(i)},{12,.004f,float(i)},c);}line3(v,{-12,.008f,0},{12,.008f,0},rgb(0xbf5759));line3(v,{0,.008f,-12},{0,.008f,12},rgb(0x528cd3));g.draw(v,m,GL_LINES);
  if(!playing&&sel()){auto&o=*sel();v.clear();V3 b[8];for(int i=0;i<8;i++)b[i]={i&1?.505f:-.505f,i&2?.505f:-.505f,i&4?.505f:-.505f};for(int i=0;i<8;i++)for(int j=1;j<=4;j*=2)if(!(i&j))line3(v,b[i],b[i|j],ACC);glDisable(GL_DEPTH_TEST);g.draw(v,m*translate(o.p)*rotate(o.rot)*scale(o.s),GL_LINES);v.clear();line3(v,o.p,o.p+V3{1.25f,0,0},rgb(0xff6262));line3(v,o.p,o.p+V3{0,1.25f,0},rgb(0x6add87));line3(v,o.p,o.p+V3{0,0,1.25f},rgb(0x629bff));g.draw(v,m,GL_LINES);}
  glDisable(GL_DEPTH_TEST);glViewport(0,0,px,py);
 }
 std::string objectName(const Obj&o){return std::string(kindNames[o.kind])+" "+std::to_string(o.id);}
 void drawHome(){
  g.rect({0,0,W,68},PANEL);g.rect({0,67,W,1},BORDER);g.rect({24,22,5,24},ACC);g.text(40,17,"PROTON",3.1f,TEXT);g.text(40,46,"ENGINE / NATIVE",1.2f,MUTED);
  g.text(W-230,28,"C++ / OPENGL ES",1.6f,ACC);
  float margin=42;g.text(margin,110,"Projetos",3.3f,TEXT);
  g.button({W-225,100,183,48},"+ Novo projeto",true);g.text(margin,165,"Salvos neste dispositivo",1.65f,MUTED);
  float yy=204,card=(W-2*margin-28)/3;
  if(projects.empty()){g.rect({margin,yy,W-2*margin,220},PANEL);g.border({margin,yy,W-2*margin,220},BORDER);g.center({margin,yy+25,W-2*margin,75},"Nenhum projeto",2.7f,TEXT);g.center({margin,yy+105,W-2*margin,55},"Crie uma cena para comecar",1.7f,MUTED);}
  for(size_t i=0;i<projects.size();i++){float x=margin+(i%3)*(card+14),y=yy+(i/3)*112;R r{x,y,card,98};g.rect(r,PANEL);g.border(r,BORDER);g.rect({x+14,y+17,58,64},FIELD);g.border({x+25,y+32,35,35},ACC,2);g.text(x+86,y+22,projects[i].name,2,TEXT);g.text(x+86,y+52,std::to_string(projects[i].objects)+" objetos",1.4f,MUTED);}
  g.rect({0,H-51,W,51},PANEL);g.text(24,H-35,"Preview 01  |  NativeActivity",1.5f,MUTED);
 }
 void drawEditor(){
  g.rect({0,0,W,54},PANEL);g.rect({0,54,W,46},FIELD);g.rect({0,53,W,1},BORDER);
  g.button({10,9,86,36},"Projetos");g.text(112,16,projectName(project)+(dirty?" *":""),2,TEXT);
  g.button({W*.5f-92,8,86,38},playing?"Parar":"Play",playing);g.button({W*.5f+3,8,88,38},"Salvar");
  g.text(W-210,21,"NATIVE / GLES 2",1.5f,ACC);
  g.button({10,62,86,30},"Mover",mode==0);g.button({102,62,86,30},"Girar",mode==1);g.button({194,62,86,30},"Escala",mode==2);
  g.button({W-185,62,83,30},"Reset",false);g.button({W-96,62,86,30},"Focar");
  g.rect(left,PANEL);g.rect(right,PANEL);g.rect(bottom,PANEL);g.border(left,BORDER);g.border(right,BORDER);g.border(bottom,BORDER);
  g.text(14,117,"HIERARQUIA",1.6f,TEXT);g.text(left.w-38,117,std::to_string(objects.size()),1.6f,MUTED);g.rect({0,145,left.w,1},BORDER);
  int visibleRows=(int)((left.h-95)/35);for(int i=scroll;i<(int)objects.size()&&i<scroll+visibleRows;i++){float y=151+(i-scroll)*35;R r{5,y,left.w-10,32};g.rect(r,i==selected?rgb(0x20434c):FIELD);if(i==selected)g.rect({5,y,3,32},ACC);g.border({16,y+9,14,14},i==selected?ACC:MUTED,1);g.text(39,y+9,objectName(objects[i]),1.5f,i==selected?ACC:TEXT);}
  g.button({8,left.y+left.h-38,left.w/2-12,30},"Cima");g.button({left.w/2+4,left.y+left.h-38,left.w/2-12,30},"Baixo");
  g.text(right.x+14,117,"INSPECTOR",1.6f,TEXT);g.rect({right.x,145,right.w,1},BORDER);
  float x=right.x+12;Obj*o=sel();
  if(o){g.text(x,161,objectName(*o),2.1f,ACC);g.text(x,200,mode==0?"POSICAO":mode==1?"ROTACAO":"ESCALA",1.5f,MUTED);V3 v=mode==0?o->p:mode==1?o->rot:o->s;float vals[]={v.x,v.y,v.z};C ax[]={rgb(0xf37d7c),rgb(0x80dc92),rgb(0x78acfb)};
   for(int i=0;i<3;i++){float y=226+i*48;g.text(x+3,y+11,std::string(1,"XYZ"[i]),1.9f,ax[i]);g.button({x+29,y,37,35},"-");R val{x+72,y,right.w-153,35};g.rect(val,FIELD);g.border(val,BORDER);char s[32];snprintf(s,sizeof s,"%.2f",vals[i]);g.center(val,s,1.6f,TEXT);g.button({right.x+right.w-48,y,36,35},"+");}
   g.text(x,383,"MATERIAL",1.5f,MUTED);for(int i=0;i<6;i++){float cw=(right.w-35)/6;R r{x+i*cw,407,cw-5,31};g.rect(r,colors[i]);if(i==o->color)g.border(r,TEXT,3);}
   g.button({x,455,(right.w-32)/2,36},"Duplicar");g.button({right.x+right.w/2+2,455,(right.w-32)/2,36},"Remover");
  }else g.text(x,164,"Sem selecao",1.7f,MUTED);
  g.rect({view.x+10,view.y+9,94,26},rgb(0x20262d));g.text(view.x+20,view.y+16,playing?"PLAY":"PERSPECTIVA",1.25f,playing?ACC:MUTED);
  if(playing)g.center({view.x,view.y+view.h-42,view.w,35},"Simulacao | gravidade",1.5f,ACC);
  g.text(15,bottom.y+14,"OBJETOS",1.5f,TEXT);
  float bw=clamp((W-310)/4,96,145);
  for(int i=0;i<4;i++)g.button({15+i*(bw+9),bottom.y+40,bw,52},std::string("+ ")+kindNames[i]);
  g.text(W-250,bottom.y+20,"Arraste: orbitar",1.5f,MUTED);g.text(W-250,bottom.y+47,"Pinca: zoom",1.5f,MUTED);g.text(W-250,bottom.y+73,"Toque: selecionar",1.5f,MUTED);
 }
 void render(){if(!ready||!win)return;eglQuerySurface(display,surface,EGL_WIDTH,&px);eglQuerySurface(display,surface,EGL_HEIGHT,&py);if(px<1||py<1)return;ratio=py/H;W=px/ratio;layout();glViewport(0,0,px,py);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glClearColor(BG.r,BG.g,BG.b,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  if(home)drawHome();else{scene();drawEditor();}
  if(!notice.empty()&&now<noticeUntil){float ww=std::max(180.f,g.textWidth(notice,1.7f)+35);R n{(W-ww)/2,H-153,ww,38};g.rect(n,FIELD);g.border(n,ACC);g.center(n,notice,1.7f,TEXT);}
  g.flush(W,H);eglSwapBuffers(display,surface);
 }
 void play(){if(!playing){backup=objects;for(auto&o:objects)o.velocity=0;playing=true;lastFrame=0;}else{objects=backup;playing=false;backup.clear();}}
 void tick(float dt){if(!playing)return;for(auto&o:objects){if(o.kind==2)continue;float base=.5f*o.s.y;o.velocity-=9.8f*dt;o.p.y+=o.velocity*dt;if(o.p.y<base){o.p.y=base;o.velocity=0;}}}
 static void frame(long t,void*data){App*p=(App*)data;if(!p||p!=global)return;p->frameQueued=false;timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);p->now=ts.tv_sec+ts.tv_nsec*1e-9;float dt=p->lastFrame>0?clamp(float(p->now-p->lastFrame),0,.05f):0;p->lastFrame=p->now;if(!p->resumed||!p->ready)return;p->tick(dt);p->render();if(p->playing||p->now<p->noticeUntil)p->schedule();else p->lastFrame=0;}
 void schedule(){if(!frameQueued&&ready&&resumed){frameQueued=true;AChoreographer_postFrameCallback(AChoreographer_getInstance(),frame,this);}}
 void tap(float x,float y){
  if(home){if(R{W-225,100,183,48}.inside(x,y)){create();return;}float card=(W-84-28)/3;for(size_t i=0;i<projects.size();i++)if(R{42+(i%3)*(card+14),204.f+float(i/3)*112.f,card,98}.inside(x,y)){load(projects[i].number);return;}return;}
  if(R{10,9,86,36}.inside(x,y)){if(playing)play();if(dirty&&!save()){message("Erro ao salvar");return;}home=true;readProjects();return;}
  if(R{W*.5f-92,8,86,38}.inside(x,y)){play();return;}
  if(R{W*.5f+3,8,88,38}.inside(x,y)){if(playing)message("Pare o Play para salvar");else message(save()?"Cena salva":"Erro ao salvar");return;}
  if(R{W-185,62,83,30}.inside(x,y)){yaw=42;pitch=26;dist=9;return;}
  if(R{W-96,62,86,30}.inside(x,y)){dist=5.8f;return;}
  if(playing)return;
  for(int i=0;i<3;i++)if(R{10+i*92.f,62,86,30}.inside(x,y)){mode=i;return;}
  int vis=(int)((left.h-95)/35);if(R{8,left.y+left.h-38,left.w/2-12,30}.inside(x,y)){scroll=std::max(0,scroll-1);return;}
  if(R{left.w/2+4,left.y+left.h-38,left.w/2-12,30}.inside(x,y)){scroll=std::min(std::max(0,(int)objects.size()-vis),scroll+1);return;}
  if(x<left.w&&y>=151){int idx=scroll+(int)((y-151)/35);if(idx>=0&&idx<(int)objects.size()&&idx<scroll+vis){selected=idx;return;}}
  float bw=clamp((W-310)/4,96,145);for(int i=0;i<4;i++)if(R{15+i*(bw+9),bottom.y+40,bw,52}.inside(x,y)){add(i);return;}
  if(sel()){
   float a=right.x+12;Obj&o=*sel();V3&v=mode==0?o.p:mode==1?o.rot:o.s;float*values[]={&v.x,&v.y,&v.z};float step=mode==1?15.f:mode==0?.25f:.1f;
   for(int i=0;i<3;i++){float yy=226+i*48;int sign=R{a+29,yy,37,35}.inside(x,y)?-1:R{right.x+right.w-48,yy,36,35}.inside(x,y)?1:0;if(sign){*values[i]=clamp(*values[i]+sign*step,mode==2?.1f:-360,mode==2?20:360);dirty=true;return;}}
   for(int i=0;i<6;i++){float cw=(right.w-35)/6;if(R{a+i*cw,407,cw-5,31}.inside(x,y)){o.color=i;dirty=true;return;}}
   if(R{a,455,(right.w-32)/2,36}.inside(x,y)){if(objects.size()<maxObjs){Obj copy=o;copy.id=nextId++;copy.p.x+=.75f;objects.push_back(copy);selected=objects.size()-1;dirty=true;}return;}
   if(R{right.x+right.w/2+2,455,(right.w-32)/2,36}.inside(x,y)){objects.erase(objects.begin()+selected);selected=objects.empty()?-1:std::min(selected,(int)objects.size()-1);dirty=true;return;}
  }
  if(view.inside(x,y)){int best=-1;float score=42*42;for(int i=0;i<(int)objects.size();i++){if(objects[i].kind==2)continue;float xx,yy;if(screen(objects[i].p,xx,yy)){float d=(x-xx)*(x-xx)+(y-yy)*(y-yy);if(d<score){score=d;best=i;}}}if(best>=0){selected=best;scroll=std::max(0,best-vis+1);}}
 }
 bool inputEvent(AInputEvent*e){if(AInputEvent_getType(e)==AINPUT_EVENT_TYPE_KEY){if(AKeyEvent_getKeyCode(e)==AKEYCODE_BACK&&AKeyEvent_getAction(e)==AKEY_EVENT_ACTION_UP&&!home){if(playing)play();if(!dirty||save()){home=true;readProjects();}else message("Erro ao salvar");return true;}return false;}
  if(AInputEvent_getType(e)!=AINPUT_EVENT_TYPE_MOTION||ratio<=0)return false;
  int act=AMotionEvent_getAction(e)&AMOTION_EVENT_ACTION_MASK;size_t n=AMotionEvent_getPointerCount(e);if(n==0)return true;float x=AMotionEvent_getX(e,0)/ratio,y=AMotionEvent_getY(e,0)/ratio;
  if(act==AMOTION_EVENT_ACTION_DOWN){touchX=lastX=x;touchY=lastY=y;inViewport=!home&&view.inside(x,y);drag=false;pinch=0;}
  else if(act==AMOTION_EVENT_ACTION_POINTER_DOWN){drag=true;pinch=0;}
  else if(act==AMOTION_EVENT_ACTION_MOVE){if(n>=2&&inViewport){float dx=x-AMotionEvent_getX(e,1)/ratio,dy=y-AMotionEvent_getY(e,1)/ratio,d=sqrtf(dx*dx+dy*dy);if(pinch>1&&d>1)dist=clamp(dist*pinch/d,2.7f,35.f);pinch=d;drag=true;}else if(inViewport){if(fabsf(x-touchX)+fabsf(y-touchY)>8)drag=true;if(drag){yaw+=(x-lastX)*.34f;pitch=clamp(pitch+(y-lastY)*.27f,8,80);}}lastX=x;lastY=y;}
  else if(act==AMOTION_EVENT_ACTION_UP){if(!drag&&fabsf(x-touchX)+fabsf(y-touchY)<14)tap(x,y);pinch=0;drag=false;}
  else if(act==AMOTION_EVENT_ACTION_CANCEL){pinch=0;drag=false;}
  return true;
 }
 static App*global;
};
App*App::global=nullptr;
App* get(ANativeActivity*a){return static_cast<App*>(a->instance);}
int inputCallback(int,int,void*ptr){App*p=static_cast<App*>(ptr);if(!p||!p->queue)return 0;AInputEvent*e=nullptr;while(AInputQueue_getEvent(p->queue,&e)>=0){if(AInputQueue_preDispatchEvent(p->queue,e))continue;int handled=p->inputEvent(e)?1:0;AInputQueue_finishEvent(p->queue,e,handled);}p->schedule();return 1;}
void windowCreate(ANativeActivity*a,ANativeWindow*w){auto*p=get(a);if(!p)return;p->teardown();if(p->setup(w)){p->render();p->schedule();}else{__android_log_print(ANDROID_LOG_ERROR,"Proton","EGL initialization failed");p->teardown();}}
void windowDestroy(ANativeActivity*a,ANativeWindow*w){auto*p=get(a);if(p&&p->win==w)p->teardown();}
void windowResize(ANativeActivity*a,ANativeWindow*){if(auto*p=get(a))p->render();}
void inputCreate(ANativeActivity*a,AInputQueue*q){auto*p=get(a);if(!p)return;p->queue=q;ALooper*l=ALooper_forThread();if(l)AInputQueue_attachLooper(q,l,ALOOPER_POLL_CALLBACK,inputCallback,p);}
void inputDestroy(ANativeActivity*a,AInputQueue*q){AInputQueue_detachLooper(q);if(auto*p=get(a);p&&p->queue==q)p->queue=nullptr;}
void resume(ANativeActivity*a){if(auto*p=get(a)){p->resumed=true;p->lastFrame=0;p->schedule();}}
void pause(ANativeActivity*a){if(auto*p=get(a)){p->resumed=false;if(p->playing)p->play();if(p->dirty)p->save();}}
void destroy(ANativeActivity*a){if(auto*p=get(a)){if(p->queue){AInputQueue_detachLooper(p->queue);p->queue=nullptr;}if(p->playing)p->play();if(p->dirty)p->save();p->teardown();App::global=nullptr;a->instance=nullptr;delete p;}}
}
extern "C" __attribute__((visibility("default"))) void ANativeActivity_onCreate(ANativeActivity*a,void*,size_t){
 using namespace proton;auto*p=new App(a);App::global=p;a->instance=p;
 a->callbacks->onResume=resume;a->callbacks->onPause=pause;a->callbacks->onDestroy=destroy;
 a->callbacks->onNativeWindowCreated=windowCreate;a->callbacks->onNativeWindowDestroyed=windowDestroy;
 a->callbacks->onNativeWindowResized=windowResize;a->callbacks->onNativeWindowRedrawNeeded=windowResize;
 a->callbacks->onInputQueueCreated=inputCreate;a->callbacks->onInputQueueDestroyed=inputDestroy;
 ANativeActivity_setWindowFlags(a,AWINDOW_FLAG_FULLSCREEN|AWINDOW_FLAG_KEEP_SCREEN_ON,0);
}
