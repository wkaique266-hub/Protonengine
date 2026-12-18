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
#include "proton_json.h"
#include "proton_io.h"
#include <memory>
#include <set>
#include <sstream>
#ifdef __ANDROID__
#include <android/asset_manager.h>
#include <android/imagedecoder.h>
#include <android/bitmap.h>
#include <jni.h>
#endif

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
const C BG=rgb(0x141414),PANEL=rgb(0x1b1b1b),BORDER=rgb(0x303030),TEXT=rgb(0xebebeb),MUTED=rgb(0xa0a0a0),ACC=rgb(0xa68cff),FIELD=rgb(0x141414),HEADER=rgb(0x202020),HOVER=rgb(0x272727),SEL=rgb(0x3d3369),WHITE=rgb(0xffffff);
const C axisColor[]={rgb(0xef8585),rgb(0x87d29a),rgb(0x8fb6ee)};
struct Vertex{float x,y,z,r,g,b,a,u,v,tex;};
struct R{float x,y,w,h;bool inside(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}};
int nextCode(const std::string& s,size_t& i){unsigned char c=s[i++];if(c<128)return c;if((c&0xe0)==0xc0&&i<s.size()){unsigned char d=s[i++];return ((c&31)<<6)|(d&63);}while(i<s.size()&&((unsigned char)s[i]&0xc0)==0x80)i++;return '?';}
int glyphIndex(int c){if(c>=32&&c<=126)return c-32;for(size_t i=95;i<sizeof(fontCodes)/sizeof(fontCodes[0]);i++)if(fontCodes[i]==c)return (int)i;return '?' - 32;}
struct Gfx{
 GLuint prog=0,vbo=0,atlas=0;GLint pos=-1,col=-1,matrix=-1,uv=-1,tex=-1,sampler=-1;std::vector<Vertex> ui;
 static GLuint shader(GLenum type,const char*s){
  GLuint sh=glCreateShader(type);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);
  GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char log[512];glGetShaderInfoLog(sh,sizeof log,nullptr,log);__android_log_print(ANDROID_LOG_ERROR,"Proton","shader: %s",log);glDeleteShader(sh);return 0;}return sh;
 }
 bool init(){
  const char*vs="attribute vec3 p;attribute vec4 color;attribute vec2 tcoord;attribute float useTex;uniform mat4 m;varying vec4 c;varying vec2 t;varying float use;void main(){gl_Position=m*vec4(p,1.);c=color;t=tcoord;use=useTex;}";
  const char*fs="precision mediump float;varying vec4 c;varying vec2 t;varying float use;uniform sampler2D font;void main(){vec4 s=texture2D(font,t);gl_FragColor=use>1.5?c*s:vec4(c.rgb,c.a*mix(1.0,s.a,use));}";
  GLuint a=shader(GL_VERTEX_SHADER,vs),b=shader(GL_FRAGMENT_SHADER,fs);if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return false;}
  prog=glCreateProgram();glAttachShader(prog,a);glAttachShader(prog,b);glLinkProgram(prog);glDeleteShader(a);glDeleteShader(b);
  GLint ok=0;glGetProgramiv(prog,GL_LINK_STATUS,&ok);if(!ok)return false;
  pos=glGetAttribLocation(prog,"p");col=glGetAttribLocation(prog,"color");uv=glGetAttribLocation(prog,"tcoord");tex=glGetAttribLocation(prog,"useTex");matrix=glGetUniformLocation(prog,"m");sampler=glGetUniformLocation(prog,"font");
  if(pos<0||col<0||uv<0||tex<0||matrix<0)return false;
  const char*map="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::vector<unsigned char> compressed;
  unsigned accum=0;int bits=0;for(const char*q=fontData;*q&&*q!='=';q++){const char*t=strchr(map,*q);if(!t)continue;accum=(accum<<6)|unsigned(t-map);bits+=6;if(bits>=8){bits-=8;compressed.push_back((accum>>bits)&255);}}
  std::vector<unsigned char> pixels(fontWidth*fontHeight);uLongf length=pixels.size();if(uncompress(pixels.data(),&length,compressed.data(),compressed.size())!=Z_OK||length!=pixels.size())return false;
  glGenTextures(1,&atlas);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,atlas);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
  glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA,fontWidth,fontHeight,0,GL_ALPHA,GL_UNSIGNED_BYTE,pixels.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenBuffers(1,&vbo);ui.reserve(18000);return vbo!=0&&atlas!=0;
 }
 void reset(){if(vbo)glDeleteBuffers(1,&vbo);if(atlas)glDeleteTextures(1,&atlas);if(prog)glDeleteProgram(prog);vbo=prog=atlas=0;ui.clear();}
 static void point(std::vector<Vertex>&v,V3 p,C c){v.push_back({p.x,p.y,p.z,c.r,c.g,c.b,c.a,0,0,0});}
 void draw(const std::vector<Vertex>&v,const M&m,GLenum mode=GL_TRIANGLES,GLuint texture=0){
  if(v.empty()||!prog)return;glUseProgram(prog);glUniformMatrix4fv(matrix,1,GL_FALSE,m.m);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture?texture:atlas);glUniform1i(sampler,0);glBindBuffer(GL_ARRAY_BUFFER,vbo);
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
 float textWidth(const std::string&s,float size){float n=0;for(size_t i=0;i<s.size();)n+=fontAdv[glyphIndex(nextCode(s,i))];return n*size/fontPixels;}
 void text(float x,float y,const std::string&s,float size,C c){
  float scale=size/fontPixels;for(size_t i=0;i<s.size();){int idx=glyphIndex(nextCode(s,i));if(idx!=0){float px=x-3*scale,py=y-3*scale,w=fontCell*scale;float u=(idx%16)*fontCell/float(fontWidth),v=(idx/16)*fontCell/float(fontHeight),du=fontCell/float(fontWidth),dv=fontCell/float(fontHeight);
  auto add=[&](float a,float b,float t,float q){ui.push_back({a,b,0,c.r,c.g,c.b,c.a,t,q,1});};
  add(px,py,u,v);add(px+w,py,u+du,v);add(px+w,py+w,u+du,v+dv);add(px,py,u,v);add(px+w,py+w,u+du,v+dv);add(px,py+w,u,v+dv);}
  x+=fontAdv[idx]*scale;}
 }
 void center(R r,const std::string&s,float size,C c){text(r.x+(r.w-textWidth(s,size))/2,r.y+(r.h-size)/2,s,size,c);}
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
constexpr int maxObjs=1024,maxProjects=24;
struct Project{int number;std::string name;int objects;};
struct Snapshot{std::vector<Obj> data;int nextId,selected;};
struct App{
 ANativeActivity*a=nullptr;ANativeWindow*win=nullptr;AInputQueue*queue=nullptr;EGLDisplay display=EGL_NO_DISPLAY;EGLSurface surface=EGL_NO_SURFACE;EGLContext context=EGL_NO_CONTEXT;
 Gfx g;int px=0,py=0;float W=1280,H=720,ratio=1;bool ready=false,resumed=false,frameQueued=false,home=true,playing=false,dirty=false;
 std::vector<Obj> objects,backup;std::vector<Project> projects;int selected=-1,nextId=1,project=0,mode=0,scroll=0,bottomTab=0,dragGroup=-1,dragAxis=-1,gizmoAxis=-1;bool showGizmo=true,editStarted=false;V3 focus{0,.55f,0};std::vector<Snapshot> undoStack,redoStack;std::vector<std::string> logs;
 float yaw=42,pitch=26,dist=9,touchX=0,touchY=0,lastX=0,lastY=0,pinch=0;bool drag=false,inViewport=false;
 double now=0,lastFrame=0;std::string notice;double noticeUntil=0;R view{},left{},right{},bottom{};
 std::string dir;J sceneRoot=J::object(),worldRoot=J::object();std::vector<std::string> catalog,imports;int assetPage=0,primPage=0,importPage=0,homePage=0,inspectorTab=0;bool importing=false,importModelMode=false,parentPicker=false;int parentPage=0;float physicsAccum=0,playTime=0;std::map<std::string,std::unique_ptr<GLModel>> models;std::map<std::string,GLuint> thumbs;std::vector<std::pair<R,GLuint>> uiImages;
 explicit App(ANativeActivity*act):a(act),dir(act->internalDataPath?act->internalDataPath:""){objects.reserve(maxObjs);readProjects();readCatalog();}
 std::string projectDir(int n){return dir+"/project-"+std::to_string(n);}
 std::string path(int n){return projectDir(n)+"/scene.json";}
 std::string worldPath(int n){return projectDir(n)+"/assets/world.json";}
 std::string projectName(int n){auto b=pio::read(projectDir(n)+"/.name",1024);return b.empty()?"Projeto "+std::to_string(n):pio::asString(b);}
 pio::Bytes asset(const std::string&name){
#ifdef __ANDROID__
  if(!pio::safePath(name))return {};AAsset*f=AAssetManager_open(a->assetManager,name.c_str(),AASSET_MODE_STREAMING);if(!f)return {};auto n=AAsset_getLength(f);if(n<=0||n>64*1024*1024){AAsset_close(f);return {};}pio::Bytes b(n);size_t pos=0;while(pos<b.size()){int k=AAsset_read(f,b.data()+pos,b.size()-pos);if(k<=0)break;pos+=k;}AAsset_close(f);if(pos!=b.size())return {};return b;
#else
  return pio::read("faithful/original/prengine/assets/"+name);
#endif
 }
 void readCatalog(){auto b=asset("proton-model-catalog.txt");std::istringstream f(pio::asString(b));std::string s;while(std::getline(f,s))if(pio::safePath(s)&&s.size()>4&&s.substr(s.size()-4)==".glb")catalog.push_back(s);
#ifndef __ANDROID__
  if(catalog.empty()){std::error_code ec;for(auto&i:std::filesystem::recursive_directory_iterator("faithful/original/prengine/assets/proton-models",ec))if(i.path().extension()==".glb")catalog.push_back(i.path().lexically_relative("faithful/original/prengine/assets").generic_string());}
#endif
  std::sort(catalog.begin(),catalog.end());}
 std::string baseName(std::string p){return std::filesystem::path(p).stem().string();}
 std::string shortName(std::string s,size_t n){if(s.size()<=n)return s;size_t k=n;while(k>0&&(static_cast<unsigned char>(s[k])&0xc0)==0x80)k--;return s.substr(0,k)+"...";}
 GLModel* getModel(const std::string&p){if(p.empty()||!pio::safePath(p))return nullptr;auto it=models.find(p);if(it!=models.end())return it->second.get();if(models.size()>=24){auto i=models.begin();if(i->second)i->second->release();models.erase(i);}try{auto b=pio::read(projectDir(project)+"/assets/"+p);if(b.empty())b=pio::read(projectDir(project)+"/"+p);if(b.empty())b=asset(p);if(b.empty())for(auto&x:catalog)if(baseName(x)==baseName(p)){b=asset(x);break;}if(b.empty())throw std::runtime_error("Modelo não encontrado");auto m=std::make_unique<GLModel>(GLModel::load(b));if(!m->valid)throw std::runtime_error("Modelo vazio");auto*result=m.get();models[p]=std::move(m);return result;}catch(const std::exception&e){models[p]=nullptr;log(shortName(baseName(p),30)+": "+e.what());return nullptr;}}
 GLuint thumbnail(const std::string&name){auto it=thumbs.find(name);if(it!=thumbs.end())return it->second;GLuint t=0;
#ifdef __ANDROID__
  auto bytes=asset(name);AImageDecoder*d=nullptr;if(!bytes.empty()&&AImageDecoder_createFromBuffer(bytes.data(),bytes.size(),&d)==ANDROID_IMAGE_DECODER_SUCCESS){auto*info=AImageDecoder_getHeaderInfo(d);int w=AImageDecoderHeaderInfo_getWidth(info),h=AImageDecoderHeaderInfo_getHeight(info);if(w>0&&h>0&&w<=4096&&h<=4096){float f=std::min(1.f,192.f/std::max(w,h));w=std::max(1,int(w*f));h=std::max(1,int(h*f));if(AImageDecoder_setTargetSize(d,w,h)==ANDROID_IMAGE_DECODER_SUCCESS&&AImageDecoder_setAndroidBitmapFormat(d,ANDROID_BITMAP_FORMAT_RGBA_8888)==ANDROID_IMAGE_DECODER_SUCCESS){size_t stride=AImageDecoder_getMinimumStride(d);std::vector<unsigned char> pix(stride*h);if(stride==size_t(w)*4&&AImageDecoder_decodeImage(d,pix.data(),stride,pix.size())==ANDROID_IMAGE_DECODER_SUCCESS){glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}}}AImageDecoder_delete(d);}
#endif
  thumbs[name]=t;return t;}
 void image(R r,const std::string&name){GLuint t=thumbnail(name);if(t)uiImages.push_back({r,t});}
 void drawImages(){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);for(auto&pair:uiImages){R r=pair.first;auto add=[&](float x,float y,float u,float v,std::vector<Vertex>&b){b.push_back({x,y,0,1,1,1,1,u,v,2});};std::vector<Vertex>b;add(r.x,r.y,0,0,b);add(r.x+r.w,r.y,1,0,b);add(r.x+r.w,r.y+r.h,1,1,b);add(r.x,r.y,0,0,b);add(r.x+r.w,r.y+r.h,1,1,b);add(r.x,r.y+r.h,0,1,b);g.draw(b,ortho(W,H),GL_TRIANGLES,pair.second);}glDisable(GL_BLEND);uiImages.clear();}
 void clearModels(){for(auto&v:models)if(v.second)v.second->release();models.clear();}
 bool readRoots(int n,J&sc,J&wo){try{auto a=pio::read(path(n),16*1024*1024),b=pio::read(worldPath(n),16*1024*1024);if(a.empty())a=pio::read(projectDir(n)+"/scene.backup.json",16*1024*1024);sc=J::object();wo=J::object();if(!a.empty())try{sc=pj::parse(pio::asString(a));}catch(...){auto q=pio::read(projectDir(n)+"/scene.backup.json",16*1024*1024);if(!q.empty())sc=pj::parse(pio::asString(q));}if(!b.empty())try{wo=pj::parse(pio::asString(b));}catch(...){}if(wo.get("objects").t!=J::Arr){wo=sc;wo["world"]=true;wo["name"]="World";if(wo.get("ui").t==J::Null)wo["ui"]=J::array();}if(sc.get("objects").t!=J::Arr)sc=wo;return wo.get("objects").t==J::Arr&&wo.get("objects").a.size()<=maxObjs;}catch(...){return false;}}
 void readProjects(){projects.clear();for(int n=1;n<=maxProjects;n++){J sc,wo;if(readRoots(n,sc,wo))projects.push_back({n,projectName(n),int(wo.get("objects").a.size())});}}
 bool save(){if(project==0||playing)return false;J arr=J::array();for(auto&o:objects)arr.a.push_back(objectJson(o));sceneRoot["version"]=1;sceneRoot["dimension"]=3;sceneRoot["objects"]=arr;worldRoot["version"]=1;worldRoot["dimension"]=3;worldRoot["objects"]=arr;worldRoot["world"]=true;if(worldRoot.get("name").t==J::Null)worldRoot["name"]="World";if(worldRoot.get("ui").t==J::Null)worldRoot["ui"]=J::array();for(auto&v:worldRoot.o)sceneRoot[v.first]=v.second;auto old=pio::read(path(project),16*1024*1024);if(!old.empty())pio::write(projectDir(project)+"/scene.backup.json",old);if(!pio::atomic(path(project),pj::dump(sceneRoot))||!pio::atomic(worldPath(project),pj::dump(worldRoot)))return false;dirty=false;return true;}
 void load(int n){J sc,wo;if(!readRoots(n,sc,wo)){message("Cena inválida");return;}clearModels();sceneRoot=std::move(sc);worldRoot=std::move(wo);objects.clear();nextId=1;std::set<std::string> ids;for(auto&v:worldRoot.get("objects").a){if(v.t!=J::Obj)continue;Obj o=readObject(v,nextId++);if(o.uid.empty()||ids.count(o.uid))o.uid="native-"+std::to_string(o.id)+"-"+std::to_string(n);ids.insert(o.uid);objects.push_back(std::move(o));}project=n;selected=objects.empty()?-1:0;for(int j=0;j<(int)objects.size();j++)if(objects[j].kind!=2&&objects[j].kind!=8){selected=j;break;}home=false;dirty=false;playing=false;scroll=0;inspectorTab=0;yaw=42;pitch=26;dist=9;focus=selected>=0?objects[selected].p:V3{0,.55f,0};undoStack.clear();redoStack.clear();}
 int freeSlot(){for(int n=1;n<=maxProjects;n++)if(!std::filesystem::exists(projectDir(n)))return n;return 0;}
 std::string makeUid(){std::string uid;do{timespec t{};clock_gettime(CLOCK_REALTIME,&t);uid="native-"+std::to_string(t.tv_sec)+"-"+std::to_string(t.tv_nsec)+"-"+std::to_string(nextId);}while(std::any_of(objects.begin(),objects.end(),[&](const Obj&o){return o.uid==uid;}));return uid;}
 void create(){int n=freeSlot();if(!n){message("Limite de projetos");return;}clearModels();project=n;objects.clear();sceneRoot=J::object();worldRoot=J::object();nextId=1;home=false;playing=false;scroll=0;mode=0;inspectorTab=0;yaw=42;pitch=26;dist=9;focus={0,.55f,0};undoStack.clear();redoStack.clear();add(2);objects.back().s={10,1,10};objects.back().name="Floor";objects.back().physics="static";objects.back().collision="auto";objects.back().color=5;add(8);objects.back().name="Directional Light";objects.back().p={0,4,-2};objects.back().rot={45,-35,0};add(7);objects.back().name="Main Camera";objects.back().p={0,2.5f,5};objects.back().rot={-12,0,0};add(0);objects.back().name="Cubo";objects.back().p={0,.5,0};objects.back().physics="dynamic";objects.back().dynamic=true;objects.back().collision="auto";dirty=true;undoStack.clear();redoStack.clear();message(save()?"Projeto criado":"Erro ao salvar");}
 void add(int k){if(objects.size()>=maxObjs){message("Limite de objetos");return;}checkpoint();Obj o;o.id=nextId++;o.uid=makeUid();o.kind=k;o.type=kindTypes[k];o.name=std::string(kindNames[k])+" "+std::to_string(o.id);o.color=k==2?5:k%5;o.p={0,k==2?0.f:k==4?1.f:.5f,0};o.p.x=k==2?0.f:float(objects.size()%4)*.65f;objects.push_back(std::move(o));selected=(int)objects.size()-1;scroll=std::max(0,selected-visibleRows()+1);dirty=true;log(std::string(kindNames[k])+" adicionado");}
 void addModel(const std::string&assetPath){if(objects.size()>=maxObjs)return;auto data=asset(assetPath);if(data.empty()){message("Modelo indisponível");return;}std::string name=baseName(assetPath),rel="models/Loja/"+name+"/"+name+".glb";if(!pio::safePath(rel)||!pio::write(projectDir(project)+"/assets/"+rel,data)){message("Falha ao copiar modelo");return;}auto*m=getModel(rel);if(!m){message("GLB não suportado");return;}add(11);auto&o=objects.back();o.name=name;o.modelPath=rel;o.color=4;o.tint=WHITE;o.tintCustom=true;o.half=(m->mx-m->mn)*.5f;o.center=(m->mx+m->mn)*.5f;o.p.y=-m->mn.y;o.raw["animationNames"]=J::array();for(auto&c:m->clips)o.raw["animationNames"].a.emplace_back(c.name);o.animPlay=!m->clips.empty();if(!m->clips.empty())o.animClip=0;message(name+" importado");}
 std::string downloadDir(){return "/sdcard/Download";}
 void importModelFile(const std::string&file){if(objects.size()>=maxObjs){message("Limite de objetos");return;}try{auto data=pio::read(file,64*1024*1024);if(data.empty())throw std::runtime_error("GLB vazio ou muito grande");auto m=std::make_unique<GLModel>(GLModel::load(data));if(!m->valid)throw std::runtime_error("GLB sem malha");std::string name=baseName(file);if(name.size()>80)name=shortName(name,70);std::string root="models/Importados/"+name,rel=root+".glb";for(int i=1;std::filesystem::exists(projectDir(project)+"/assets/"+rel);i++)rel=root+"-"+std::to_string(i)+".glb";if(!pio::safePath(rel)||!pio::write(projectDir(project)+"/assets/"+rel,data))throw std::runtime_error("Falha ao copiar GLB");add(11);auto&o=objects.back();o.name=name;o.modelPath=rel;o.tint=WHITE;o.tintCustom=true;o.half=(m->mx-m->mn)*.5f;o.center=(m->mx+m->mn)*.5f;o.p.y=-m->mn.y;o.raw["animationNames"]=J::array();for(auto&c:m->clips)o.raw["animationNames"].a.emplace_back(c.name);o.animPlay=!m->clips.empty();models[rel]=std::move(m);importing=false;message(name+" importado");}catch(const std::exception&e){message(e.what());}}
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
 void importProject(const std::string&file){int n=freeSlot();if(!n){message("Limite de projetos");return;}auto dst=projectDir(n);try{auto data=pio::read(file,160*1024*1024);if(data.empty())throw std::runtime_error("Arquivo vazio ou muito grande");if(std::filesystem::path(file).extension()==".zip"||std::filesystem::path(file).extension()==".ZIP"){pio::Zip zip(std::move(data));std::string prefix;bool found=false;size_t best=9999;for(auto&e:zip.entries){auto p=e.name;std::string suffix="scene.json";if(p.size()>=suffix.size()&&p.compare(p.size()-suffix.size(),suffix.size(),suffix)==0&&(p.size()==suffix.size()||p[p.size()-suffix.size()-1]=='/')){auto a=p.substr(0,p.size()-suffix.size());if(a.size()<best){prefix=a;best=a.size();found=true;}}}if(!found)for(auto&e:zip.entries){std::string suf="assets/world.json";if(e.name.size()>=suf.size()&&e.name.compare(e.name.size()-suf.size(),suf.size(),suf)==0){prefix=e.name.substr(0,e.name.size()-suf.size());found=true;break;}}if(!found)throw std::runtime_error("ZIP sem scene.json ou world.json");for(auto&e:zip.entries){if(e.name.compare(0,prefix.size(),prefix)!=0)continue;auto rel=e.name.substr(prefix.size());if(!pio::safePath(rel)||rel==".name")continue;if(!pio::write(dst+"/"+rel,zip.get(e)))throw std::runtime_error("Erro na extração");}}else{auto j=pj::parse(pio::asString(data));if(j.get("objects").t!=J::Arr)throw std::runtime_error("JSON sem objetos");if(!pio::write(dst+"/scene.json",data))throw std::runtime_error("Falha ao importar");}J sc,wo;if(!readRoots(n,sc,wo))throw std::runtime_error("Cena inválida ou acima de 1024 objetos");pio::atomic(dst+"/.name",shortName(baseName(file),48));importing=false;load(n);dirty=true;if(save())message("Projeto importado");else message("Importado, falha ao salvar");}catch(const std::exception&e){std::error_code ec;std::filesystem::remove_all(dst,ec);message(e.what());}}
 void exportProject(){if(!save()){message("Salve a cena primeiro");return;}std::string dest=downloadDir()+"/Proton-Projeto-"+std::to_string(project)+"-"+std::to_string(time(nullptr))+".zip";if(pio::zipDirectory(projectDir(project),dest))message("ZIP salvo em Downloads");else{message("Permita acesso aos arquivos para exportar");storagePermission();}}
 Obj*sel(){return selected>=0&&selected<(int)objects.size()?&objects[selected]:nullptr;}
 void log(const std::string&s){if(logs.size()>=40)logs.erase(logs.begin());logs.push_back(s);}
 void checkpoint(){undoStack.push_back({objects,nextId,selected});if(undoStack.size()>24)undoStack.erase(undoStack.begin());redoStack.clear();}
 void restore(bool redo){if(playing)return;auto&from=redo?redoStack:undoStack;auto&to=redo?undoStack:redoStack;if(from.empty())return;to.push_back({objects,nextId,selected});auto q=std::move(from.back());from.pop_back();objects=std::move(q.data);nextId=q.nextId;selected=q.selected;scroll=std::max(0,selected-visibleRows()+1);dirty=true;message(redo?"Ação refeita":"Ação desfeita");}
 void message(const std::string&s){log(s);timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);now=ts.tv_sec+ts.tv_nsec*1e-9;notice=s;noticeUntil=now+3.0;}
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
 void teardown(){if(display!=EGL_NO_DISPLAY){if(context!=EGL_NO_CONTEXT&&surface!=EGL_NO_SURFACE&&eglMakeCurrent(display,surface,surface,context)){clearModels();for(auto&x:thumbs)if(x.second)glDeleteTextures(1,&x.second);thumbs.clear();g.reset();}eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);eglTerminate(display);}display=EGL_NO_DISPLAY;surface=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;ready=false;win=nullptr;g.prog=g.vbo=g.atlas=0;}
 int visibleRows(){return std::max(1,int((left.h-112)/34));}
 void layout(){float lw=clamp(W*.185f,205,248),rw=clamp(W*.255f,286,336);if(W-lw-rw<310){lw=W*.20f;rw=W*.28f;}left={0,90,lw,H-250};right={W-rw,90,rw,H-116};view={lw+1,122,W-lw-rw-2,H-282};bottom={0,H-160,W-rw,134};}
 M vp(){if(playing){for(auto&o:objects)if(o.visible&&o.kind==7){M r=typeRot(o.kind,o.rot);V3 forward=transform(r,{0,0,-1});float fov=clamp(float(o.raw.get("cameraFov").number(60)),20,140),clipNear=clamp(float(o.raw.get("cameraNear").number(.05)),.01f,20),clipFar=std::max(clipNear+1,clamp(float(o.raw.get("cameraFar").number(300)),10,5000));M p;float f=1/tanf(fov*PI/360);p.m[0]=f/(view.w/view.h);p.m[5]=f;p.m[10]=-(clipFar+clipNear)/(clipFar-clipNear);p.m[11]=-1;p.m[14]=-2*clipFar*clipNear/(clipFar-clipNear);return p*lookAt(o.p,o.p+forward);}}float ya=yaw*PI/180,pi=pitch*PI/180;V3 eye=focus+V3{dist*cosf(pi)*sinf(ya),dist*sinf(pi),dist*cosf(pi)*cosf(ya)};return perspective(view.w/view.h)*lookAt(eye,focus);}
 bool screen(V3 p,float&x,float&y){M m=vp();float w=m.m[3]*p.x+m.m[7]*p.y+m.m[11]*p.z+m.m[15];if(w<=.01f)return false;float xx=(m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12])/w,yy=(m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13])/w;x=view.x+(xx+1)*view.w*.5f;y=view.y+(1-yy)*view.h*.5f;return true;}
 static void line3(std::vector<Vertex>&v,V3 a,V3 b,C c){Gfx::point(v,a,c);Gfx::point(v,b,c);}
 static void tri3(std::vector<Vertex>&v,V3 a,V3 b,V3 c,C k){V3 normal=unit(cross(b-a,c-a));V3 light=unit({.5f,1.f,.7f});float l=.58f+.42f*std::max(0.f,dot(normal,light));C h=k.shade(l);Gfx::point(v,a,h);Gfx::point(v,b,h);Gfx::point(v,c,h);}
 static void quad(std::vector<Vertex>&v,V3 a,V3 b,V3 c,V3 d,C col){tri3(v,a,b,c,col);tri3(v,a,c,d,col);}
 static void mesh(std::vector<Vertex>&v,int k,C col){
  if(k==2){quad(v,{-.5f,0,-.5f},{-.5f,0,.5f},{.5f,0,.5f},{.5f,0,-.5f},col);return;}
  if(k==5){constexpr int N=24;for(int i=0;i<N;i++){float a=i*2*PI/N,b=(i+1)*2*PI/N;V3 x{.5f*cosf(a),-.5f,.5f*sinf(a)},y{.5f*cosf(b),-.5f,.5f*sinf(b)},t=x+V3{0,1,0},u=y+V3{0,1,0};quad(v,x,t,u,y,col);tri3(v,{0,.5f,0},u,t,col);tri3(v,{0,-.5f,0},x,y,col);}return;}
  if(k==3){constexpr int N=24;for(int i=0;i<N;i++){float a=i*2*PI/N,b=(i+1)*2*PI/N;V3 x{.5f*cosf(a),-.5f,.5f*sinf(a)},y{.5f*cosf(b),-.5f,.5f*sinf(b)};tri3(v,x,{0,.5f,0},y,col);tri3(v,{0,-.5f,0},x,y,col);}return;}
  if(k==1||k==4){constexpr int N=20,M=16;auto p=[k](int a,int b){float t=a*PI/M,ph=b*2*PI/N;return V3{.5f*sinf(t)*cosf(ph),.5f*cosf(t)+(k==4?(a<=M/2?.5f:-.5f):0),.5f*sinf(t)*sinf(ph)};};for(int i=0;i<M;i++)for(int j=0;j<N;j++)quad(v,p(i,j),p(i+1,j),p(i+1,j+1),p(i,j+1),col);return;}
  if(k==3){V3 t{0,.5f,0},a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f};tri3(v,a,b,t,col);tri3(v,b,c,t,col);tri3(v,c,d,t,col);tri3(v,d,a,t,col);quad(v,d,c,b,a,col);return;}
  V3 a{-.5f,-.5f,-.5f},b{.5f,-.5f,-.5f},c{.5f,-.5f,.5f},d{-.5f,-.5f,.5f},e{-.5f,.5f,-.5f},f{.5f,.5f,-.5f},h{.5f,.5f,.5f},i{-.5f,.5f,.5f};quad(v,a,e,f,b,col);quad(v,b,f,h,c,col);quad(v,c,h,i,d,col);quad(v,d,i,e,a,col);quad(v,e,i,h,f,col);quad(v,d,a,b,c,col);
 }
 void scene(){
  int x=(int)(view.x*ratio),y=py-(int)((view.y+view.h)*ratio),w=(int)(view.w*ratio),h=(int)(view.h*ratio);
  if(w<1||h<1)return;glViewport(x,y,w,h);glScissor(x,y,w,h);glEnable(GL_SCISSOR_TEST);C sky=rgb(0x1b1e22);if(playing){auto color=worldRoot.get("environment").get("horizon").str("#c2dbf5");if(color.size()==7&&color[0]=='#'&&color.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos)sky=rgb(std::strtoul(color.c_str()+1,nullptr,16));}glClearColor(sky.r,sky.g,sky.b,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);
  M m=vp();std::vector<Vertex> v;v.reserve(2048);
  for(auto&o:objects){if(!o.visible)continue;v.clear();M tr=m*translate(o.p)*typeRot(o.kind,o.rot)*scale(o.s);C c=o.tintCustom?o.tint:colors[o.color];if(o.kind==11){if(auto*model=getModel(o.modelPath)){try{model->draw(g,tr,o.animPlay?o.animClip:-1,playing?o.animTime:0,o.animLoop,WHITE);}catch(...){log("Falha de animação GLB");}continue;}c=rgb(0xd97d85);}if(o.kind<=5||o.kind==11||o.kind==15){mesh(v,o.kind==11||o.kind==15?0:o.kind,c);g.draw(v,tr);}else if(!playing){float r=.28f;line3(v,{-r,0,0},{r,0,0},ACC);line3(v,{0,-r,0},{0,r,0},ACC);line3(v,{0,0,-r},{0,0,r},ACC);if(o.kind==7){for(int i=0;i<4;i++){V3 a{(i&1)?.5f:-.5f,(i&2)?.32f:-.32f,-.8f};line3(v,{0,0,0},a,ACC);line3(v,a,{-(a.x),a.y,a.z},ACC);line3(v,a,{a.x,-a.y,a.z},ACC);}}if(o.kind>=8&&o.kind<=10)for(int i=0;i<8;i++){float a=i*PI/4;line3(v,{cosf(a)*.32f,sinf(a)*.32f,0},{cosf(a)*.46f,sinf(a)*.46f,0},rgb(0xffd272));}g.draw(v,tr,GL_LINES);}}
  v.clear();if(!playing)for(int i=-12;i<=12;i++){C c=i==0?rgb(0x5a616b):rgb(0x3c424a);line3(v,{float(i),.004f,-12},{float(i),.004f,12},c);line3(v,{-12,.004f,float(i)},{12,.004f,float(i)},c);}if(!playing){line3(v,{-12,.008f,0},{12,.008f,0},rgb(0xbf5759));line3(v,{0,.008f,-12},{0,.008f,12},rgb(0x528cd3));g.draw(v,m,GL_LINES);}
  if(!playing&&sel()&&sel()->visible&&showGizmo){auto&o=*sel();v.clear();V3 b[8];V3 half=o.kind==11?o.half:V3{.505f,o.kind==4?1.005f:.505f,.505f};for(int i=0;i<8;i++)b[i]=o.center+V3{i&1?half.x:-half.x,i&2?half.y:-half.y,i&4?half.z:-half.z};for(int i=0;i<8;i++)for(int j=1;j<=4;j*=2)if(!(i&j))line3(v,b[i],b[i|j],ACC);glDisable(GL_DEPTH_TEST);g.draw(v,m*translate(o.p)*rotate(o.rot)*scale(o.s),GL_LINES);v.clear();line3(v,o.p,o.p+V3{1.25f,0,0},rgb(0xff6262));line3(v,o.p,o.p+V3{0,1.25f,0},rgb(0x6add87));line3(v,o.p,o.p+V3{0,0,1.25f},rgb(0x629bff));g.draw(v,m,GL_LINES);}
  glDisable(GL_DEPTH_TEST);glViewport(0,0,px,py);
 }
 std::string objectName(const Obj&o){return o.name.empty()?std::string(kindNames[o.kind]):o.name;}
 void panelHeader(R r,const std::string&s,int ic=-1){g.rect({r.x,r.y,r.w,34},HEADER);g.rect({r.x,r.y+33,r.w,1},BORDER);if(ic>=0)g.icon(r.x+11,r.y+6,ic,MUTED,.91f);g.text(r.x+(ic>=0?39:14),r.y+8,s,17,TEXT);}
 void toggle(R r,bool enabled){g.round(r,r.h/2,enabled?rgb(0x7054b8):FIELD);g.circle(r.x+(enabled?r.w-r.h/2:r.h/2),r.y+r.h/2,r.h/2-3,enabled?WHITE:MUTED);}
 R fieldRect(int group,int axis){float gap=5,x=right.x+12,w=(right.w-24-2*gap)/3;return{x+axis*(w+gap),239+group*64.f,w,34};}
 int cards(){return std::max(3,std::min(7,int((bottom.w-104)/116)));}
 R assetCard(int i){float w=(bottom.w-104-(cards()-1)*7)/cards();return{bottom.x+10+i*(w+7),bottom.y+42,w,80};}
 R homeCard(int i){float margin=42,w=(W-2*margin-28)/3;return{margin+(i%3)*(w+14),180+(i/3)*112.f,w,100};}
 V3& values(Obj&o,int group){return group==0?o.p:group==1?o.rot:o.s;}
 float& component(V3&v,int axis){return axis==0?v.x:axis==1?v.y:v.z;}
 void drawHome(){
  g.rect({0,0,W,68},HEADER);g.rect({0,67,W,1},BORDER);
  g.round({26,16,38,38},8,SEL);g.icon(34,23,0,ACC,1.1f);image({26,16,38,38},"proton-brand.png");g.text(77,15,"Proton Engine",27,TEXT);g.text(79,44,"Studio Mobile",14,MUTED);
  g.text(W-260,24,"Proton Preview 28  |  Native C++",15,MUTED);
  float x=42;g.text(x,105,"Seus projetos",34,TEXT);g.text(x,154,"Projetos locais",18,MUTED);
  g.button({W-236,112,194,43},"Novo projeto",true,16);g.button({W-440,112,190,43},"Importar ZIP",false,6);
  if(projects.empty()){R r{x,195,W-84,288};g.round(r,8,PANEL);g.border(r,BORDER);g.round({W/2-34,235,68,68},10,SEL);g.icon(W/2-20,248,6,ACC,2);g.center({x,321,W-84,44},"Nenhum projeto criado",25,TEXT);g.center({x,365,W-84,34},"Crie sua primeira cena 3D",18,MUTED);g.button({W/2-95,417,190,42},"Criar projeto",true,16);}
  for(size_t i=homePage*12;i<projects.size()&&i<size_t(homePage*12+12);i++){
   R r=homeCard((int)i-homePage*12);g.round(r,8,PANEL);g.border(r,BORDER);
   R thumb{r.x+9,r.y+9,100,82};g.round(thumb,5,FIELD);
   for(int j=0;j<6;j++){g.line(thumb.x+5+j*15,thumb.y+75,thumb.x+50+(j-2.5f)*7,thumb.y+27,rgb(0x343941),1);g.line(thumb.x+4,thumb.y+44+j*6,thumb.x+96,thumb.y+44+j*6,rgb(0x343941),1);}
   float a=thumb.x+30,b=thumb.y+18;g.tri(a,b+12,a+20,b,a+40,b+12,rgb(0x8eaaCA));g.tri(a,b+12,a+40,b+12,a+20,b+24,rgb(0x8eaaca));g.tri(a,b+12,a+20,b+24,a+20,b+52,rgb(0x567b9d));g.tri(a,b+12,a+20,b+52,a,b+39,rgb(0x567b9d));g.tri(a+20,b+24,a+40,b+12,a+40,b+39,rgb(0x3d536b));g.tri(a+20,b+24,a+40,b+39,a+20,b+52,rgb(0x3d536b));
   g.text(r.x+122,r.y+21,shortName(projects[i].name,24),21,TEXT);g.text(r.x+122,r.y+54,std::to_string(projects[i].objects)+" objetos",17,MUTED);
   if(r.w>290)g.icon(r.x+r.w-33,r.y+39,13,MUTED,.9f);
  }
  if(projects.size()>12){g.iconButton({W-95,H-70,36,30},12);g.iconButton({W-52,H-70,36,30},13);}
  g.rect({0,H-33,W,33},HEADER);g.rect({0,H-33,W,1},BORDER);g.text(26,H-25,"Proton Studio  |  Projetos armazenados no dispositivo",16,MUTED);g.text(W-204,H-25,"OpenGL ES nativo",16,MUTED);

 }
 std::vector<int> parentOptions(){std::vector<int> r;if(!sel())return r;for(int i=0;i<int(objects.size());i++){if(i==selected)continue;std::string id=objects[i].parent;bool ok=true;std::set<std::string> visited;while(!id.empty()){if(id==sel()->uid||!visited.insert(id).second){ok=false;break;}std::string next;for(auto&v:objects)if(v.uid==id){next=v.parent;break;}id=next;}if(ok)r.push_back(i);}return r;}
 void drawParentPicker(){if(!parentPicker)return;uiImages.clear();g.rect({0,0,W,H},C{0,0,0,.7f});R d{W*.25f,88,W*.5f,H-176};g.round(d,7,PANEL);g.border(d,BORDER);g.text(d.x+20,d.y+16,"Definir objeto pai",24,TEXT);g.button({d.x+d.w-100,d.y+10,80,35},"Fechar");g.button({d.x+20,d.y+59,d.w-40,36},"Sem pai (raiz)",false,6);auto list=parentOptions();for(int i=0;i<7&&parentPage*7+i<int(list.size());i++){auto&o=objects[list[parentPage*7+i]];R r{d.x+20,d.y+102+i*47,d.w-40,43};g.round(r,4,FIELD);g.icon(r.x+12,r.y+10,shapeIcon(o.kind),ACC);g.text(r.x+43,r.y+13,shortName(o.name,48),17,TEXT);}g.iconButton({d.x+d.w-94,d.y+d.h-49,36,34},12);g.iconButton({d.x+d.w-48,d.y+d.h-49,36,34},13);}
 void drawImport(){
  if(importing){uiImages.clear();g.rect({0,0,W,H},C{0,0,0,.72f});R d{W*.18f,78,W*.64f,H-156};g.round(d,8,PANEL);g.border(d,BORDER);g.text(d.x+24,d.y+18,importModelMode?"Importar modelo 3D":"Importar projeto Proton",26,TEXT);g.button({d.x+d.w-106,d.y+13,86,32},"Fechar");g.text(d.x+24,d.y+57,importModelMode?"Selecione um arquivo GLB em Downloads":"Selecione um ZIP de projeto ou scene.json em Downloads",18,MUTED);
  if(imports.empty()){g.text(d.x+24,d.y+120,"Nenhum arquivo encontrado. Dê acesso aos arquivos do celular.",17,TEXT);g.button({d.x+24,d.y+174,230,42},"Permitir acesso",true,6);}else for(int i=0;i<7&&importPage*7+i<int(imports.size());i++){R r{d.x+20,d.y+93+i*48,d.w-40,43};g.round(r,4,FIELD);g.icon(r.x+12,r.y+9,6,ACC);g.text(r.x+43,r.y+12,shortName(std::filesystem::path(imports[importPage*7+i]).filename().string(),60),18,TEXT);}
  g.button({d.x+20,d.y+d.h-54,150,36},"Atualizar",false,9);g.iconButton({d.x+d.w-92,d.y+d.h-54,34,36},12);g.iconButton({d.x+d.w-49,d.y+d.h-54,34,36},13);}

 }
 void drawEditor(){
  // Desktop/mobile workspace derived from the original Proton's toolbar, hierarchy,
  // inspector and assets theme. Every control is rendered natively.
  g.rect({0,0,W,42},HEADER);g.rect({0,41,W,1},BORDER);g.iconButton({8,5,38,32},6);g.text(57,9,"Proton",19,TEXT);
  g.rect({123,10,1,22},BORDER);g.text(137,10,projectName(project)+(dirty?" *":""),19,TEXT);
  const float center=W/2;g.button({center-67,5,134,32},playing?"Parar":"Executar",playing,playing?5:4);
  g.iconButton({W-104,5,41,32},7);g.iconButton({W-56,5,42,32},6);
  g.rect({0,42,W,48},PANEL);g.rect({0,89,W,1},BORDER);
  for(int i=0;i<3;i++)g.iconButton({10+i*45.f,49,40,34},8+i,mode==i);
  g.rect({150,51,1,30},BORDER);g.iconButton({160,49,40,34},12,false,undoStack.empty()?MUTED:TEXT);g.iconButton({205,49,40,34},13,false,redoStack.empty()?MUTED:TEXT);
  g.text(259,57,mode==0?"Mover":mode==1?"Rotacionar":"Escalonar",17,MUTED);
  g.iconButton({W-154,49,42,34},showGizmo?21:22,showGizmo);g.iconButton({W-105,49,42,34},9);g.iconButton({W-56,49,42,34},11);
  g.rect(left,PANEL);g.rect(right,PANEL);g.rect(bottom,PANEL);g.border(left,BORDER);g.border(right,BORDER);g.border(bottom,BORDER);
  panelHeader(left,"Hierarquia");g.iconButton({left.w-42,94,34,26},16);g.rect({10,132,left.w-20,34},FIELD);g.icon(20,140,6,MUTED,.88f);g.text(48,140,"Cena",17,TEXT);g.text(left.w-37,141,std::to_string(objects.size()),15,MUTED);
  int rows=visibleRows();g.rect({22,166,1,std::min((float)rows*34,left.h-105)},rgb(0x393939));
  for(int i=scroll;i<(int)objects.size()&&i<scroll+rows;i++){
   auto&o=objects[i];float y=169+(i-scroll)*34;R r{7,y,left.w-14,32};
   if(i==selected){g.round(r,4,SEL);g.rect({7,y,3,32},ACC);}else if((i-scroll)%2==1)g.round(r,3,rgb(0x202020));
   float indent=o.parent.empty()?0:14;g.icon(28+indent,y+6,shapeIcon(o.kind),i==selected?ACC:MUTED,.9f);g.text(54+indent,y+7,shortName(objectName(o),o.parent.empty()?19:16),17,i==selected?WHITE:TEXT);g.icon(left.w-33,y+7,o.visible?21:22,MUTED,.82f);
  }
  g.iconButton({8,left.y+left.h-34,34,27},19);g.iconButton({46,left.y+left.h-34,34,27},18);g.text(90,left.y+left.h-27,std::to_string(objects.size())+" objetos",15,MUTED);
  g.rect({view.x,90,view.w,32},HEADER);g.rect({view.x,121,view.w,1},BORDER);
  g.rect({view.x+2,91,86,30},PANEL);g.text(view.x+14,97,playing?"Game":"Cena",17,TEXT);g.rect({view.x+3,119,84,2},ACC);
  if(view.w>390)g.text(view.x+110,97,"Perspectiva",16,MUTED);
  g.text(view.x+view.w-99,97,"GLES 2.0",15,MUTED);
  // A small orientation widget mirrors camera orbit (screen projections).
  float axx=view.x+view.w-50,ayy=view.y+45;
  g.round({axx-35,ayy-33,70,69},7,C{.12f,.13f,.15f,.86f});g.circle(axx,ayy,4,TEXT);
  V3 unitAxes[]={{1,0,0},{0,1,0},{0,0,1}};
  for(int i=0;i<3;i++){float x0,y0,x1,y1;V3 t=focus;if(screen(t,x0,y0)&&screen(t+unitAxes[i],x1,y1)){float dx=x1-x0,dy=y1-y0,m=sqrtf(dx*dx+dy*dy);if(m>1){dx*=23/m;dy*=23/m;g.line(axx,ayy,axx+dx,ayy+dy,axisColor[i],2.5f);g.circle(axx+dx,ayy+dy,7,axisColor[i]);g.center({axx+dx-7,ayy+dy-7,14,14},std::string(1,"XYZ"[i]),11,FIELD);}}}
  if(playing){g.round({view.x+10,view.y+10,104,29},4,SEL);g.icon(view.x+17,view.y+14,4,ACC,.8f);g.text(view.x+40,view.y+15,"Playing",16,WHITE);}
  else if(sel()&&sel()->visible&&showGizmo){float x0,y0;if(screen(sel()->p,x0,y0)){for(int i=0;i<3;i++){float x1,y1;if(screen(sel()->p+unitAxes[i]*1.25f,x1,y1)&&view.inside(x1,y1)){g.circle(x1,y1,7,axisColor[i]);g.center({x1-7,y1-7,14,14},std::string(1,"XYZ"[i]),11,FIELD);}}}}
  panelHeader(right,"Inspector");Obj*o=sel();float x=right.x+12;
  if(o){
   g.round({x,132,right.w-24,39},5,FIELD);g.icon(x+10,140,shapeIcon(o->kind),ACC,1.02f);g.text(x+38,140,shortName(objectName(*o),22),20,TEXT);g.icon(right.x+right.w-38,141,o->visible?21:22,MUTED,.9f);
   const char* tabs[]={"Objeto","Física","Animação"};float tw=(right.w-24-8)/3;for(int i=0;i<3;i++)g.button({x+i*(tw+4),178,tw,30},tabs[i],inspectorTab==i);
   if(inspectorTab==0){
    const char* labels[]={"Posição","Rotação","Escala"};
    for(int k=0;k<3;k++){
     g.text(x,219+k*64.f,labels[k],16,MUTED);V3 v=k==0?o->p:k==1?o->rot:o->s;float vals[]={v.x,v.y,v.z};
     for(int i=0;i<3;i++){R r=fieldRect(k,i);g.round(r,4,FIELD);g.border(r,BORDER);g.round({r.x+3,r.y+3,19,r.h-6},3,axisColor[i]);g.center({r.x+3,r.y+3,19,r.h-6},std::string(1,"XYZ"[i]),14,FIELD);char n[24];snprintf(n,sizeof n,k==1?"%.0f":"%.2f",vals[i]);g.center({r.x+24,r.y,r.w-26,r.h},n,17,TEXT);}
    }
    g.rect({right.x,409,right.w,1},BORDER);g.text(x,422,"Material",18,TEXT);
    if(o->kind==11)g.text(x,452,"Texturas do modelo GLB",17,MUTED);else for(int i=0;i<6;i++){float cw=(right.w-24-5*5)/6;R r{x+i*(cw+5),449,cw,32};g.round(r,4,colors[i]);if(!o->tintCustom&&i==o->color)g.border(r,WHITE,2.5f);}
    g.text(x,492,"Cor",16,MUTED);C c=o->tintCustom?o->tint:colors[o->color];g.round({right.x+right.w-69,489,54,24},4,c);
    g.text(x,534,"Visível",17,MUTED);toggle({right.x+right.w-63,532,45,25},o->visible);
    std::string parentLabel="Vincular objeto";for(auto&parent:objects)if(parent.uid==o->parent)parentLabel=shortName(parent.name,20);g.button({x,570,right.w-24,34},parentLabel,false,6);if(!o->parent.empty()){g.text(x,610,"Seguir rotação",15,MUTED);toggle({right.x+right.w-63,606,45,25},o->parentRotation);}
   }else if(inspectorTab==1){
    g.text(x,225,"Tipo de corpo",17,MUTED);const char* modes[]={"Nenhum","Estático","Dinâmico"};const char* m[]={"none","static","dynamic"};for(int i=0;i<3;i++)g.button({x+i*(tw+4),251,tw,36},modes[i],o->physics==m[i]);
    g.text(x,307,"Colisão",17,MUTED);g.button({x,331,(right.w-30)/2,36},"Nenhuma",o->collision=="none");g.button({x+(right.w-30)/2+6,331,(right.w-30)/2,36},"Automática",o->collision=="auto");if(o->collision=="mesh")g.text(x,376,"Mesh original (AABB nesta versão)",15,MUTED);
    g.text(x,414,"Restituição",17,MUTED);g.iconButton({x,442,36,34},17);char n[16];snprintf(n,sizeof n,"%.2f",o->restitution);g.center({x+38,442,right.w-100,34},n,18,TEXT);g.iconButton({right.x+right.w-48,442,36,34},16);
    g.text(x,502,"Modo do corpo",17,MUTED);g.button({x,528,right.w-24,36},o->bodyMode=="characterbody"?"CharacterBody":"Rigidbody",o->bodyMode=="characterbody");
    g.text(x,586,o->customCollider?"Colisor personalizado":"Colisor por dimensões",16,MUTED);
   }else{
    auto*m=o->kind==11?getModel(o->modelPath):nullptr;
    if(m&&!m->clips.empty()){int clip=std::max(0,std::min(o->animClip,int(m->clips.size())-1));g.text(x,225,"Clipes GLB",18,TEXT);g.iconButton({x,251,34,36},12);g.center({x+35,251,right.w-93,36},shortName(m->clips[clip].name,22),17,TEXT);g.iconButton({right.x+right.w-48,251,36,36},13);g.text(x,310,"Reproduzir no Play",17,MUTED);toggle({right.x+right.w-63,307,45,25},o->animPlay);g.text(x,351,"Repetir",17,MUTED);toggle({right.x+right.w-63,348,45,25},o->animLoop);g.text(x,395,"Velocidade",17,MUTED);g.iconButton({x,424,36,34},17);char n[16];snprintf(n,sizeof n,"%.2fx",o->animSpeed);g.center({x+38,424,right.w-100,34},n,18,TEXT);g.iconButton({right.x+right.w-48,424,36,34},16);g.text(x,484,"Duração: "+std::to_string(int(m->clips[clip].duration*100)/100.f).substr(0,4)+" s",17,MUTED);}
    else {g.text(x,233,"Keyframes do objeto",18,TEXT);auto&clips=o->raw.get("keyAnims").o;auto current=o->raw.get("keyAnimAuto").str();if(clips.empty()){g.text(x,266,"Nenhum clipe de objeto",16,MUTED);g.button({x,300,right.w-24,37},"Criar giro 360°",false,16);}else{g.text(x,270,std::to_string(clips.size())+" clipe(s)",16,MUTED);g.button({x,301,right.w-24,37},current.empty()?"Selecionar clipe":shortName(current,23),!current.empty(),18);g.text(x,350,"Autoplay no Play",16,MUTED);toggle({right.x+right.w-63,347,45,25},!current.empty());if(!current.empty())g.text(x,395,std::to_string(o->raw.get("keyAnims").get(current).get("keys").a.size())+" keyframes",16,TEXT);}}

    auto&scripts=o->raw.get("scripts").a;g.text(x,535,"Scripts: "+std::to_string(scripts.size()),17,TEXT);if(!scripts.empty())g.text(x,561,"Preservados no projeto",16,MUTED);
   }
   g.button({x,637,(right.w-30)/2,40},"Duplicar",false,15);g.button({x+(right.w-30)/2+6,637,(right.w-30)/2,40},"Excluir",false,14);
  }else g.center({right.x+5,190,right.w-10,72},"Selecione um objeto",18,MUTED);
  // Bottom dock: functional primitive library and event console.
  g.rect({bottom.x,bottom.y,bottom.w,36},HEADER);g.rect({bottom.x,bottom.y+35,bottom.w,1},BORDER);
  const char* bt[]={"Geometria","Modelos","Console"};for(int i=0;i<3;i++){R r{10+i*120.f,bottom.y+4,120,31};if(bottomTab==i){g.rect(r,PANEL);g.rect({r.x,bottom.y+33,r.w,2},ACC);}g.icon(r.x+7,r.y+4,i==2?20:6,bottomTab==i?ACC:MUTED,.85f);g.text(r.x+31,r.y+4,bt[i],16,TEXT);}
  if(bottomTab==1)g.button({bottom.w-170,bottom.y+5,158,27},"Importar GLB",false,6);
  if(bottomTab==0||bottomTab==1){int start=(bottomTab==0?primPage:assetPage)*cards();int size=bottomTab==0?11:int(catalog.size());for(int i=0;i<cards()&&start+i<size;i++){int k=start+i;R r=assetCard(i);g.round(r,5,FIELD);g.border(r,BORDER);if(bottomTab==1){std::string thumb="proton-thumbs/"+baseName(catalog[k])+".jpg";if(thumbnail(thumb))image({r.x+r.w/2-24,r.y+2,48,46},thumb);else g.icon(r.x+r.w/2-17,r.y+7,0,ACC,1.65f);}else g.icon(r.x+r.w/2-17,r.y+7,shapeIcon(k),ACC,1.65f);g.center({r.x,r.y+48,r.w,24},bottomTab==0?kindNames[k]:shortName(baseName(catalog[k]),size_t(std::max(7.f,r.w/9))),15,TEXT);}
   g.iconButton({bottom.w-85,bottom.y+48,35,32},12);g.iconButton({bottom.w-45,bottom.y+48,35,32},13);g.center({bottom.w-85,bottom.y+87,75,28},std::to_string(1+(bottomTab==0?primPage:assetPage))+"/"+std::to_string(std::max(1,(size+cards()-1)/cards())),15,MUTED);
  }else{if(logs.empty())g.text(15,bottom.y+48,"Nenhum evento registrado",17,MUTED);int n=(int)logs.size();for(int i=std::max(0,n-3);i<n;i++){float yy=bottom.y+43+(i-std::max(0,n-3))*25;g.circle(20,yy+12,3,ACC);g.text(32,yy+2,shortName(logs[i],75),16,TEXT);}g.button({bottom.w-91,bottom.y+5,80,26},"Limpar");}
  g.rect({0,H-26,W,26},HEADER);g.rect({0,H-26,W,1},BORDER);g.circle(14,H-13,4,rgb(0x75bf8d));g.text(26,H-21,playing?"Simulação em execução":dirty?"Alterações não salvas":"Pronto",15,MUTED);
  g.text(300,H-21,std::to_string(objects.size())+" objetos",15,MUTED);g.text(W-263,H-21,"C++ Native  |  Preview 28",15,MUTED);
 }
 void render(){if(!ready||!win)return;eglQuerySurface(display,surface,EGL_WIDTH,&px);eglQuerySurface(display,surface,EGL_HEIGHT,&py);if(px<1||py<1)return;ratio=py/H;W=px/ratio;layout();glViewport(0,0,px,py);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glClearColor(BG.r,BG.g,BG.b,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  if(home)drawHome();else{scene();drawEditor();}if(importing)drawImport();if(parentPicker)drawParentPicker();
  if(!notice.empty()&&now<noticeUntil){float ww=std::max(180.f,g.textWidth(notice,18.f)+35);R n{(W-ww)/2,H-203,ww,38};g.rect(n,FIELD);g.border(n,ACC);g.center(n,notice,18.f,TEXT);}
  g.flush(W,H);drawImages();eglSwapBuffers(display,surface);
 }
 void play(){if(!playing){backup=objects;auto initial=states(objects);for(auto&o:objects){o.vel={};o.animTime=0;auto name=o.raw.get("keyAnimAuto").str();auto&clip=o.raw.get("keyAnims").get(name);if(!name.empty()&&!clip.get("keys").a.empty()){auto v=keyPose(clip,0);o.p=o.p+v.p;o.rot=o.rot+v.r;o.s={o.s.x*v.s.x,o.s.y*v.s.y,o.s.z*v.s.z};}}parentSync(objects,initial);playing=true;lastFrame=0;physicsAccum=playTime=0;}else{objects=backup;playing=false;backup.clear();}}
 void tick(float dt){if(!playing)return;physicsAccum+=dt;float oldTime=playTime;playTime+=dt;stepKeyframes(objects,oldTime,playTime);for(auto&o:objects)if(o.animPlay)o.animTime+=dt*o.animSpeed;int steps=0;while(physicsAccum>=1.f/120&&steps++<8){auto old=states(objects);stepPhysics(objects,1.f/120);parentSync(objects,old);physicsAccum-=1.f/120;}}
 static void frame(int64_t t,void*data){App*p=(App*)data;if(!p||p!=global)return;p->frameQueued=false;timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);p->now=ts.tv_sec+ts.tv_nsec*1e-9;float dt=p->lastFrame>0?clamp(float(p->now-p->lastFrame),0,.05f):0;p->lastFrame=p->now;if(!p->resumed||!p->ready)return;p->tick(dt);p->render();if(p->playing||p->now<p->noticeUntil)p->schedule();else p->lastFrame=0;}
 void schedule(){if(!frameQueued&&ready&&resumed){frameQueued=true;
#ifdef __ANDROID__
 AChoreographer_postFrameCallback64(AChoreographer_getInstance(),frame,this);
#else
 AChoreographer_postFrameCallback(AChoreographer_getInstance(),frame,this);
#endif
}}
 void change(int group,int ax,float delta){if(!sel()||playing)return;auto before=states(objects);auto&v=component(values(*sel(),group),ax);v=clamp(v+delta,group==2?.001f:-10000.f,10000.f);parentSync(objects,before);dirty=true;}
 void tap(float x,float y){ 
  if(parentPicker){R d{W*.25f,88,W*.5f,H-176};if(R{d.x+d.w-100,d.y+10,80,35}.inside(x,y)){parentPicker=false;return;}auto list=parentOptions();if(R{d.x+d.w-94,d.y+d.h-49,36,34}.inside(x,y)){parentPage=std::max(0,parentPage-1);return;}if(R{d.x+d.w-48,d.y+d.h-49,36,34}.inside(x,y)){parentPage=std::min(std::max(0,(int(list.size())-1)/7),parentPage+1);return;}if(sel()){if(R{d.x+20,d.y+59,d.w-40,36}.inside(x,y)){checkpoint();sel()->parent.clear();dirty=true;parentPicker=false;return;}for(int i=0;i<7&&parentPage*7+i<int(list.size());i++)if(R{d.x+20,d.y+102+i*47,d.w-40,43}.inside(x,y)){checkpoint();sel()->parent=objects[list[parentPage*7+i]].uid;sel()->parentRotation=true;dirty=true;parentPicker=false;return;}}return;}

  if(importing){R d{W*.18f,78,W*.64f,H-156};if(R{d.x+d.w-106,d.y+13,86,32}.inside(x,y)){importing=false;return;}if(R{d.x+20,d.y+d.h-54,150,36}.inside(x,y)){scanImports();return;}if(R{d.x+24,d.y+174,230,42}.inside(x,y)&&imports.empty()){storagePermission();return;}if(R{d.x+d.w-92,d.y+d.h-54,34,36}.inside(x,y)){importPage=std::max(0,importPage-1);return;}if(R{d.x+d.w-49,d.y+d.h-54,34,36}.inside(x,y)){importPage=std::min(std::max(0,(int(imports.size())-1)/7),importPage+1);return;}for(int i=0;i<7&&importPage*7+i<int(imports.size());i++)if(R{d.x+20,d.y+93+i*48,d.w-40,43}.inside(x,y)){if(importModelMode)importModelFile(imports[importPage*7+i]);else importProject(imports[importPage*7+i]);return;}return;}
  if(home){
   if(R{W-440,112,190,43}.inside(x,y)){importing=true;importModelMode=false;scanImports();return;}if(R{W-236,112,194,43}.inside(x,y)||(projects.empty()&&R{W/2-95,417,190,42}.inside(x,y))){create();return;}
   if(R{W-95,H-70,36,30}.inside(x,y)){homePage=std::max(0,homePage-1);return;}if(R{W-52,H-70,36,30}.inside(x,y)){homePage=std::min(std::max(0,(int(projects.size())-1)/12),homePage+1);return;}
   for(int i=0;i<12&&homePage*12+i<int(projects.size());i++)if(homeCard(i).inside(x,y)){load(projects[homePage*12+i].number);return;}return;}
  if(R{8,5,38,32}.inside(x,y)){if(playing)play();if(dirty&&!save()){message("Erro ao salvar");return;}home=true;readProjects();return;}
  if(R{W/2-67,5,134,32}.inside(x,y)){play();message(playing?"Play iniciado":"Play encerrado");return;}
  if(R{W-56,5,42,32}.inside(x,y)){if(!playing)exportProject();return;}
  if(R{W-104,5,41,32}.inside(x,y)){if(playing)message("Pare o Play para salvar");else message(save()?"Cena salva":"Erro ao salvar");return;}
  if(R{W-154,49,42,34}.inside(x,y)){showGizmo=!showGizmo;return;}
  if(R{W-105,49,42,34}.inside(x,y)){yaw=42;pitch=26;dist=9;focus={0,.55f,0};return;}
  if(R{W-56,49,42,34}.inside(x,y)){if(sel()){focus=sel()->p;dist=clamp(std::max({sel()->s.x,sel()->s.y,sel()->s.z})*4.2f,3.2f,25.f);}else{focus={0,.55f,0};dist=9;}return;}
  for(int i=0;i<3;i++)if(R{10+i*120.f,bottom.y+4,120,31}.inside(x,y)){bottomTab=i;return;}
  if(bottomTab==1&&R{bottom.w-170,bottom.y+5,158,27}.inside(x,y)){if(!playing){importModelMode=true;importing=true;scanImports();}return;}
  if(bottomTab==2&&R{bottom.w-91,bottom.y+5,80,26}.inside(x,y)){logs.clear();return;}
  if(bottomTab==0||bottomTab==1){int&pg=bottomTab==0?primPage:assetPage;int size=bottomTab==0?11:int(catalog.size());if(R{bottom.w-85,bottom.y+48,35,32}.inside(x,y)){pg=std::max(0,pg-1);return;}if(R{bottom.w-45,bottom.y+48,35,32}.inside(x,y)){pg=std::min(std::max(0,(size-1)/cards()),pg+1);return;}}
  if(playing)return;
  if(R{160,49,40,34}.inside(x,y)){restore(false);return;}
  if(R{205,49,40,34}.inside(x,y)){restore(true);return;}
  for(int i=0;i<3;i++)if(R{10+i*45.f,49,40,34}.inside(x,y)){mode=i;return;}
  if(R{left.w-42,94,34,26}.inside(x,y)){bottomTab=0;add(0);return;}
  if(R{8,left.y+left.h-34,34,27}.inside(x,y)){scroll=std::max(0,scroll-1);return;}
  if(R{46,left.y+left.h-34,34,27}.inside(x,y)){scroll=std::min(std::max(0,(int)objects.size()-visibleRows()),scroll+1);return;}
  if(x<left.w&&y>=169&&y<169+visibleRows()*34){int idx=scroll+int((y-169)/34);if(idx>=0&&idx<(int)objects.size()){selected=idx;if(x>left.w-42){checkpoint();objects[idx].visible=!objects[idx].visible;dirty=true;}return;}}
  if(bottomTab==0||bottomTab==1)for(int i=0;i<cards();i++)if(assetCard(i).inside(x,y)){int k=(bottomTab==0?primPage:assetPage)*cards()+i;if(bottomTab==0&&k<11)add(k);if(bottomTab==1&&k<int(catalog.size()))addModel(catalog[k]);return;}
  if(sel()){
   auto&o=*sel();float a=right.x+12;
   float tw=(right.w-24-8)/3;for(int i=0;i<3;i++)if(R{a+i*(tw+4),178,tw,30}.inside(x,y)){inspectorTab=i;return;}
   if(R{right.x+right.w-75,132,62,39}.inside(x,y)){checkpoint();o.visible=!o.visible;dirty=true;return;}
   if(inspectorTab==0){for(int k=0;k<3;k++)for(int i=0;i<3;i++){R r=fieldRect(k,i);if(r.inside(x,y)){checkpoint();mode=k;change(k,i,(x<r.x+r.w/2?-1.f:1.f)*(k==1?5.f:k==0?.1f:.05f));return;}}
    if(o.kind!=11)for(int i=0;i<6;i++){float cw=(right.w-24-5*5)/6;if(R{a+i*(cw+5),449,cw,32}.inside(x,y)){checkpoint();o.color=i;o.tintCustom=false;dirty=true;return;}}
    if(R{right.x+right.w-75,527,62,35}.inside(x,y)){checkpoint();o.visible=!o.visible;dirty=true;return;}if(R{a,570,right.w-24,34}.inside(x,y)){parentPage=0;parentPicker=true;return;}if(!o.parent.empty()&&R{right.x+right.w-75,605,62,27}.inside(x,y)){checkpoint();o.parentRotation=!o.parentRotation;dirty=true;return;}
   }else if(inspectorTab==1){const char* m[]={"none","static","dynamic"};for(int i=0;i<3;i++)if(R{a+i*(tw+4),251,tw,36}.inside(x,y)){checkpoint();o.physics=m[i];o.dynamic=i==2;dirty=true;return;}
    if(R{a,331,(right.w-30)/2,36}.inside(x,y)||R{a+(right.w-30)/2+6,331,(right.w-30)/2,36}.inside(x,y)){checkpoint();o.collision=x<right.x+right.w/2?"none":"auto";dirty=true;return;}
    if(R{a,442,36,34}.inside(x,y)||R{right.x+right.w-48,442,36,34}.inside(x,y)){checkpoint();o.restitution=clamp(o.restitution+(x<right.x+right.w/2?-.1f:.1f),0,1);dirty=true;return;}
    if(R{a,528,right.w-24,36}.inside(x,y)){checkpoint();o.bodyMode=o.bodyMode=="characterbody"?"rigidbody":"characterbody";dirty=true;return;}
   }else{auto*m=o.kind==11?getModel(o.modelPath):nullptr;if(m&&!m->clips.empty()){
    if(R{a,251,34,36}.inside(x,y)||R{right.x+right.w-48,251,36,36}.inside(x,y)){checkpoint();o.animClip=(std::max(0,std::min(o.animClip,int(m->clips.size())-1))+(x<right.x+right.w/2?int(m->clips.size())-1:1))%m->clips.size();dirty=true;return;}
    if(R{right.x+right.w-75,302,62,35}.inside(x,y)){checkpoint();o.animPlay=!o.animPlay;dirty=true;return;}if(R{right.x+right.w-75,343,62,35}.inside(x,y)){checkpoint();o.animLoop=!o.animLoop;dirty=true;return;}
    if(R{a,424,36,34}.inside(x,y)||R{right.x+right.w-48,424,36,34}.inside(x,y)){checkpoint();o.animSpeed=clamp(o.animSpeed+(x<right.x+right.w/2?-.25f:.25f),0,5);dirty=true;return;}}else {auto&clips=o.raw.get("keyAnims").o;std::string current=o.raw.get("keyAnimAuto").str();if(R{a,300,right.w-24,38}.inside(x,y)){checkpoint();if(clips.empty()){o.raw["keyAnims"]["Giro"]=pj::parse(R"json({"keys":[{"t":0,"r":[0,0,0]},{"t":2,"r":[0,360,0]}],"loop":true,"ease":false,"speed":1})json");o.raw["keyAnimAuto"]="Giro";}else{auto it=clips.find(current);if(it==clips.end()||++it==clips.end())it=clips.begin();o.raw["keyAnimAuto"]=it->first;}dirty=true;return;}if(!clips.empty()&&R{right.x+right.w-75,342,62,35}.inside(x,y)){checkpoint();o.raw["keyAnimAuto"]=current.empty()?clips.begin()->first:"";dirty=true;return;}}}
   if(R{a,637,(right.w-30)/2,40}.inside(x,y)){if(objects.size()<maxObjs){checkpoint();Obj copy=o;copy.id=nextId++;copy.uid=makeUid();copy.name+=" (cópia)";copy.p.x+=.75f;objects.push_back(copy);selected=(int)objects.size()-1;scroll=std::max(0,selected-visibleRows()+1);dirty=true;message("Objeto duplicado");}else message("Limite de objetos");return;}
   if(R{a+(right.w-30)/2+6,637,(right.w-30)/2,40}.inside(x,y)){checkpoint();std::string removed=o.uid;for(auto&q:objects)if(q.parent==removed)q.parent.clear();objects.erase(objects.begin()+selected);selected=objects.empty()?-1:std::min(selected,(int)objects.size()-1);scroll=std::min(scroll,std::max(0,(int)objects.size()-visibleRows()));dirty=true;message("Objeto excluído");return;}
  }
  if(view.inside(x,y)){int best=-1;float score=45*45;for(int i=0;i<(int)objects.size();i++){if(objects[i].kind==2||!objects[i].visible)continue;float xx,yy;if(screen(objects[i].p,xx,yy)){float d=(x-xx)*(x-xx)+(y-yy)*(y-yy);if(d<score){score=d;best=i;}}}if(best>=0){selected=best;scroll=std::max(0,best-visibleRows()+1);}else selected=-1;}
 }
 bool inputEvent(AInputEvent*e){
  if(AInputEvent_getType(e)==AINPUT_EVENT_TYPE_KEY){if(AKeyEvent_getKeyCode(e)==AKEYCODE_BACK&&AKeyEvent_getAction(e)==AKEY_EVENT_ACTION_UP&&(importing||parentPicker)){importing=false;parentPicker=false;return true;}if(AKeyEvent_getKeyCode(e)==AKEYCODE_BACK&&AKeyEvent_getAction(e)==AKEY_EVENT_ACTION_UP&&!home){if(playing)play();if(!dirty||save()){home=true;readProjects();}else message("Erro ao salvar");return true;}return false;}
  if(AInputEvent_getType(e)!=AINPUT_EVENT_TYPE_MOTION||ratio<=0)return false;
  int act=AMotionEvent_getAction(e)&AMOTION_EVENT_ACTION_MASK;size_t n=AMotionEvent_getPointerCount(e);if(n==0)return true;
  float x=AMotionEvent_getX(e,0)/ratio,y=AMotionEvent_getY(e,0)/ratio;
  if(act==AMOTION_EVENT_ACTION_DOWN){
   touchX=lastX=x;touchY=lastY=y;inViewport=!home&&!importing&&!parentPicker&&view.inside(x,y);drag=false;pinch=0;dragGroup=dragAxis=gizmoAxis=-1;editStarted=false;
   if(!home&&!importing&&!parentPicker&&!playing&&sel()){
    if(inspectorTab==0)for(int k=0;k<3;k++)for(int i=0;i<3;i++)if(fieldRect(k,i).inside(x,y)){dragGroup=k;dragAxis=i;}
    if(inViewport&&showGizmo&&sel()->visible){V3 axes[]={{1,0,0},{0,1,0},{0,0,1}};float distance=16*16;for(int i=0;i<3;i++){float x1,y1;if(screen(sel()->p+axes[i]*1.25f,x1,y1)){float d=(x-x1)*(x-x1)+(y-y1)*(y-y1);if(d<distance){distance=d;gizmoAxis=i;}}}}
   }
  }
  else if(act==AMOTION_EVENT_ACTION_POINTER_DOWN){drag=true;pinch=0;dragGroup=dragAxis=gizmoAxis=-1;}
  else if(act==AMOTION_EVENT_ACTION_MOVE){
   if(n>=2&&inViewport){float dx=x-AMotionEvent_getX(e,1)/ratio,dy=y-AMotionEvent_getY(e,1)/ratio,d=sqrtf(dx*dx+dy*dy);if(pinch>1&&d>1)dist=clamp(dist*pinch/d,2.7f,35.f);pinch=d;drag=true;}
   else{
    if(fabsf(x-touchX)+fabsf(y-touchY)>7)drag=true;
    if(drag&&dragGroup>=0&&sel()&&!playing){if(!editStarted){checkpoint();editStarted=true;mode=dragGroup;}change(dragGroup,dragAxis,(x-lastX)*(dragGroup==1?.55f:dragGroup==2?.009f:.017f));}
    else if(drag&&gizmoAxis>=0&&inViewport&&sel()&&!playing){
     if(!editStarted){checkpoint();editStarted=true;}V3 axes[]={{1,0,0},{0,1,0},{0,0,1}};float x0,y0,x1,y1;
     if(screen(sel()->p,x0,y0)&&screen(sel()->p+axes[gizmoAxis]*1.25f,x1,y1)){float dx=x1-x0,dy=y1-y0,len=std::max(8.f,sqrtf(dx*dx+dy*dy));float d=((x-lastX)*dx+(y-lastY)*dy)/len;change(mode,gizmoAxis,d*(mode==1?.65f:mode==2?.012f:1.25f/len));}
    }
    else if(drag&&inViewport){yaw+=(x-lastX)*.34f;pitch=clamp(pitch+(y-lastY)*.27f,8,80);}
   }
   lastX=x;lastY=y;
  }
  else if(act==AMOTION_EVENT_ACTION_UP){if(!drag&&fabsf(x-touchX)+fabsf(y-touchY)<14)tap(x,y);pinch=0;drag=false;dragGroup=dragAxis=gizmoAxis=-1;}
  else if(act==AMOTION_EVENT_ACTION_CANCEL){pinch=0;drag=false;dragGroup=dragAxis=gizmoAxis=-1;}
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
void resume(ANativeActivity*a){if(auto*p=get(a)){p->resumed=true;p->lastFrame=0;if(p->importing)p->scanImports();p->schedule();}}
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
