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
#include <zlib.h>
#include "font_atlas.h"
#include "ui_icon_names.h"
#include "proton_json.h"
#include "proton_io.h"
#include <memory>
#include <cerrno>
#include <set>
#include <sstream>
#ifdef __ANDROID__
#include <android/asset_manager.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <android/configuration.h>
#include <android/imagedecoder.h>
#include <android/bitmap.h>
#include <jni.h>
#endif

namespace proton {
#include "proton_immersive.h"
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
 c.m[0]=c.m[5]=cosf(z);c.m[1]=sinf(z);c.m[4]=-sinf(z);return a*b*c;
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
const C BG=rgb(0x282828),PANEL=rgb(0x383838),BORDER=rgb(0x232323),TEXT=rgb(0xd2d2d2),MUTED=rgb(0x8f8f8f),ACC=rgb(0x3a79bb),FIELD=rgb(0x2a2a2a),HEADER=rgb(0x282828),HOVER=rgb(0x4a4a4a),SEL=rgb(0x2c5d87),WHITE=rgb(0xffffff);
const C axisColor[]={rgb(0xef8585),rgb(0x87d29a),rgb(0x8fb6ee)};
struct Vertex{float x,y,z,r,g,b,a,u,v,tex;};
struct R{float x,y,w,h;bool inside(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}};
int nextCode(const std::string&s,size_t&i){unsigned char c=s[i++];if(c<128)return c;int n=(c&0xe0)==0xc0?1:(c&0xf0)==0xe0?2:(c&0xf8)==0xf0?3:0;int v=c&((1<<(6-n))-1);if(!n)return '?';while(n--&&i<s.size()){unsigned char z=s[i++];if((z&0xc0)!=0x80)return '?';v=(v<<6)|(z&63);}return v;}
int glyphIndex(int c){if(c>=32&&c<=126)return c-32;for(size_t i=95;i<sizeof(fontCodes)/sizeof(fontCodes[0]);i++)if(fontCodes[i]==c)return (int)i;return '?' - 32;}
struct Gfx{
 GLuint prog=0,vbo=0,atlas=0,icons=0;GLint pos=-1,col=-1,matrix=-1,uv=-1,tex=-1,sampler=-1,iconSampler=-1;std::vector<Vertex> ui;
 static GLuint shader(GLenum type,const char*s){
  GLuint sh=glCreateShader(type);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);
  GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char log[512];glGetShaderInfoLog(sh,sizeof log,nullptr,log);__android_log_print(ANDROID_LOG_ERROR,"Proton","shader: %s",log);glDeleteShader(sh);return 0;}return sh;
 }
 bool init(){
  const char*vs="attribute vec3 p;attribute vec4 color;attribute vec2 tcoord;attribute float useTex;uniform mat4 m;varying vec4 c;varying vec2 t;varying float use;void main(){gl_Position=m*vec4(p,1.);c=color;t=tcoord;use=useTex;}";
  const char*fs="precision mediump float;varying vec4 c;varying vec2 t;varying float use;uniform sampler2D font;uniform sampler2D iconAtlas;void main(){vec4 s=texture2D(font,t);gl_FragColor=use>2.5?vec4(c.rgb,c.a*texture2D(iconAtlas,t).a):use>1.5?c*s:vec4(c.rgb,c.a*mix(1.0,s.a,use));}";
  GLuint a=shader(GL_VERTEX_SHADER,vs),b=shader(GL_FRAGMENT_SHADER,fs);if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return false;}
  prog=glCreateProgram();glAttachShader(prog,a);glAttachShader(prog,b);glLinkProgram(prog);glDeleteShader(a);glDeleteShader(b);
  GLint ok=0;glGetProgramiv(prog,GL_LINK_STATUS,&ok);if(!ok)return false;
  pos=glGetAttribLocation(prog,"p");col=glGetAttribLocation(prog,"color");uv=glGetAttribLocation(prog,"tcoord");tex=glGetAttribLocation(prog,"useTex");matrix=glGetUniformLocation(prog,"m");sampler=glGetUniformLocation(prog,"font");iconSampler=glGetUniformLocation(prog,"iconAtlas");
  if(pos<0||col<0||uv<0||tex<0||matrix<0)return false;
  const char*map="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::vector<unsigned char> compressed;
  unsigned accum=0;int bits=0;for(const char*q=fontData;*q&&*q!='=';q++){const char*t=strchr(map,*q);if(!t)continue;accum=(accum<<6)|unsigned(t-map);bits+=6;if(bits>=8){bits-=8;compressed.push_back((accum>>bits)&255);}}
  std::vector<unsigned char> pixels(fontWidth*fontHeight);uLongf length=pixels.size();if(uncompress(pixels.data(),&length,compressed.data(),compressed.size())!=Z_OK||length!=pixels.size())return false;
  glGenTextures(1,&atlas);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,atlas);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
  glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA,fontWidth,fontHeight,0,GL_ALPHA,GL_UNSIGNED_BYTE,pixels.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenBuffers(1,&vbo);ui.reserve(18000);return vbo!=0&&atlas!=0;
 }
 void loadIcons(const std::vector<unsigned char>&b){if(b.size()!=iconWidth*iconHeight)return;if(icons)glDeleteTextures(1,&icons);glGenTextures(1,&icons);glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,icons);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA,iconWidth,iconHeight,0,GL_ALPHA,GL_UNSIGNED_BYTE,b.data());glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glActiveTexture(GL_TEXTURE0);}
 void reset(){if(icons)glDeleteTextures(1,&icons);icons=0;if(vbo)glDeleteBuffers(1,&vbo);if(atlas)glDeleteTextures(1,&atlas);if(prog)glDeleteProgram(prog);vbo=prog=atlas=0;ui.clear();}
 static void point(std::vector<Vertex>&v,V3 p,C c){v.push_back({p.x,p.y,p.z,c.r,c.g,c.b,c.a,0,0,0});}
 void draw(const std::vector<Vertex>&v,const M&m,GLenum mode=GL_TRIANGLES,GLuint texture=0){
  if(v.empty()||!prog)return;glUseProgram(prog);glUniformMatrix4fv(matrix,1,GL_FALSE,m.m);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture?texture:atlas);glUniform1i(sampler,0);glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,icons?icons:atlas);glUniform1i(iconSampler,1);glActiveTexture(GL_TEXTURE0);glBindBuffer(GL_ARRAY_BUFFER,vbo);
  glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(Vertex),v.data(),GL_STREAM_DRAW);
  glEnableVertexAttribArray(pos);glEnableVertexAttribArray(col);glEnableVertexAttribArray(uv);glEnableVertexAttribArray(tex);
  glVertexAttribPointer(pos,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glVertexAttribPointer(col,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)12);glVertexAttribPointer(uv,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)28);glVertexAttribPointer(tex,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)36);glDrawArrays(mode,0,(GLsizei)v.size());
 }
 void tri(float x,float y,float a,float b,float c,float d,C k){point(ui,{x,y,0},k);point(ui,{a,b,0},k);point(ui,{c,d,0},k);}
 void rect(R r,C c){if(r.w<=0||r.h<=0)return;tri(r.x,r.y,r.x+r.w,r.y,r.x+r.w,r.y+r.h,c);tri(r.x,r.y,r.x+r.w,r.y+r.h,r.x,r.y+r.h,c);}
 void border(R r,C c,float t=1){rect({r.x,r.y,r.w,t},c);rect({r.x,r.y+r.h-t,r.w,t},c);rect({r.x,r.y,t,r.h},c);rect({r.x+r.w-t,r.y,t,r.h},c);}
 void line(float x,float y,float x2,float y2,C c,float t=1.5f){
  float dx=x2-x,dy=y2-y,d=sqrtf(dx*dx+dy*dy);if(d<.01)return;float a=-dy/d*t/2,b=dx/d*t/2;tri(x+a,y+b,x-a,y-b,x2-a,y2-b,c);tri(x+a,y+b,x2-a,y2-b,x2+a,y2+b,c);
 }
 void round(R r,float radius,C c){
  float d=std::min(radius,std::min(r.w,r.h)/2);if(d<=.1f){rect(r,c);return;}rect({r.x+d,r.y,r.w-2*d,r.h},c);rect({r.x,r.y+d,d,r.h-2*d},c);rect({r.x+r.w-d,r.y+d,d,r.h-2*d},c);
  for(int i=0;i<4;i++){float x=(i==0||i==3)?r.x+d:r.x+r.w-d,y=i<2?r.y+d:r.y+r.h-d;float a=(-180+90*i)*PI/180;for(int j=0;j<6;j++){float b=a+j*PI/12,e=b+PI/12;tri(x,y,x+d*cosf(b),y+d*sinf(b),x+d*cosf(e),y+d*sinf(e),c);}}
 }
 void circle(float x,float y,float r,C c,bool fill=true){for(int i=0;i<24;i++){float a=i*PI/12,b=(i+1)*PI/12;float x1=x+r*cosf(a),y1=y+r*sinf(a),x2=x+r*cosf(b),y2=y+r*sinf(b);if(fill)tri(x,y,x1,y1,x2,y2,c);else line(x1,y1,x2,y2,c,1.6f);}}
 void sprite(R r,float u,float v,float du,float dv,C c,float use){auto add=[&](float x,float y,float a,float b){ui.push_back({x,y,0,c.r,c.g,c.b,c.a,a,b,use});};add(r.x,r.y,u,v);add(r.x+r.w,r.y,u+du,v);add(r.x+r.w,r.y+r.h,u+du,v+dv);add(r.x,r.y,u,v);add(r.x+r.w,r.y+r.h,u+du,v+dv);add(r.x,r.y+r.h,u,v+dv);}
 void originalIcon(float x,float y,int id,float size,C c){if(id<0)return;float u=id%16*iconCell/float(iconWidth),v=id/16*iconCell/float(iconHeight);sprite({x,y,size,size},u,v,iconCell/float(iconWidth),iconCell/float(iconHeight),c,3);}
 float textWidth(const std::string&s,float size,int font=0){float n=0;for(size_t i=0;i<s.size();)n+=fontAdv[glyphIndex(nextCode(s,i))+font*fontCount]/16.f;return n*size/fontPixels;}
 void text(float x,float y,const std::string&s,float size,C c,int font=0){float sc=size/fontPixels;for(size_t i=0;i<s.size();){int k=glyphIndex(nextCode(s,i));if(k!=0){float u=k%24*fontCell/float(fontWidth),v=(k/24+font*fontRows)*fontCell/float(fontHeight);sprite({x-3*sc,y-3*sc,fontCell*sc,fontCell*sc},u,v,fontCell/float(fontWidth),fontCell/float(fontHeight),c,1);}x+=fontAdv[k+font*fontCount]*sc/16.f;}}
 void center(R r,const std::string&s,float size,C c,int font=0){text(r.x+(r.w-textWidth(s,size,font))/2,r.y+(r.h-size)/2,s,size,c,font);}
 void icon(float x,float y,int k,C c,float s=1){
  auto l=[&](float a,float b,float e,float d){line(x+a*s,y+b*s,x+e*s,y+d*s,c,1.7f*s);};
  auto p=[&](float a,float b,float e,float d,float f,float h){tri(x+a*s,y+b*s,x+e*s,y+d*s,x+f*s,y+h*s,c);};
  if(k==0){l(2,7,10,3);l(10,3,18,7);l(18,7,10,11);l(10,11,2,7);l(2,7,2,15);l(2,15,10,19);l(10,19,18,15);l(18,15,18,7);l(10,11,10,19);} // cube
  else if(k==1){circle(x+10*s,y+11*s,8*s,c,false);l(2,11,18,11);l(10,3,10,19);l(5,5,4,10);l(4,10,5,16);l(15,5,16,10);l(16,10,15,16);} // sphere
  else if(k==2){l(2,12,10,6);l(10,6,18,12);l(18,12,10,18);l(10,18,2,12);} // plane
  else if(k==3){l(2,16,10,3);l(10,3,18,16);l(18,16,2,16);l(10,3,10,19);l(2,16,10,19);l(18,16,10,19);} // pyramid
  else if(k==4){p(5,3,5,19,18,11);} // play
  else if(k==5){rect({x+5*s,y+5*s,12*s,12*s},c);} // stop
  else if(k==6){l(2,6,8,6);l(8,6,10,9);l(10,9,19,9);l(19,9,18,18);l(18,18,2,18);l(2,18,2,6);} // folder
  else if(k==7){l(3,3,17,3);l(17,3,19,5);l(19,5,19,19);l(19,19,3,19);l(3,19,3,3);l(6,3,6,9);l(6,9,15,9);l(15,9,15,3);l(7,14,15,14);l(7,17,15,17);} // save
  else if(k==8){l(10,2,10,20);l(1,11,19,11);p(10,1,7,5,13,5);p(10,21,7,17,13,17);p(0,11,4,8,4,14);p(20,11,16,8,16,14);} // move
  else if(k==9){for(int i=0;i<17;i++){float a=(i*18+30)*PI/180,b=a+PI/10;l(10+8*cosf(a),11+8*sinf(a),10+8*cosf(b),11+8*sinf(b));}p(19,10,15,6,14,11);} // rotate
  else if(k==10){l(3,18,17,4);l(3,18,3,11);l(3,18,10,18);l(17,4,10,4);l(17,4,17,11); } // scale
  else if(k==11){l(3,4,8,4);l(3,4,3,9);l(17,4,12,4);l(17,4,17,9);l(3,18,8,18);l(3,18,3,13);l(17,18,12,18);l(17,18,17,13);circle(x+10*s,y+11*s,2*s,c);} // focus
  else if(k==12){l(10,5,3,11);l(3,11,10,17);l(3,11,14,11);l(14,11,19,7);} // back / undo
  else if(k==13){l(3,11,17,11);l(12,5,18,11);l(18,11,12,17);} // redo
  else if(k==14){l(3,6,17,6);l(6,6,7,19);l(7,19,13,19);l(13,19,14,6);l(7,3,13,3);l(9,9,9,16);l(11,9,11,16);} // trash
  else if(k==15){l(5,6,15,6);l(5,6,5,17);l(5,17,15,17);l(15,17,15,6);l(8,3,18,3);l(18,3,18,14);} // duplicate
  else if(k==16){l(4,11,16,11);l(10,5,10,17);} // plus
  else if(k==17){l(4,11,16,11);} // minus
  else if(k==18){l(5,8,10,13);l(10,13,15,8);} // down
  else if(k==19){l(5,13,10,8);l(10,8,15,13);} // up
  else if(k==20){l(3,4,17,4);l(17,4,17,18);l(17,18,3,18);l(3,18,3,4);l(6,8,9,11);l(9,11,6,14);l(11,14,15,14);} // console
  else if(k==21){l(2,11,7,6);l(7,6,13,6);l(13,6,18,11);l(18,11,13,16);l(13,16,7,16);l(7,16,2,11);circle(x+10*s,y+11*s,2.5*s,c);} // eye
  else if(k==22){l(4,4,16,18);l(2,11,7,6);l(7,6,13,6);l(13,6,18,11);l(18,11,13,16);l(13,16,7,16);l(7,16,2,11);} // eye hidden
 }
 void button(R r,const std::string&s,bool selected=false,int ic=-1){round(r,4,selected?SEL:HOVER);border(r,selected?rgb(0x7256ad):BORDER);if(ic>=0){float tw=textWidth(s,16);float x=r.x+(r.w-tw-27)/2;icon(x,r.y+(r.h-22)/2,ic,selected?ACC:TEXT,.95f);text(x+26,r.y+(r.h-16)/2,s,16,selected?WHITE:TEXT);}else center(r,s,16,selected?WHITE:TEXT);}
 void iconButton(R r,int ic,bool active=false,C c=TEXT){round(r,4,active?SEL:HOVER);border(r,active?ACC:BORDER);icon(r.x+(r.w-20)/2,r.y+(r.h-22)/2,ic,active?ACC:c);}
 void flush(float w,float h){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);draw(ui,ortho(w,h));glDisable(GL_BLEND);ui.clear();}
};
#include "proton_gltf.h"
#include "proton_scene.h"
#include "proton_render.h"
#include "proton_worldfx.h"
#include "proton_audio.h"
constexpr int maxObjs=1024,maxProjects=24;
struct Project{int number;std::string name;int objects;};
#include "proton_history.h"
struct App{
 ANativeActivity*a=nullptr;ANativeWindow*win=nullptr;AInputQueue*queue=nullptr;EGLDisplay display=EGL_NO_DISPLAY;EGLSurface surface=EGL_NO_SURFACE;EGLContext context=EGL_NO_CONTEXT;
 Gfx g;NativeAudio audio;SceneRender renderer;DiskMeshCache meshDisk;RenderConfig graphics;int adaptiveScale=100,adaptiveCount=0,slowWindows=0,fastWindows=0;float adaptiveSum=0;float measuredFPS=0;double lastDraw=0;int px=0,py=0;float W=1280,H=720,ratio=1;bool ready=false,resumed=false,frameQueued=false,home=true,playing=false,dirty=false;
 std::vector<Obj> objects,backup;std::vector<Project> projects;int selected=-1,nextId=1,project=0,mode=0,scroll=0,bottomTab=0,dragGroup=-1,dragAxis=-1,gizmoAxis=-1;bool showGizmo=true,editStarted=false;V3 focus{0,.55f,0};std::vector<Snapshot> undoStack,redoStack;std::vector<std::string> logs;
 float yaw=40,pitch=25,dist=9,touchX=0,touchY=0,lastX=0,lastY=0,pinch=0;bool drag=false,inViewport=false;
 double now=0,lastFrame=0;std::string notice;double noticeUntil=0;R view{},left{},right{},bottom{};
 std::string dir;J sceneRoot=J::object(),worldRoot=J::object();std::vector<std::string> catalog,imports;int assetPage=0,primPage=0,importPage=0,homePage=0,inspectorTab=0;bool importing=false,importModelMode=false,parentPicker=false;int parentPage=0;float physicsAccum=0,playTime=0;std::map<std::string,std::unique_ptr<GLModel>> models;std::map<std::string,GLuint> thumbs;std::vector<std::pair<R,GLuint>> uiImages;
 explicit App(ANativeActivity*act):a(act),dir(act->internalDataPath?act->internalDataPath:""){objects.reserve(maxObjs);std::error_code ec;std::filesystem::remove_all(historyDir(),ec);readProjects();readCatalog();readPanelPrefs();readGraphics();meshDisk.open(dir+"/.native-geometry-v11");syncDiskBudget();}
 std::string projectDir(int n){return dir+"/project-"+std::to_string(n);}
 std::string path(int n){return projectDir(n)+"/scene.json";}
 std::string worldPath(int n){return projectDir(n)+"/assets/world.json";}
 std::string projectName(int n){auto b=pio::read(projectDir(n)+"/.name",1024);return b.empty()?"Projeto "+std::to_string(n):pio::asString(b);}
 pio::Bytes asset(const std::string&name){
#ifdef __ANDROID__
  if(!pio::safePath(name))return {};AAsset*f=AAssetManager_open(a->assetManager,name.c_str(),AASSET_MODE_STREAMING);if(!f)return {};auto n=AAsset_getLength(f);if(n<=0||n>64*1024*1024){AAsset_close(f);return {};}pio::Bytes b(n);size_t pos=0;while(pos<b.size()){int k=AAsset_read(f,b.data()+pos,b.size()-pos);if(k<=0)break;pos+=k;}AAsset_close(f);if(pos!=b.size())return {};return b;
#else
  auto b=pio::read("faithful/ui-port/assets/"+name);return b.empty()?pio::read("faithful/original/prengine/assets/"+name):b;
#endif
 }
 void readCatalog(){auto b=asset("proton-model-catalog.txt");std::istringstream f(pio::asString(b));std::string s;while(std::getline(f,s))if(pio::safePath(s)&&s.size()>4&&s.substr(s.size()-4)==".glb")catalog.push_back(s);
#ifndef __ANDROID__
  if(catalog.empty()){std::error_code ec;for(auto&i:std::filesystem::recursive_directory_iterator("faithful/original/prengine/assets/proton-models",ec))if(i.path().extension()==".glb")catalog.push_back(i.path().lexically_relative("faithful/original/prengine/assets").generic_string());}
#endif
  std::sort(catalog.begin(),catalog.end());}
 std::string baseName(std::string p){return std::filesystem::path(p).stem().string();}
 std::string shortName(std::string s,size_t n){if(s.size()<=n)return s;size_t k=n;while(k>0&&(static_cast<unsigned char>(s[k])&0xc0)==0x80)k--;return s.substr(0,k)+"...";}
 GLModel* getModel(const std::string&p,bool needGeometry=true){if(p.empty()||!pio::safePath(p))return nullptr;frameModels.insert(p);auto it=models.find(p);GLModel*prior=it==models.end()?nullptr:it->second.get();if(it!=models.end()&&(!prior||!needGeometry||!prior->cpuEvicted))return prior;if(it==models.end()&&models.size()>=24){auto i=std::find_if(models.begin(),models.end(),[&](auto&v){return !frameModels.count(v.first);});if(i!=models.end()){if(i->second)i->second->release();models.erase(i);}}try{
 auto loadLocal=[&](const std::string&path)->std::unique_ptr<GLModel>{auto file=std::make_shared<pio::MappedFile>(path);if(!file->view.empty()){auto m=std::make_unique<GLModel>(GLModel::load(file->view,file));mappedLoads++;mappedBytes+=file->view.size();return m;}auto b=pio::read(path);if(b.empty())return {};return std::make_unique<GLModel>(GLModel::load(b));};
 auto m=loadLocal(projectDir(project)+"/assets/"+p);if(!m)m=loadLocal(projectDir(project)+"/"+p);if(!m){auto b=asset(p);if(b.empty())for(auto&x:catalog)if(baseName(x)==baseName(p)){b=asset(x);break;}if(b.empty())throw std::runtime_error("Modelo não encontrado");m=std::make_unique<GLModel>(GLModel::load(b));}if(!m->valid)throw std::runtime_error("Modelo vazio");if(prior){if(m->contentTag!=prior->contentTag||m->gpu.size()!=prior->gpu.size())throw std::runtime_error("Modelo alterado; reabra o projeto");m->gpu=std::move(prior->gpu);m->attempted=std::move(prior->attempted);modelRehydrates++;}auto*result=m.get();models[p]=std::move(m);return result;}catch(const std::exception&e){if(!prior)models[p]=nullptr;log(shortName(baseName(p),30)+": "+e.what());return nullptr;}}
 GLuint thumbnail(const std::string&name){auto it=thumbs.find(name);if(it!=thumbs.end())return it->second;GLuint t=0;
#ifdef __ANDROID__
  auto bytes=asset(name);AImageDecoder*d=nullptr;if(!bytes.empty()&&AImageDecoder_createFromBuffer(bytes.data(),bytes.size(),&d)==ANDROID_IMAGE_DECODER_SUCCESS){auto*info=AImageDecoder_getHeaderInfo(d);int w=AImageDecoderHeaderInfo_getWidth(info),h=AImageDecoderHeaderInfo_getHeight(info);if(w>0&&h>0&&w<=4096&&h<=4096){float f=std::min(1.f,192.f/std::max(w,h));w=std::max(1,int(w*f));h=std::max(1,int(h*f));if(AImageDecoder_setTargetSize(d,w,h)==ANDROID_IMAGE_DECODER_SUCCESS&&AImageDecoder_setAndroidBitmapFormat(d,ANDROID_BITMAP_FORMAT_RGBA_8888)==ANDROID_IMAGE_DECODER_SUCCESS){size_t stride=AImageDecoder_getMinimumStride(d);std::vector<unsigned char> pix(stride*h);if(stride==size_t(w)*4&&AImageDecoder_decodeImage(d,pix.data(),stride,pix.size())==ANDROID_IMAGE_DECODER_SUCCESS){glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}}}AImageDecoder_delete(d);}
#endif
  thumbs[name]=t;return t;}
 void image(R r,const std::string&name){GLuint t=thumbnail(name);if(t)uiImages.push_back({r,t});}
 void drawTextureRect(R r,GLuint tex){if(!tex)return;g.flush(W,H);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);std::vector<Vertex>b;auto add=[&](float x,float y,float u,float v){b.push_back({x,y,0,1,1,1,1,u,v,2});};add(r.x,r.y,0,0);add(r.x+r.w,r.y,1,0);add(r.x+r.w,r.y+r.h,1,1);add(r.x,r.y,0,0);add(r.x+r.w,r.y+r.h,1,1);add(r.x,r.y+r.h,0,1);g.draw(b,ortho(W,H),GL_TRIANGLES,tex);glDisable(GL_BLEND);}
 void drawImages(){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);for(auto&pair:uiImages){R r=pair.first;auto add=[&](float x,float y,float u,float v,std::vector<Vertex>&b){b.push_back({x,y,0,1,1,1,1,u,v,2});};std::vector<Vertex>b;add(r.x,r.y,0,0,b);add(r.x+r.w,r.y,1,0,b);add(r.x+r.w,r.y+r.h,1,1,b);add(r.x,r.y,0,0,b);add(r.x+r.w,r.y+r.h,1,1,b);add(r.x,r.y+r.h,0,1,b);g.draw(b,ortho(W,H),GL_TRIANGLES,pair.second);}glDisable(GL_BLEND);uiImages.clear();}
 std::map<std::string,GLuint> projectImages;std::set<std::string> frameImages,cachedFrameImages,frameModels,cachedFrameModels;
 bool meshCached=false;uint64_t cachedMeshKey=0,cachedShadowKey=0,mappedLoads=0,mappedBytes=0,modelRehydrates=0;
 struct MeshKey {
  uint64_t h=14695981039346656037ull;
  void bytes(const void*p,size_t n){const auto*q=static_cast<const unsigned char*>(p);for(size_t i=0;i<n;i++){h^=q[i];h*=1099511628211ull;}}
  template<class T> void add(const T&v){bytes(&v,sizeof(T));}
  void str(const std::string&v){add(v.size());bytes(v.data(),v.size());}
  void json(const J&j){add(j.t);switch(j.t){case J::Bool:add(j.b);break;case J::Num:add(j.n);break;case J::Str:str(j.s);break;case J::Arr:add(j.a.size());for(auto&x:j.a)json(x);break;case J::Obj:add(j.o.size());for(auto&x:j.o){str(x.first);json(x.second);}break;default:break;}}
 };
 bool meshObject(const Obj&o){return o.visible&&(o.kind<=5||o.kind==11||o.kind==14||o.kind==15||nativeTerrain(o));}
 uint64_t objectMeshKey(const Obj&o,V3 eye){
  MeshKey key;key.add(graphics.resolution<=75);
  const char* props[]={"doubleSided","surface","roughness","metallic","castShadow","receiveShadow","reflect","tileX","tileY","glassOpacity","waveHeight","waveSpeed","waveLength","waveDir","waveFoam","nativeGroundDetail","maps","nativeAlbedo","nativeTerrain","terrainStyle","terrainSeed","terrainAmplitude","particlePreset","effect","particleCount","particleSize","particleSpeed","particleLoop","particlePlay"};
  key.add(o.id);key.add(o.kind);key.add(o.p);key.add(o.rot);key.add(o.s);key.add(o.color);key.add(o.tintCustom);key.add(o.tint);key.str(o.material);key.str(o.modelPath);for(auto name:props)key.json(o.raw.get(name));
  if(o.kind==11){key.add(o.animPlay);key.add(o.animClip);key.add(o.animLoop);key.add(playing&&o.animPlay?o.animTime:0.f);}
  if(o.kind==14){key.add(eye);key.add(playing);key.add(playing?playTime:0.f);}
  return key.h;
 }
 uint64_t geometryKey(V3 eye){MeshKey key;key.add(graphics.fakeShadow);key.add(graphics.shadow>0);key.add(graphics.resolution<=75);for(auto&o:objects)if(meshObject(o))key.add(objectMeshKey(o,eye));return key.h;}
 uint64_t shadowGeometryKey(){MeshKey key;key.add(graphics.resolution<=75);
  for(auto&o:objects){if(!meshObject(o)||o.kind==14||!o.raw.get("castShadow").boolean(true))continue;
   bool terrain=nativeTerrain(o);std::string surf=o.raw.get("surface").str();if(!terrain&&(surf=="glass"||surf=="water"))continue;
   key.add(o.id);key.add(o.kind);key.add(o.p);key.add(o.rot);key.add(o.s);key.str(o.modelPath);key.add(terrain);
   if(o.kind==11){key.add(o.animPlay);key.add(o.animClip);key.add(o.animLoop);key.add(playing&&o.animPlay?o.animTime:0.f);}
   if(terrain){key.json(o.raw.get("terrainStyle"));key.json(o.raw.get("terrainSeed"));key.json(o.raw.get("terrainAmplitude"));}
  }return key.h;
 }
 std::string perfSummary(){long rss=pio::memoryKiB("/proc/self/status","VmRSS:"),avail=pio::memoryKiB("/proc/meminfo","MemAvailable:");return "RAM "+(rss<0?std::string("?"):std::to_string(rss/1024))+" MB · livre "+(avail<0?std::string("?"):std::to_string(avail/1024))+" MB · VBO "+std::to_string(renderer.gpuVertexCount*sizeof(LitVert)/1024)+" KB · escala "+std::to_string(effectiveResolution())+"%";}
 std::string cacheSummary(){return "Malha "+std::to_string(renderer.meshHits)+"/"+std::to_string(renderer.uploads)+" · sombra "+std::to_string(renderer.shadowHits)+"/"+std::to_string(renderer.shadowUpdates)+" · água "+std::to_string(renderer.planarSkipped)+"/"+std::to_string(renderer.planarUpdates);}

 GLuint projectImage(const std::string&name){if(name.empty()||!pio::safePath(name))return 0;auto found=projectImages.find(name);if(found!=projectImages.end()){frameImages.insert(name);return found->second;}if(projectImages.size()>=32){auto i=std::find_if(projectImages.begin(),projectImages.end(),[&](auto&x){return !frameImages.count(x.first);});if(i==projectImages.end())return 0;if(i->second)glDeleteTextures(1,&i->second);projectImages.erase(i);}frameImages.insert(name);auto b=pio::read(projectDir(project)+"/assets/"+name,24*1024*1024);if(b.empty())b=pio::read(projectDir(project)+"/"+name,24*1024*1024);if(b.empty())b=asset(name);GLuint tex=0;if(!b.empty()){GLModel temp;temp.images.push_back(std::move(b));temp.gpu.resize(1);temp.attempted.resize(1);tex=temp.texture(0);}projectImages[name]=tex;return tex;}
 void clearModels(){meshCached=false;cachedFrameImages.clear();cachedFrameModels.clear();frameModels.clear();renderer.releaseMeshes();renderer.clear();std::vector<LitVert>().swap(renderer.vertices);for(auto&i:projectImages)if(i.second)glDeleteTextures(1,&i.second);projectImages.clear();frameImages.clear();for(auto&v:models)if(v.second)v.second->release();models.clear();}
 bool readRoots(int n,J&sc,J&wo){try{auto a=pio::read(path(n),16*1024*1024),b=pio::read(worldPath(n),16*1024*1024);if(a.empty())a=pio::read(projectDir(n)+"/scene.backup.json",16*1024*1024);sc=J::object();wo=J::object();if(!a.empty())try{sc=pj::parse(pio::asString(a));}catch(...){auto q=pio::read(projectDir(n)+"/scene.backup.json",16*1024*1024);if(!q.empty())sc=pj::parse(pio::asString(q));}if(!b.empty())try{wo=pj::parse(pio::asString(b));}catch(...){}if(wo.get("objects").t!=J::Arr){wo=sc;wo["world"]=true;wo["name"]="World";if(wo.get("ui").t==J::Null)wo["ui"]=J::array();}if(sc.get("objects").t!=J::Arr)sc=wo;return wo.get("objects").t==J::Arr&&wo.get("objects").a.size()<=maxObjs;}catch(...){return false;}}
 void readProjects(){projects.clear();for(int n=1;n<=maxProjects;n++){J sc,wo;if(readRoots(n,sc,wo))projects.push_back({n,projectName(n),int(wo.get("objects").a.size())});}}
 bool save(){if(project==0||playing)return false;J arr=J::array();for(auto&o:objects)arr.a.push_back(objectJson(o));sceneRoot["version"]=1;sceneRoot["dimension"]=3;sceneRoot["objects"]=arr;worldRoot["version"]=1;worldRoot["dimension"]=3;worldRoot["objects"]=arr;worldRoot["world"]=true;if(worldRoot.get("name").t==J::Null)worldRoot["name"]="World";if(worldRoot.get("ui").t==J::Null)worldRoot["ui"]=J::array();for(auto&v:worldRoot.o)sceneRoot[v.first]=v.second;auto old=pio::read(path(project),16*1024*1024);if(!old.empty())pio::write(projectDir(project)+"/scene.backup.json",old);if(!pio::atomic(path(project),pj::dump(sceneRoot))||!pio::atomic(worldPath(project),pj::dump(worldRoot)))return false;dirty=false;return true;}
 void load(int n){audio.stopAll();J sc,wo;if(!readRoots(n,sc,wo)){message("Cena inválida");return;}clearModels();sceneRoot=std::move(sc);worldRoot=std::move(wo);objects.clear();nextId=1;std::set<std::string> ids;for(auto&v:worldRoot.get("objects").a){if(v.t!=J::Obj)continue;Obj o=readObject(v,nextId++);if(o.uid.empty()||ids.count(o.uid))o.uid="native-"+std::to_string(o.id)+"-"+std::to_string(n);ids.insert(o.uid);objects.push_back(std::move(o));}project=n;selected=-1;uiSelected=-1;hierarchyQuery.clear();hierarchyCategory=-1;lastHierarchySelection.clear();collapsedParents.clear();rootOpen=geoOpen=uiOpen=true;compactView=false;uiEditor=false;uiRuntime.clear();inspectorOffset=hierarchyOffset=0;envSelected=false;home=false;dirty=false;playing=false;scroll=0;inspectorTab=0;yaw=40;pitch=25;dist=9;focus=selected>=0?objects[selected].p:V3{0,.55f,0};undoStack.clear();redoStack.clear();}
 int freeSlot(){for(int n=1;n<=maxProjects;n++)if(!std::filesystem::exists(projectDir(n)))return n;return 0;}
 std::string makeUid(){std::string uid;do{timespec t{};clock_gettime(CLOCK_REALTIME,&t);uid="native-"+std::to_string(t.tv_sec)+"-"+std::to_string(t.tv_nsec)+"-"+std::to_string(nextId);}while(std::any_of(objects.begin(),objects.end(),[&](const Obj&o){return o.uid==uid;}));return uid;}
 void create(const std::string&name="Meu universo",bool fps=false){audio.stopAll();int n=freeSlot();if(!n){message("Limite de projetos");return;}clearModels();project=n;objects.clear();sceneRoot=J::object();worldRoot=J::object();uiSelected=-1;worldRoot["name"]="World";nextId=1;home=false;playing=false;paused=false;scroll=0;mode=0;inspectorTab=0;hierarchyOffset=inspectorOffset=0;hierarchyQuery.clear();hierarchyCategory=-1;lastHierarchySelection.clear();collapsedParents.clear();rootOpen=geoOpen=uiOpen=true;envSelected=false;yaw=40;pitch=25;dist=9;focus={0,0,0};undoStack.clear();redoStack.clear();add(8);objects.back().name="Sun Light";objects.back().p={0,6,0};objects.back().rot={-50,30,0};objects.back().tint=WHITE;objects.back().tintCustom=true;if(fps){add(2);objects.back().name="Ground";objects.back().s={20,1,20};objects.back().physics="static";objects.back().collision="auto";add(7);objects.back().name="Player Camera";objects.back().p={0,1.75f,4};worldRoot["nativeFPS"]=true;addUI(0);addUI(2);addUI(8);uiSelected=-1;}selected=-1;dirty=true;undoStack.clear();redoStack.clear();for(auto f:{"models","textures","scripts","sounds","roads","worlds"}){std::error_code ec;std::filesystem::create_directories(projectDir(n)+"/assets/"+f,ec);}pio::atomic(projectDir(n)+"/.name",name.empty()?"Meu universo":name);if(save()){unloadProject();readProjects();home=true;message("Projeto criado");}else message("Erro ao salvar");}
 void add(int k){if(uiEditor)setUiEditor(false);if(objects.size()>=maxObjs){message("Limite de objetos");return;}checkpoint();Obj o;o.id=nextId++;o.uid=makeUid();o.kind=k;o.type=kindTypes[k];o.name=std::string(kindNames[k])+" "+std::to_string(o.id);o.color=k==2?5:k%5;o.p={focus.x,focus.y,focus.z};if(k==2)o.p.y=-.5f;objects.push_back(std::move(o));selected=(int)objects.size()-1;uiSelected=-1;envSelected=false;inspectorTab=0;inspectorOffset=0;scroll=std::max(0,selected-visibleRows()+1);dirty=true;log(std::string(kindNames[k])+" adicionado");}
 void addModel(const std::string&assetPath){if(objects.size()>=maxObjs)return;auto data=asset(assetPath);if(data.empty()){message("Modelo indisponível");return;}std::string name=baseName(assetPath),rel="models/Loja/"+name+"/"+name+".glb";if(!pio::safePath(rel)||!pio::atomicBytes(projectDir(project)+"/assets/"+rel,data)){message("Falha ao copiar modelo");return;}if(models.count(rel))clearModels();auto*m=getModel(rel);if(!m){message("GLB não suportado");return;}add(11);auto&o=objects.back();o.name=name;o.modelPath=rel;o.color=4;o.tint=WHITE;o.tintCustom=true;o.half=(m->mx-m->mn)*.5f;o.center=(m->mx+m->mn)*.5f;o.p.y=-m->mn.y;o.raw["animationNames"]=J::array();for(auto&c:m->clips)o.raw["animationNames"].a.emplace_back(c.name);o.animPlay=!m->clips.empty();if(!m->clips.empty())o.animClip=0;message(name+" importado");}
 std::string downloadDir(){return "/sdcard/Download";}
 void importModelFile(const std::string&file){if(objects.size()>=maxObjs){message("Limite de objetos");return;}try{auto data=pio::read(file,64*1024*1024);if(data.empty())throw std::runtime_error("GLB vazio ou muito grande");auto m=std::make_unique<GLModel>(GLModel::load(data));if(!m->valid)throw std::runtime_error("GLB sem malha");std::string name=baseName(file);if(name.size()>80)name=shortName(name,70);std::string root="models/Importados/"+name,rel=root+".glb";for(int i=1;std::filesystem::exists(projectDir(project)+"/assets/"+rel);i++)rel=root+"-"+std::to_string(i)+".glb";if(!pio::safePath(rel)||!pio::write(projectDir(project)+"/assets/"+rel,data))throw std::runtime_error("Falha ao copiar GLB");add(11);auto&o=objects.back();o.name=name;o.modelPath=rel;o.tint=WHITE;o.tintCustom=true;o.half=(m->mx-m->mn)*.5f;o.center=(m->mx+m->mn)*.5f;o.p.y=-m->mn.y;o.raw["animationNames"]=J::array();for(auto&c:m->clips)o.raw["animationNames"].a.emplace_back(c.name);o.animPlay=!m->clips.empty();m.reset();std::vector<unsigned char>().swap(data);getModel(rel);importing=false;message(name+" importado");}catch(const std::exception&e){message(e.what());}}
 void storagePermission(){
#ifdef __ANDROID__
  JNIEnv*e=a->env;if(!e)return;jclass env=e->FindClass("android/os/Environment");jmethodID check=env?e->GetStaticMethodID(env,"isExternalStorageManager","()Z"):nullptr;if(check&&e->CallStaticBooleanMethod(env,check)){e->DeleteLocalRef(env);return;}if(env)e->DeleteLocalRef(env);
  jclass uri=e->FindClass("android/net/Uri"),it=e->FindClass("android/content/Intent"),act=e->GetObjectClass(a->clazz);if(!uri||!it||!act)return;jmethodID parse=e->GetStaticMethodID(uri,"parse","(Ljava/lang/String;)Landroid/net/Uri;"),ctor=e->GetMethodID(it,"<init>","(Ljava/lang/String;Landroid/net/Uri;)V"),start=e->GetMethodID(act,"startActivity","(Landroid/content/Intent;)V");if(parse&&ctor&&start){jstring pkg=e->NewStringUTF("package:com.protonengine.nativecpp.engine");jobject u=e->CallStaticObjectMethod(uri,parse,pkg);jstring action=e->NewStringUTF("android.settings.MANAGE_APP_ALL_FILES_ACCESS_PERMISSION");jobject intent=e->NewObject(it,ctor,action,u);if(intent)e->CallVoidMethod(a->clazz,start,intent);if(e->ExceptionCheck())e->ExceptionClear();if(intent)e->DeleteLocalRef(intent);if(u)e->DeleteLocalRef(u);e->DeleteLocalRef(action);e->DeleteLocalRef(pkg);}e->DeleteLocalRef(uri);e->DeleteLocalRef(it);e->DeleteLocalRef(act);
#endif
 }
 void scanImports(){imports.clear();std::error_code ec;auto scan=[&](const std::string&folder){for(auto i=std::filesystem::directory_iterator(folder,ec);!ec&&i!=std::filesystem::directory_iterator();i.increment(ec)){if(!i->is_regular_file()||i->is_symlink())continue;auto ext=i->path().extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});if(importModelMode?ext==".glb":(ext==".zip"||ext==".json"))imports.push_back(i->path().string());}ec.clear();};scan(downloadDir());
#ifdef __ANDROID__
  if(a->externalDataPath)scan(a->externalDataPath);
#endif
  std::sort(imports.begin(),imports.end());importPage=0;}
 void importProject(const std::string&file){int n=freeSlot();if(!n){message("Limite de projetos");return;}auto dst=projectDir(n);try{if(std::filesystem::path(file).extension()==".zip"||std::filesystem::path(file).extension()==".ZIP"){pio::MappedFile mapped(file,160*1024*1024);if(mapped.view.empty())throw std::runtime_error("ZIP vazio ou muito grande");pio::Zip zip(mapped.view);std::string prefix;bool found=false;size_t best=9999;for(auto&e:zip.entries){auto p=e.name;std::string suffix="scene.json";if(p.size()>=suffix.size()&&p.compare(p.size()-suffix.size(),suffix.size(),suffix)==0&&(p.size()==suffix.size()||p[p.size()-suffix.size()-1]=='/')){auto a=p.substr(0,p.size()-suffix.size());if(a.size()<best){prefix=a;best=a.size();found=true;}}}if(!found)for(auto&e:zip.entries){std::string suf="assets/world.json";if(e.name.size()>=suf.size()&&e.name.compare(e.name.size()-suf.size(),suf.size(),suf)==0){prefix=e.name.substr(0,e.name.size()-suf.size());found=true;break;}}if(!found)throw std::runtime_error("ZIP sem scene.json ou world.json");for(auto&e:zip.entries){if(e.name.compare(0,prefix.size(),prefix)!=0)continue;auto rel=e.name.substr(prefix.size());if(!pio::safePath(rel)||rel==".name")continue;if(!pio::write(dst+"/"+rel,zip.get(e)))throw std::runtime_error("Erro na extração");}}else{auto data=pio::read(file,16*1024*1024);if(data.empty())throw std::runtime_error("JSON vazio ou muito grande");auto j=pj::parse(pio::asString(data));if(j.get("objects").t!=J::Arr)throw std::runtime_error("JSON sem objetos");if(!pio::write(dst+"/scene.json",data))throw std::runtime_error("Falha ao importar");}J sc,wo;if(!readRoots(n,sc,wo))throw std::runtime_error("Cena inválida ou acima de 1024 objetos");pio::atomic(dst+"/.name",shortName(baseName(file),48));importing=false;load(n);dirty=true;if(save())message("Projeto importado");else message("Importado, falha ao salvar");}catch(const std::exception&e){std::error_code ec;std::filesystem::remove_all(dst,ec);message(e.what());}}
 void exportProject(){if(!save()){message("Salve a cena primeiro");return;}std::string dest=downloadDir()+"/Proton-Projeto-"+std::to_string(project)+"-"+std::to_string(time(nullptr))+".zip";if(pio::zipDirectory(projectDir(project),dest))message("ZIP salvo em Downloads");else{message("Permita acesso aos arquivos para exportar");storagePermission();}}
 Obj*sel(){return selected>=0&&selected<(int)objects.size()?&objects[selected]:nullptr;}
 void log(const std::string&s){if(logs.size()>=40)logs.erase(logs.begin());logs.push_back(s);}
 std::string historyDir()const{return dir+"/.native-history";}
 size_t historyBytes()const{size_t n=0;for(auto&v:undoStack)n+=v.bytes();for(auto&v:redoStack)n+=v.bytes();return n;}
 size_t historyDiskCount()const{size_t n=0;for(auto&v:undoStack)n+=bool(v.disk);for(auto&v:redoStack)n+=bool(v.disk);return n;}
 size_t cacheLimit()const{return size_t(graphics.historyMiB)*1024*1024;}
 void syncDiskBudget(){size_t used=historyBytes(),limit=cacheLimit();meshDisk.configure(graphics.diskGeometry,used<limit?limit-used:0);}
 bool diskCandidate(const Obj&o,const GLModel*model)const{return !o.dynamic&&o.physics!="dynamic"&&o.kind!=14&&(nativeTerrain(o)||o.kind<=5||o.kind==15||(o.kind==11&&model&&!o.animPlay))&&o.raw.get("keyAnimAuto").str().empty()&&o.raw.get("nativeBehavior").t!=J::Obj;}
 void warmGeometry(){if(home||playing){message("Abra uma cena e pare o Play");return;}graphics.diskGeometry=true;syncDiskBudget();renderer.releaseMeshes();meshCached=false;if(uiEditor)setUiEditor(false);message("Preparando cache de malhas estáticas");}
 size_t releasedModelBytes()const{size_t n=0;for(auto&v:models)if(v.second)n+=v.second->releasedGeometryBytes;return n;}
 size_t mappedImageBytes()const{size_t n=0;for(auto&v:models)if(v.second)n+=v.second->mappedImageBytes();return n;}
 void spillHistory(size_t keep=2){if(!graphics.diskHistory){syncDiskBudget();return;}size_t used=historyBytes(),cap=size_t(graphics.historyMiB)*1024*1024;
  std::error_code ec;auto space=std::filesystem::space(dir,ec);constexpr uint64_t reserve=128ull*1024*1024;uint64_t available=ec?0:space.available;uint64_t permissible=available+used>reserve?available+used-reserve:0;cap=std::min<uint64_t>(cap,permissible);
  // Limit storage AND resident snapshots. Drop an oldest contiguous prefix on
  // low storage or failed serialization, never a hole in the undo chain.
  bool dropped=false;
  while(used>cap){auto*stack=undoStack.size()>=redoStack.size()?&undoStack:&redoStack;if(stack->empty())stack=stack==&undoStack?&redoStack:&undoStack;if(stack->empty())break;used-=stack->front().bytes();stack->erase(stack->begin());dropped=true;}
  for(auto*stack:{&undoStack,&redoStack})for(size_t i=0;i+keep<stack->size();){auto&v=(*stack)[i];if(v.disk){i++;continue;}if(used<cap&&v.archive(historyDir(),cap-used)){used+=v.bytes();i++;continue;}for(size_t j=0;j<=i;j++)used-=(*stack)[j].bytes();stack->erase(stack->begin(),stack->begin()+i+1);i=0;dropped=true;}
  if(dropped)log("Histórico antigo reduzido: limite de disco ou armazenamento baixo");syncDiskBudget();
 }
 void checkpoint(){undoStack.push_back({objects,nextId,selected,worldRoot.get("ui"),worldRoot.get("environment"),uiSelected});size_t limit=graphics.diskHistory?48:24;while(undoStack.size()>limit)undoStack.erase(undoStack.begin());redoStack.clear();spillHistory();}
 void unloadProject(){clearModels();renderer.target.reset();renderer.shadow.reset();renderer.waterReflection.reset();renderer.hasShadow=renderer.hasPlanar=false;for(auto&v:thumbs)if(v.second)glDeleteTextures(1,&v.second);thumbs.clear();std::vector<Obj>().swap(objects);std::vector<Obj>().swap(backup);undoStack.clear();redoStack.clear();sceneRoot=J::object();worldRoot=J::object();uiSelected=selected=-1;uiEditor=false;project=0;dirty=false;}
 bool deleteProject(int n){if(!home||n<1||n>maxProjects||std::none_of(projects.begin(),projects.end(),[&](auto&p){return p.number==n;}))return false;std::error_code ec;auto root=projectDir(n);auto st=std::filesystem::symlink_status(root,ec);if(ec||!std::filesystem::is_directory(st)||std::filesystem::is_symlink(st))return false;if(project==n)unloadProject();std::filesystem::remove_all(root,ec);readProjects();homeOffset=0;return !ec;}
 void trimMemory(){if(!ready){spillHistory(0);return;}clearModels();renderer.target.reset();renderer.shadow.reset();renderer.waterReflection.reset();renderer.hasShadow=renderer.hasPlanar=false;for(auto&v:thumbs)if(v.second)glDeleteTextures(1,&v.second);thumbs.clear();spillHistory(0);}

 void restore(bool redo){if(playing)return;auto&from=redo?redoStack:undoStack;auto&to=redo?undoStack:redoStack;if(from.empty())return;if(!from.back().hydrate()){message("Histórico indisponível");return;}to.push_back({objects,nextId,selected,worldRoot.get("ui"),worldRoot.get("environment"),uiSelected});auto q=std::move(from.back());from.pop_back();objects=std::move(q.data);nextId=q.nextId;selected=q.selected;worldRoot["ui"]=q.ui;worldRoot["environment"]=q.environment;uiSelected=q.uiIndex;if(!uiEditor)uiSelected=-1;else if(selected>=0&&uiSelected<0)setUiEditor(false);envSelected=false;scroll=std::max(0,selected-visibleRows()+1);dirty=true;spillHistory();message(redo?"Ação refeita":"Ação desfeita");}
 void message(const std::string&s){log(s);timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);now=ts.tv_sec+ts.tv_nsec*1e-9;notice=s;noticeUntil=now+3.0;}
 bool setup(ANativeWindow*w){
  win=w;display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr))return false;
  EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
  EGLConfig cfg;EGLint n=0;if(!eglChooseConfig(display,attrs,&cfg,1,&n)||!n)return false;
  EGLint format;eglGetConfigAttrib(display,cfg,EGL_NATIVE_VISUAL_ID,&format);ANativeWindow_setBuffersGeometry(win,0,0,format);
  surface=eglCreateWindowSurface(display,cfg,win,nullptr);EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ctx);
  if(surface==EGL_NO_SURFACE||context==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,context))return false;
  eglSwapInterval(display,graphics.vsync?1:0);ready=g.init();if(ready)renderer.init();if(ready)g.loadIcons(asset("ui-icons-alpha.bin"));return ready;
 }
 void teardown(){if(display!=EGL_NO_DISPLAY){if(context!=EGL_NO_CONTEXT&&surface!=EGL_NO_SURFACE&&eglMakeCurrent(display,surface,surface,context)){clearModels();for(auto&x:thumbs)if(x.second)glDeleteTextures(1,&x.second);thumbs.clear();renderer.reset();g.reset();}eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);eglTerminate(display);}display=EGL_NO_DISPLAY;surface=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;ready=false;win=nullptr;g.prog=g.vbo=g.atlas=0;}
 M vp(){if(playing){for(auto&o:objects)if(o.visible&&o.kind==7){M r=typeRot(o.kind,o.rot);V3 forward=transform(r,{0,0,-1});float fov=clamp(float(o.raw.get("cameraFov").number(60)),20,140),clipNear=clamp(float(o.raw.get("cameraNear").number(.05)),.01f,20),clipFar=std::max(clipNear+1,clamp(float(o.raw.get("cameraFar").number(300)),10,5000));M p;float f=1/tanf(fov*PI/360);p.m[0]=f/(view.w/view.h);p.m[5]=f;p.m[10]=-(clipFar+clipNear)/(clipFar-clipNear);p.m[11]=-1;p.m[14]=-2*clipFar*clipNear/(clipFar-clipNear);return p*lookAt(o.p,o.p+forward);}}float ya=yaw*PI/180,pi=pitch*PI/180;V3 eye=focus+V3{dist*cosf(pi)*sinf(ya),dist*sinf(pi),dist*cosf(pi)*cosf(ya)};return perspective(view.w/view.h)*lookAt(eye,focus);}
 bool screen(V3 p,float&x,float&y){M m=vp();float w=m.m[3]*p.x+m.m[7]*p.y+m.m[11]*p.z+m.m[15];if(w<=.01f)return false;float xx=(m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12])/w,yy=(m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13])/w;x=view.x+(xx+1)*view.w*.5f;y=view.y+(1-yy)*view.h*.5f;return true;}
 static void line3(std::vector<Vertex>&v,V3 a,V3 b,C c){Gfx::point(v,a,c);Gfx::point(v,b,c);}
 static void tri3(std::vector<Vertex>&v,V3 a,V3 b,V3 c,C k){C h=k;Gfx::point(v,a,h);Gfx::point(v,b,h);Gfx::point(v,c,h);}
 static void quad(std::vector<Vertex>&v,V3 a,V3 b,V3 c,V3 d,C col){tri3(v,a,b,c,col);tri3(v,a,c,d,col);}
 static void mesh(std::vector<Vertex>&v,int k,C col){
  if(k==2){quad(v,{-.5f,0,-.5f},{-.5f,0,.5f},{.5f,0,.5f},{.5f,0,-.5f},col);return;}
  if(k==5){constexpr int N=24;for(int i=0;i<N;i++){float a=i*2*PI/N,b=(i+1)*2*PI/N;V3 x{.5f*cosf(a),-.5f,.5f*sinf(a)},y{.5f*cosf(b),-.5f,.5f*sinf(b)},t=x+V3{0,1,0},u=y+V3{0,1,0};quad(v,x,t,u,y,col);tri3(v,{0,.5f,0},u,t,col);tri3(v,{0,-.5f,0},x,y,col);}return;}
  if(k==3){constexpr int N=24;for(int i=0;i<N;i++){float a=i*2*PI/N,b=(i+1)*2*PI/N;V3 x{.5f*cosf(a),-.5f,.5f*sinf(a)},y{.5f*cosf(b),-.5f,.5f*sinf(b)};tri3(v,x,{0,.5f,0},y,col);tri3(v,{0,-.5f,0},x,y,col);}return;}
  if(k==1||k==4){constexpr int N=20,M=16;auto p=[k](int a,int b){float t=a*PI/M,ph=b*2*PI/N;return V3{.5f*sinf(t)*cosf(ph),.5f*cosf(t)+(k==4?(a<=M/2?.5f:-.5f):0),.5f*sinf(t)*sinf(ph)};};for(int i=0;i<M;i++)for(int j=0;j<N;j++)quad(v,p(i,j),p(i,j+1),p(i+1,j+1),p(i+1,j),col);return;}
  if(k==3){V3 t{0,.5f,0},a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f};tri3(v,a,b,t,col);tri3(v,b,c,t,col);tri3(v,c,d,t,col);tri3(v,d,a,t,col);quad(v,d,c,b,a,col);return;}
  V3 a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f},e{-.5f,.5f,-.5f},f{.5f,.5f,-.5f},h{.5f,.5f,.5f},i{-.5f,.5f,.5f};quad(v,a,e,f,b,col);quad(v,b,f,h,c,col);quad(v,c,h,i,d,col);quad(v,d,i,e,a,col);quad(v,e,i,h,f,col);quad(v,d,a,b,c,col);
 }
 void legacyScene(){
  int x=(int)(view.x*ratio),y=py-(int)((view.y+view.h)*ratio),w=(int)(view.w*ratio),h=(int)(view.h*ratio);
  if(w<1||h<1)return;glViewport(x,y,w,h);glScissor(x,y,w,h);glEnable(GL_SCISSOR_TEST);C sky=rgb(0xc2dbf5);{auto color=worldRoot.get("environment").get("horizon").str("#c2dbf5");if(color.size()==7&&color[0]=='#'&&color.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos)sky=rgb(std::strtoul(color.c_str()+1,nullptr,16));}glClearColor(sky.r,sky.g,sky.b,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);
  if(worldRoot.get("environment").get("skyEnabled").boolean(true)){auto envColor=[&](const char*k,unsigned d){auto t=worldRoot.get("environment").get(k).str();return t.size()==7&&t[0]=='#'&&t.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos?rgb(std::strtoul(t.c_str()+1,nullptr,16)):rgb(d);};C zen=envColor("zenith",0x296bc9),ground=envColor("ground",0x5d6670);float p=pitch*PI/180,f=tanf(48*PI/360);auto color=[&](float y){float q=1-2*y/view.h;float h=(q*f*cosf(p)-sinf(p))/sqrtf(1+q*q*f*f);C end=h>=0?zen:ground;float t=h>=0?powf(h,.55f):powf(clamp(-h*4,0,1),.6f);return C{sky.r+(end.r-sky.r)*t,sky.g+(end.g-sky.g)*t,sky.b+(end.b-sky.b)*t,1};};std::vector<Vertex> b;for(int i=0;i<24;i++){float y=view.h*i/24,yy=view.h*(i+1)/24;C a=color(y),c=color(yy);Gfx::point(b,{0,y,0},a);Gfx::point(b,{view.w,y,0},a);Gfx::point(b,{view.w,yy,0},c);Gfx::point(b,{0,y,0},a);Gfx::point(b,{view.w,yy,0},c);Gfx::point(b,{0,yy,0},c);}g.draw(b,ortho(view.w,view.h));}// Draw the editor grid as projected one-pixel segments before the meshes.
  // Explicit near and screen clipping avoids rasterizer artifacts on mobile GPUs.
  M m=vp();
  if(!playing){
   bool hasGround=false;for(auto&o:objects)if(o.visible&&(nativeTerrain(o)||((o.kind==2||o.kind==0)&&o.s.x>=4&&o.s.z>=4&&fabsf(o.p.y+(o.kind==0?o.s.y*.5f:0)+.5f)<.03f)))hasGround=true;
   if(!hasGround){std::vector<Vertex> grid;auto depth=[&](V3 q){return m.m[3]*q.x+m.m[7]*q.y+m.m[11]*q.z+m.m[15];};auto segment=[&](V3 a,V3 b){float za=depth(a),zb=depth(b);const float near=.25f;if(za<near&&zb<near)return;if(za<near)a=a+(b-a)*((near-za)/(zb-za));else if(zb<near)b=b+(a-b)*((near-zb)/(za-zb));float ax,ay,bx,by;if(!screen(a,ax,ay)||!screen(b,bx,by))return;ax-=view.x;bx-=view.x;ay-=view.y;by-=view.y;float dx=bx-ax,dy=by-ay,t0=0,t1=1;auto clip=[&](float p,float q){if(fabsf(p)<1e-6)return q>=0;float r=q/p;if(p<0)t0=std::max(t0,r);else t1=std::min(t1,r);return t0<=t1;};if(!clip(-dx,ax)||!clip(dx,view.w-ax)||!clip(-dy,ay)||!clip(dy,view.h-ay))return;float x0=ax+t0*dx,y0=ay+t0*dy,x1=ax+t1*dx,y1=ay+t1*dy;dx=x1-x0;dy=y1-y0;float len=sqrtf(dx*dx+dy*dy);if(len<.01f)return;float k=.5f/std::max(.01f,ratio)/len,ox=-dy*k,oy=dx*k;C c=rgb(0x2b3647);Gfx::point(grid,{x0+ox,y0+oy,0},c);Gfx::point(grid,{x0-ox,y0-oy,0},c);Gfx::point(grid,{x1-ox,y1-oy,0},c);Gfx::point(grid,{x0+ox,y0+oy,0},c);Gfx::point(grid,{x1-ox,y1-oy,0},c);Gfx::point(grid,{x1+ox,y1+oy,0},c);};for(int i=-10;i<=10;i++){segment({float(i),-.51f,-10},{float(i),-.51f,10});segment({-10,-.51f,float(i)},{10,-.51f,float(i)});}g.draw(grid,ortho(view.w,view.h));}
  }
  glEnable(GL_DEPTH_TEST);
  std::vector<Vertex> v;v.reserve(2048);
  for(auto&o:objects){if(!o.visible)continue;v.clear();M tr=m*translate(o.p)*typeRot(o.kind,o.rot)*scale(o.s);C c=o.tintCustom?o.tint:colors[o.color];if(o.kind==11){if(auto*model=getModel(o.modelPath)){try{model->draw(g,tr,o.animPlay?o.animClip:-1,playing?o.animTime:0,o.animLoop,WHITE);}catch(...){log("Falha de animação GLB");}continue;}c=rgb(0xd97d85);}if(o.kind<=5||o.kind==11||o.kind==15){mesh(v,o.kind==11||o.kind==15?0:o.kind,c);g.draw(v,tr);}else if(!playing&&o.raw.get("worldLabel").t!=J::Obj){float r=.28f;line3(v,{-r,0,0},{r,0,0},ACC);line3(v,{0,-r,0},{0,r,0},ACC);line3(v,{0,0,-r},{0,0,r},ACC);if(o.kind==7){for(int i=0;i<4;i++){V3 a{(i&1)?.5f:-.5f,(i&2)?.32f:-.32f,-.8f};line3(v,{0,0,0},a,ACC);line3(v,a,{-(a.x),a.y,a.z},ACC);line3(v,a,{a.x,-a.y,a.z},ACC);}}if(o.kind>=8&&o.kind<=10)for(int i=0;i<8;i++){float a=i*PI/4;line3(v,{cosf(a)*.32f,sinf(a)*.32f,0},{cosf(a)*.46f,sinf(a)*.46f,0},rgb(0xffd272));}g.draw(v,tr,GL_LINES);}}
    if(!playing&&sel()&&sel()->visible&&showGizmo){auto&o=*sel();v.clear();V3 b[8];V3 half=o.kind==11?o.half:V3{.505f,o.kind==4?1.005f:.505f,.505f};for(int i=0;i<8;i++)b[i]=o.center+V3{i&1?half.x:-half.x,i&2?half.y:-half.y,i&4?half.z:-half.z};for(int i=0;i<8;i++)for(int j=1;j<=4;j*=2)if(!(i&j))line3(v,b[i],b[i|j],ACC);glDisable(GL_DEPTH_TEST);g.draw(v,m*translate(o.p)*rotate(o.rot)*scale(o.s),GL_LINES);}
  glDisable(GL_DEPTH_TEST);glViewport(0,0,px,py);
 }
 static void primitiveUV(std::vector<Vertex>&v,int kind){for(size_t i=0;i+2<v.size();i+=3){auto a=v[i],b=v[i+1],c=v[i+2];V3 normal=unit(cross({b.x-a.x,b.y-a.y,b.z-a.z},{c.x-a.x,c.y-a.y,c.z-a.z}));for(int j=0;j<3;j++){auto&z=v[i+j];if(kind==1){z.u=atan2f(z.z,z.x)/(2*PI)+.5f;z.v=acosf(clamp(z.y*2,-1,1))/PI;}else if(fabsf(normal.y)>=fabsf(normal.x)&&fabsf(normal.y)>=fabsf(normal.z)){z.u=z.x+.5f;z.v=z.z+.5f;}else if(fabsf(normal.x)>fabsf(normal.z)){z.u=z.z+.5f;z.v=.5f-z.y;}else{z.u=z.x+.5f;z.v=.5f-z.y;}}if(kind==1){float low=std::min({v[i].u,v[i+1].u,v[i+2].u}),high=std::max({v[i].u,v[i+1].u,v[i+2].u});if(high-low>.5f)for(int j=0;j<3;j++)if(v[i+j].u<.5f)v[i+j].u+=1;}}}
 void measureAdaptive(float seconds){
  if(!graphics.adaptiveFPS||!playing||paused){adaptiveScale=100;adaptiveCount=slowWindows=fastWindows=0;adaptiveSum=0;return;}
  if(seconds<=0||seconds>.2f)return;adaptiveSum+=seconds;++adaptiveCount;if(adaptiveCount<30)return;
  float avg=adaptiveSum/adaptiveCount,target=1.f/std::max(30,std::min(60,graphics.fps?graphics.fps:60));adaptiveCount=0;adaptiveSum=0;
  if(avg>target*1.20f){slowWindows++;fastWindows=0;if(slowWindows>=2){adaptiveScale=std::max(50,adaptiveScale-10);slowWindows=0;}}
  else if(avg<target*1.06f){fastWindows++;slowWindows=0;if(fastWindows>=4){adaptiveScale=std::min(100,adaptiveScale+10);fastWindows=0;}}
  else slowWindows=fastWindows=0;
 }
 int effectiveResolution()const{return graphics.adaptiveFPS&&playing?std::min(graphics.resolution,std::max(25,graphics.resolution*adaptiveScale/100)):graphics.resolution;}
 void scene(){
 renderer.beginFrame();if(uiEditor&&!playing)return;renderer.noiseEnabled=graphics.turboCloudCache;
 if(!renderer.ok&&!renderer.init()){legacyScene();return;}
 if(renderer.noiseEnabled&&!renderer.noiseAttempted)renderer.prepareCloudCache();
 else if(!renderer.noiseEnabled&&renderer.noiseAttempted)renderer.disableCloudCache();
 int x=int(view.x*ratio),y=py-int((view.y+view.h)*ratio),w=int(view.w*ratio),h=int(view.h*ratio);if(w<1||h<1)return;
 M m=vp();float ya=yaw*PI/180,pi=pitch*PI/180;V3 eye=focus+V3{dist*cosf(pi)*sinf(ya),dist*sinf(pi),dist*cosf(pi)*cosf(ya)};
 if(playing)for(auto&o:objects)if(o.visible&&o.kind==7){eye=o.p;break;}
 uint64_t meshKey=geometryKey(eye);bool rebuild=!meshCached||meshKey!=cachedMeshKey;
 if(rebuild){frameImages.clear();frameModels.clear();renderer.clear();syncDiskBudget();meshDisk.beginFrame();
  // Pin every material/model referenced in the current viewport before any cache eviction.
  for(auto&o:objects)if(meshObject(o)){if(o.kind==11&&!o.modelPath.empty())frameModels.insert(o.modelPath);for(int i=0;i<5;i++){auto path=mapPath(o,i);if(!path.empty()&&(i==0||o.material!="basic"))frameImages.insert(path);}}
 }else{frameImages=cachedFrameImages;frameModels=cachedFrameModels;renderer.meshHits++;}
 float renderTime=playing?playTime:float(fmod(now,4096.0));EnvironmentRender env(worldRoot.get("environment"),graphics,playTime,eye);float sunPower=1;std::vector<SceneLight> lights;bool primary=false,anyLight=false;float waterY=NAN,waterDist=1e20f;GLuint skyTex=projectImage(worldRoot.get("environment").get("skyTexture").str());
 std::vector<Vertex> v;if(rebuild||!playing)v.reserve(2048);
 for(auto&o:objects){if(!o.visible)continue;v.clear();M tr=translate(o.p)*typeRot(o.kind,o.rot)*scale(o.s);C c=o.tintCustom?o.tint:colors[o.color];
 if(o.kind>=8&&o.kind<=10){anyLight=true;float power=envNum(o.raw,"intensity",1,0,8);if(o.kind!=9){V3 d=o.kind==8?env.sun:unit(transform(typeRot(o.kind,o.rot),{0,0,1}));if(d.y<.01f)d=d*-1.f;if(!primary){primary=true;env.sun=d;sunPower=power;env.sunColor={env.sunColor.r*c.r,env.sunColor.g*c.g,env.sunColor.b*c.b,1};}else if(lights.size()<7)lights.push_back({d,c,0,power});}else if(lights.size()<7)lights.push_back({o.p,c,envNum(o.raw,"range",10,.1,1000),power});continue;}
 if(o.kind==2&&o.raw.get("surface").str()=="water"&&fabsf(o.rot.x)<.05f&&fabsf(o.rot.z)<.05f){float d=dot(o.p-eye,o.p-eye);V3 lo{1e20f,1e20f,1e20f},hi{-1e20f,-1e20f,-1e20f};for(int i=0;i<4;i++){auto q=transform(tr,{i&1?.5f:-.5f,0,i&2?.5f:-.5f});lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}if(d<waterDist&&eye.y>o.p.y+.05&&clipVisible(m,lo,hi)){waterDist=d;waterY=o.p.y;}}
 if(!rebuild||!meshObject(o))continue;
 MaterialMaps maps;for(int i=0;i<5;i++){if(i>0&&o.material=="basic")continue;maps.id[i]=projectImage(mapPath(o,i));}
 uint64_t baseKey=objectMeshKey(o,eye);MeshKey objectKeyHash;objectKeyHash.add(baseKey);for(auto id:maps.id)objectKeyHash.add(id);uint64_t objectKey=objectKeyHash.h;
 if(renderer.reuseObject(o.id,objectKey))continue;
 GLModel*model=o.kind==11?getModel(o.modelPath,false):nullptr;bool eligible=meshDisk.enabled&&diskCandidate(o,model);MeshKey cacheKey;cacheKey.add(baseKey);if(model)cacheKey.add(model->contentTag);for(auto id:maps.id)cacheKey.add(bool(id));uint64_t diskKey=cacheKey.h;
 if(eligible&&renderer.restoreDiskObject(meshDisk,diskKey,o.id,objectKey,o,maps,model))continue;if(model&&model->cpuEvicted)model=getModel(o.modelPath,true);if(o.kind==11&&!model)eligible=false;
 // Persist only cold static slots in editor. Never write every transform or Play frame.
 DiskMeshCache*writeCache=eligible&&!playing&&renderer.slots.find(o.id)==renderer.slots.end()?&meshDisk:nullptr;
 SceneRender::ObjectScope build(renderer,o.id,objectKey,writeCache,diskKey);
 if(nativeTerrain(o)){terrainMesh(o,v,graphics.resolution<=75?32:56);renderer.append(v,tr,maps.id[0],0,true,.88f,0,false,&o,maps);continue;}
 if(o.kind==14){particleMesh(o,eye,playTime,playing,v);renderer.append(v,M::identity(),0,7,false);continue;}
 if(o.kind==11){if(model){try{renderer.model(*model,tr,o,playing?o.animTime:0,maps.id[0],maps);}catch(...){log("Falha de animação GLB");}continue;}c=rgb(0xd97d85);}
 if(o.kind<=5||o.kind==11||o.kind==15){mesh(v,o.kind==11||o.kind==15?0:o.kind,c);bool anyMap=std::any_of(maps.id.begin(),maps.id.end(),[](GLuint id){return id!=0;});if(anyMap)primitiveUV(v,o.kind);renderer.append(v,tr,maps.id[0],renderer.material(o),true,envNum(o.raw,"roughness",.62f,0,1),envNum(o.raw,"metallic",0,0,1),o.kind==1,&o,maps);}
 }
 if(anyLight&&!primary)sunPower=0;if(rebuild&&graphics.fakeShadow){for(auto&o:objects){if(!o.visible||o.kind==2||o.kind==14||nativeTerrain(o)||!physical(o))continue;float floor=-.5f;for(auto&q:objects)if(q.visible&&q.uid!=o.uid&&q.kind==2&&!nativeTerrain(q)&&fabsf(q.p.x-o.p.x)<fabsf(q.s.x)*.5f&&fabsf(q.p.z-o.p.z)<fabsf(q.s.z)*.5f&&q.p.y<o.p.y)floor=std::max(floor,q.p.y);for(auto&q:objects)if(nativeTerrain(q)){float t=nativeGround(q,o.p.x,o.p.z);if(std::isfinite(t)&&t<o.p.y)floor=std::max(floor,t);}float height=o.p.y-floor;if(height>(graphics.shadow>0?2.2f:6.f)||height<0||!o.raw.get("castShadow").boolean(true)||o.raw.get("surface").str()=="glass"||o.raw.get("surface").str()=="water")continue;float rx=std::max(.18f,fabsf(o.s.x)*.65f),rz=std::max(.18f,fabsf(o.s.z)*.65f);v.clear();C center{0,0,0,(graphics.shadow>0?.16f:.28f)*clamp(1-height/6,0,1)},edge{0,0,0,0};for(int j=0;j<24;j++){float a=j*2*PI/24,b=(j+1)*2*PI/24;Gfx::point(v,{o.p.x,floor+.019f,o.p.z},center);Gfx::point(v,{o.p.x+rx*cosf(a),floor+.019f,o.p.z+rz*sinf(a)},edge);Gfx::point(v,{o.p.x+rx*cosf(b),floor+.019f,o.p.z+rz*sinf(b)},edge);}renderer.append(v,M::identity(),0,7,false);}}
 if(rebuild){renderer.upload();if(graphics.compactModels&&!playing){std::set<std::string> moving;for(const auto&o:objects)if(o.visible&&o.kind==11&&(!o.parent.empty()||!diskCandidate(o,models.count(o.modelPath)?models.at(o.modelPath).get():nullptr)))moving.insert(o.modelPath);for(auto&kv:models)if(kv.second&&frameModels.count(kv.first)&&!moving.count(kv.first))kv.second->releaseCPU();}cachedMeshKey=meshKey;cachedShadowKey=shadowGeometryKey();meshCached=true;cachedFrameImages=frameImages;cachedFrameModels=frameModels;}renderer.shadowPass(env,graphics,focus,sunPower>0,cachedShadowKey);MeshKey reflectedState;if(std::isfinite(waterY)){reflectedState.json(worldRoot.get("environment"));reflectedState.add(env.sun);reflectedState.add(env.sunColor);reflectedState.add(env.daylight);reflectedState.add(sunPower);reflectedState.add(skyTex);reflectedState.add(graphics.reflect);reflectedState.add(graphics.backfaceCulling);reflectedState.add(graphics.advancedCulling);reflectedState.add(graphics.resolution);reflectedState.add(renderer.simpleEnabled);reflectedState.add(graphics.clouds);reflectedState.add(graphics.sky);reflectedState.add(renderer.noiseEnabled);reflectedState.add(renderer.hasShadow);for(auto&l:lights){reflectedState.add(l.p);reflectedState.add(l.color);reflectedState.add(l.range);reflectedState.add(l.power);}}renderer.renderPlanar(m,env,graphics,lights,sunPower,renderTime,skyTex,w,h,waterY,reflectedState.h);RenderConfig frameConfig=graphics;frameConfig.resolution=effectiveResolution();bool off=renderer.start(x,y,w,h,frameConfig,env);
  bool hasGround=false;if(!playing)for(auto&o:objects)if(o.visible&&(nativeTerrain(o)||((o.kind==2||o.kind==0)&&o.s.x>=4&&o.s.z>=4&&fabsf(o.p.y+(o.kind==0?o.s.y*.5f:0)+.5f)<.03f)))hasGround=true;
  bool lateSky=playing||hasGround;if(!lateSky)renderer.drawSky(m,env,renderTime,skyTex);
  if(!playing){
   if(!hasGround){std::vector<Vertex> grid;auto depth=[&](V3 q){return m.m[3]*q.x+m.m[7]*q.y+m.m[11]*q.z+m.m[15];};auto segment=[&](V3 a,V3 b){float za=depth(a),zb=depth(b);const float near=.25f;if(za<near&&zb<near)return;if(za<near)a=a+(b-a)*((near-za)/(zb-za));else if(zb<near)b=b+(a-b)*((near-zb)/(za-zb));float ax,ay,bx,by;if(!screen(a,ax,ay)||!screen(b,bx,by))return;ax-=view.x;bx-=view.x;ay-=view.y;by-=view.y;float dx=bx-ax,dy=by-ay,t0=0,t1=1;auto clip=[&](float p,float q){if(fabsf(p)<1e-6)return q>=0;float r=q/p;if(p<0)t0=std::max(t0,r);else t1=std::min(t1,r);return t0<=t1;};if(!clip(-dx,ax)||!clip(dx,view.w-ax)||!clip(-dy,ay)||!clip(dy,view.h-ay))return;float x0=ax+t0*dx,y0=ay+t0*dy,x1=ax+t1*dx,y1=ay+t1*dy;dx=x1-x0;dy=y1-y0;float len=sqrtf(dx*dx+dy*dy);if(len<.01f)return;float k=.5f/std::max(.01f,ratio)/len,ox=-dy*k,oy=dx*k;C c=rgb(0x2b3647);Gfx::point(grid,{x0+ox,y0+oy,0},c);Gfx::point(grid,{x0-ox,y0-oy,0},c);Gfx::point(grid,{x1-ox,y1-oy,0},c);Gfx::point(grid,{x0+ox,y0+oy,0},c);Gfx::point(grid,{x1-ox,y1-oy,0},c);Gfx::point(grid,{x1+ox,y1+oy,0},c);};for(int i=-10;i<=10;i++){segment({float(i),-.51f,-10},{float(i),-.51f,10});segment({-10,-.51f,float(i)},{10,-.51f,float(i)});}g.draw(grid,ortho(view.w,view.h));}
  }

 if(lateSky){renderer.draw(m,env,graphics,lights,sunPower,renderTime,skyTex,false,1);renderer.drawSky(m,env,renderTime,skyTex,true);renderer.draw(m,env,graphics,lights,sunPower,renderTime,skyTex,false,2);}else renderer.draw(m,env,graphics,lights,sunPower,renderTime,skyTex);
 // Helpers remain in the original viewport, never multiplied by shadow passes.
 if(!playing){glEnable(GL_DEPTH_TEST);for(auto&o:objects){if(!o.visible||o.kind<=5||o.kind==11||o.kind==15||o.kind==14||nativeTerrain(o)||o.raw.get("worldLabel").t==J::Obj)continue;v.clear();float r=.28f;C c=o.kind>=8&&o.kind<=10?rgb(0xffd272):ACC;line3(v,{-r,0,0},{r,0,0},c);line3(v,{0,-r,0},{0,r,0},c);line3(v,{0,0,-r},{0,0,r},c);if(o.kind==7){for(int i=0;i<4;i++){V3 a{(i&1)?.5f:-.5f,(i&2)?.32f:-.32f,-.8f};line3(v,{0,0,0},a,c);line3(v,a,{-a.x,a.y,a.z},c);line3(v,a,{a.x,-a.y,a.z},c);}}g.draw(v,m*translate(o.p)*typeRot(o.kind,o.rot)*scale(o.s),GL_LINES);}
 glDisable(GL_DEPTH_TEST);}
 renderer.finish(off,x,y,w,h,env,frameConfig,playing?playTime:0);glViewport(0,0,px,py);
 }
 std::string objectName(const Obj&o){return o.name.empty()?std::string(kindNames[o.kind]):o.name;}
 V3& values(Obj&o,int group){return group==0?o.p:group==1?o.rot:o.s;}
 float& component(V3&v,int axis){return axis==0?v.x:axis==1?v.y:v.z;}
 std::vector<int> parentOptions(){std::vector<int> r;if(!sel())return r;for(int i=0;i<int(objects.size());i++){if(i==selected)continue;std::string id=objects[i].parent;bool ok=true;std::set<std::string> visited;while(!id.empty()){if(id==sel()->uid||!visited.insert(id).second){ok=false;break;}std::string next;for(auto&v:objects)if(v.uid==id){next=v.parent;break;}id=next;}if(ok)r.push_back(i);}return r;}
 #include "proton_original_ui.h"
 void render(){if(!ready||!win)return;eglQuerySurface(display,surface,EGL_WIDTH,&px);eglQuerySurface(display,surface,EGL_HEIGHT,&py);if(px<1||py<1)return;ratio=py/H;W=px/ratio;
#ifdef __ANDROID__
 AConfiguration* cfg=AConfiguration_new();AConfiguration_fromAssetManager(cfg,a->assetManager);int density=AConfiguration_getDensity(cfg);AConfiguration_delete(cfg);U=clamp(density>0&&density<1000?(density/160.f)/ratio:2.f,1.f,4.f);
#endif
 layout();glViewport(0,0,px,py);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glClearColor(BG.r,BG.g,BG.b,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  if(home)drawHome();else{scene();drawEditor();}drawOverlays();
  if(!notice.empty()&&now<noticeUntil){float ww=std::max(180.f,g.textWidth(notice,18.f)+35);R n{(W-ww)/2,H-203,ww,38};g.rect(n,FIELD);g.border(n,ACC);g.center(n,notice,18.f,TEXT);}
  g.flush(W,H);drawImages();eglSwapBuffers(display,surface);
 }
 void play(){audio.stopAll();adaptiveScale=100;adaptiveCount=slowWindows=fastWindows=0;adaptiveSum=0;paused=false;uiRuntime.clear();joystickX=joystickY=0;uiPressed.clear();if(!playing){backup=objects;auto initial=states(objects);for(auto&o:objects){if(o.raw.get("keyAnimAuto").str()=="Poses"&&o.raw.get("nativeKeyBase").t==J::Obj){auto base=keyBase(o);o.p=base.p;o.rot=base.r;o.s=base.s;}o.vel={};o.animTime=0;auto name=o.raw.get("keyAnimAuto").str();auto&clip=o.raw.get("keyAnims").get(name);if(!name.empty()&&!clip.get("keys").a.empty()){auto v=keyPose(clip,0);o.p=o.p+v.p;o.rot=o.rot+v.r;o.s={o.s.x*v.s.x,o.s.y*v.s.y,o.s.z*v.s.z};}}parentSync(objects,initial);playing=true;lastFrame=0;physicsAccum=playTime=0;uiPlayBackup=worldRoot.get("ui");startSceneAudio();}else{objects=backup;playing=false;backup.clear();if(uiPlayBackup.t==J::Arr)worldRoot["ui"]=uiPlayBackup;}layout();}
 void tick(float dt){if(!playing||paused)return;fpsMove(dt);stepNativeBehavior(dt);updateSceneAudio();physicsAccum+=dt;float oldTime=playTime;playTime+=dt;stepKeyframes(objects,oldTime,playTime);for(auto&o:objects)if(o.animPlay)o.animTime+=dt*o.animSpeed;int steps=0;bool hasDynamics=std::any_of(objects.begin(),objects.end(),[](const Obj&o){return physical(o)&&o.physics=="dynamic";});while(physicsAccum>=1.f/120&&steps++<8){if(!hasDynamics){physicsAccum-=1.f/120;continue;}auto old=states(objects);stepPhysics(objects,1.f/120);for(auto&o:objects)if(physical(o)&&o.physics=="dynamic"&&o.collision!="none"){float ground=-1e9f;for(auto&q:objects)if(q.visible&&nativeTerrain(q)&&q.uid!=o.uid){float h=nativeGround(q,o.p.x,o.p.z);if(std::isfinite(h))ground=std::max(ground,h);}if(ground>-1e8f){auto b=bounds(o);float bottom=b.c.y-b.h.y;if(bottom<ground&&o.vel.y<=0){o.p.y+=ground-bottom;o.vel.y=0;}}}parentSync(objects,old);physicsAccum-=1.f/120;}}
 static void frame(int64_t t,void*data){App*p=(App*)data;if(!p||p!=global)return;p->frameQueued=false;timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);p->now=ts.tv_sec+ts.tv_nsec*1e-9;float dt=p->lastFrame>0?clamp(float(p->now-p->lastFrame),0,.05f):0;p->lastFrame=p->now;if(!p->resumed||!p->ready)return;p->tick(dt);if(!p->graphics.fps||!p->lastDraw||p->now-p->lastDraw>=1.0/p->graphics.fps-.0015){if(p->lastDraw&&dt>0){p->measureAdaptive(float(p->now-p->lastDraw));float f=float(1/std::max(.001,p->now-p->lastDraw));p->measuredFPS=p->measuredFPS>0?p->measuredFPS*.9f+f*.1f:f;}p->lastDraw=p->now;p->render();}else{p->schedule();return;}if((p->playing&&!p->paused)||(p->graphics.fpsDisplay&&!p->home&&!p->paused)||p->now<p->noticeUntil)p->schedule();else {p->lastFrame=0;p->lastDraw=0;}}
 void schedule(){if(!frameQueued&&ready&&resumed){frameQueued=true;
#ifdef __ANDROID__
 AChoreographer_postFrameCallback64(AChoreographer_getInstance(),frame,this);
#else
 AChoreographer_postFrameCallback(AChoreographer_getInstance(),frame,this);
#endif
}}
 void change(int group,int ax,float delta){if(!sel()||playing||isLocked(*sel()))return;auto before=states(objects);auto&v=component(values(*sel(),group),ax);v=clamp(v+delta,group==2?.001f:-10000.f,10000.f);parentSync(objects,before);dirty=true;}
 static App*global;
};
App*App::global=nullptr;
App* get(ANativeActivity*a){return static_cast<App*>(a->instance);}
int inputCallback(int,int,void*ptr){App*p=static_cast<App*>(ptr);if(!p||!p->queue)return 0;AInputEvent*e=nullptr;while(AInputQueue_getEvent(p->queue,&e)>=0){if(AInputQueue_preDispatchEvent(p->queue,e))continue;int handled=p->inputEvent(e)?1:0;AInputQueue_finishEvent(p->queue,e,handled);}p->schedule();return 1;}
void windowCreate(ANativeActivity*a,ANativeWindow*w){immersiveWindow(a);auto*p=get(a);if(!p)return;p->teardown();if(p->setup(w)){p->render();p->schedule();}else{__android_log_print(ANDROID_LOG_ERROR,"Proton","EGL initialization failed");p->teardown();}}
void windowDestroy(ANativeActivity*a,ANativeWindow*w){auto*p=get(a);if(p&&p->win==w)p->teardown();}
void windowResize(ANativeActivity*a,ANativeWindow*){if(auto*p=get(a))p->render();}
void inputCreate(ANativeActivity*a,AInputQueue*q){auto*p=get(a);if(!p)return;p->queue=q;ALooper*l=ALooper_forThread();if(l)AInputQueue_attachLooper(q,l,ALOOPER_POLL_CALLBACK,inputCallback,p);}
void inputDestroy(ANativeActivity*a,AInputQueue*q){AInputQueue_detachLooper(q);if(auto*p=get(a);p&&p->queue==q)p->queue=nullptr;}
void resume(ANativeActivity*a){immersiveWindow(a);if(auto*p=get(a)){p->resumed=true;p->lastFrame=0;if(p->importing)p->scanImports();p->schedule();}}
void windowFocus(ANativeActivity*a,int focused){if(focused){immersiveWindow(a);if(auto*p=get(a))p->schedule();}}
void configurationChanged(ANativeActivity*a){immersiveWindow(a);if(auto*p=get(a))p->schedule();}
void pause(ANativeActivity*a){if(auto*p=get(a)){p->resumed=false;p->audio.stopAll();if(p->playing)p->play();if(p->dirty)p->save();}}
void lowMemory(ANativeActivity*a){if(auto*p=get(a)){p->trimMemory();p->schedule();}}
void destroy(ANativeActivity*a){if(auto*p=get(a)){if(p->queue){AInputQueue_detachLooper(p->queue);p->queue=nullptr;}p->audio.stopAll();if(p->playing)p->play();if(p->dirty)p->save();p->teardown();App::global=nullptr;a->instance=nullptr;delete p;}}
}
extern "C" __attribute__((visibility("default"))) void ANativeActivity_onCreate(ANativeActivity*a,void*,size_t){
 using namespace proton;auto*p=new App(a);App::global=p;a->instance=p;
 a->callbacks->onResume=resume;a->callbacks->onPause=pause;a->callbacks->onDestroy=destroy;
 a->callbacks->onNativeWindowCreated=windowCreate;a->callbacks->onNativeWindowDestroyed=windowDestroy;
 a->callbacks->onNativeWindowResized=windowResize;a->callbacks->onNativeWindowRedrawNeeded=windowResize;
 a->callbacks->onInputQueueCreated=inputCreate;a->callbacks->onInputQueueDestroyed=inputDestroy;
#ifdef __ANDROID__
 a->callbacks->onLowMemory=lowMemory;a->callbacks->onWindowFocusChanged=windowFocus;a->callbacks->onConfigurationChanged=configurationChanged;
#endif
 ANativeActivity_setWindowFlags(a,AWINDOW_FLAG_FULLSCREEN|AWINDOW_FLAG_KEEP_SCREEN_ON,0);immersiveWindow(a);
}
