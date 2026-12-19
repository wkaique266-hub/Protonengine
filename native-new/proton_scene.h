// Scene serialization matching Proton Preview 28. Unknown fields remain untouched.
using J=pj::J;
const char* kindNames[]={"Cubo","Esfera","Plano","Cone","Cápsula","Cilindro","Vazio","Câmera","Sol","Luz pontual","Direcional","Modelo","Som","Ouvinte","Partículas","Escultura","Objeto"};
const char* kindTypes[]={"cube","sphere","plane","cone","capsule","cylinder","empty","camera","sun","point","directional","model","sound","listener","particles","sculpt","unknown"};
const C colors[]={rgb(0x63add4),rgb(0xe5a262),rgb(0x91bb8b),rgb(0xb69dd9),rgb(0xd6d9de),rgb(0x575e66)};
int kindFor(const std::string&t){for(int i=0;i<16;i++)if(t==kindTypes[i])return i;return 16;}
int shapeIcon(int k){return k==1||k==4||k==5?1:k==2?2:k==3?3:k==11||k==6?6:k>=7?0:0;}
struct Obj{
 int id=0,kind=0,color=0;std::string uid,name,type,parent,modelPath,physics="none",collision="none",material="standard",bodyMode="rigidbody";J raw=J::object();
 V3 p{0,.5f,0},rot{},s{1,1,1},vel{},half{.5f,.5f,.5f},center{},colSize{.6f,1.8f,.6f},colOff{};
 C tint=colors[0];bool tintCustom=false,visible=true,dynamic=false,customCollider=false,parentRotation=false,animPlay=false,animLoop=true;
 float restitution=.55f,animSpeed=1,animTime=0;int animClip=0;int layer=0,mask=255;
};
inline float safeFloat(const J&j,double d=0){return clamp(float(j.number(d)),-10000,10000);}
inline V3 fields(const J&j,const char*x,const char*y,const char*z,float d=0){return{safeFloat(j.get(x),d),safeFloat(j.get(y),d),safeFloat(j.get(z),d)};}
inline Obj readObject(const J&j,int id){Obj o;o.raw=j;o.id=id;o.uid=j.get("id").str("native-"+std::to_string(id));o.parent=j.get("parentId").str();o.type=j.get("type").str("cube");o.kind=kindFor(o.type);o.name=j.get("name").str(kindNames[o.kind]);o.p=fields(j,"x","y","z");o.rot=fields(j,"rx","ry","rz");o.s=fields(j,"sx","sy","sz",1);for(float*v:{&o.s.x,&o.s.y,&o.s.z})if(fabsf(*v)<.001f)*v=.001f;o.visible=j.get("active").boolean(true);o.physics=j.get("physics").str("none");o.dynamic=o.physics=="dynamic";o.collision=j.get("collision").str("none");o.material=j.get("material").str("standard");o.bodyMode=j.get("bodyMode").str("rigidbody");o.modelPath=j.get("modelPath").str();o.parentRotation=j.get("parentRotation").boolean();o.restitution=clamp(j.get("restitution").number(.55),0,1);o.animClip=j.get("animationClip").integer();o.animPlay=j.get("animationPlay").boolean();o.animLoop=j.get("animationLoop").boolean(true);o.animSpeed=clamp(j.get("animationSpeed").number(1),0,5);o.layer=std::max(0,std::min(7,j.get("collisionLayer").integer()));o.mask=j.get("collisionMask").integer(255)&255;
 auto b=j.get("bounds");if(b.a.size()==6){o.half={fabsf(safeFloat(b.at(0),.5)),fabsf(safeFloat(b.at(1),.5)),fabsf(safeFloat(b.at(2),.5))};o.center={safeFloat(b.at(3)),safeFloat(b.at(4)),safeFloat(b.at(5))};}
 auto c=j.get("collider");if(c.a.size()==6){o.customCollider=true;o.colSize={std::max(.02f,fabsf(safeFloat(c.at(0)))),std::max(.02f,fabsf(safeFloat(c.at(1)))),std::max(.02f,fabsf(safeFloat(c.at(2))))};o.colOff={safeFloat(c.at(3)),safeFloat(c.at(4)),safeFloat(c.at(5))};}
 auto col=j.get("color").str("#63add4");if(col.size()==7&&col[0]=='#'&&col.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos){unsigned c=std::strtoul(col.c_str()+1,nullptr,16);o.tint=rgb(c);o.tintCustom=true;}
 return o;
}
inline J trip6(V3 a,V3 b){J j=J::array();for(float x:{a.x,a.y,a.z,b.x,b.y,b.z})j.a.emplace_back(double(x));return j;}
inline J objectJson(const Obj&o){J j=o.raw;j["id"]=o.uid;j["name"]=o.name;j["type"]=o.type.empty()?std::string(kindTypes[o.kind]):o.type;j["parentId"]=o.parent;j["parentRotation"]=o.parentRotation;j["active"]=o.visible;
 j["x"]=double(o.p.x);j["y"]=double(o.p.y);j["z"]=double(o.p.z);j["rx"]=double(o.rot.x);j["ry"]=double(o.rot.y);j["rz"]=double(o.rot.z);j["sx"]=double(o.s.x);j["sy"]=double(o.s.y);j["sz"]=double(o.s.z);
 j["physics"]=o.physics;j["collision"]=o.collision;j["bodyMode"]=o.bodyMode;j["restitution"]=double(o.restitution);j["material"]=o.material;j["modelPath"]=o.modelPath;j["bounds"]=trip6(o.half,o.center);if(o.customCollider)j["collider"]=trip6(o.colSize,o.colOff);else j.o.erase("collider");
 j["animationClip"]=o.animClip;j["animationPlay"]=o.animPlay;j["animationLoop"]=o.animLoop;j["animationSpeed"]=double(o.animSpeed);j["collisionLayer"]=o.layer;j["collisionMask"]=o.mask;C c=o.tintCustom?o.tint:colors[o.color];char col[10];snprintf(col,sizeof col,"#%02x%02x%02x",int(clamp(c.r,0,1)*255+.5f),int(clamp(c.g,0,1)*255+.5f),int(clamp(c.b,0,1)*255+.5f));j["color"]=std::string(col);if(j.get("scripts").t==J::Null)j["scripts"]=J::array();return j;}
struct Box{V3 c,h;};
inline float axis(V3 v,int i){return i==0?v.x:i==1?v.y:v.z;}
inline float& axisRef(V3&v,int i){return i==0?v.x:i==1?v.y:v.z;}
inline Box bounds(const Obj&o){if(o.kind==4&&o.raw.get("nativePlayer").boolean(false)){float r=clamp(o.customCollider?std::min(o.colSize.x,o.colSize.z)*.5f:std::min(fabsf(o.s.x),fabsf(o.s.z))*.5f,.08f,4),h=clamp(o.customCollider?o.colSize.y*.5f:fabsf(o.s.y),r,8);return {o.p+(o.customCollider?transform(rotate({0,o.rot.y,0}),o.colOff):V3{}),{r,h,r}};}V3 local=o.kind==11?o.half:V3{.5f,o.kind==2?.015f:o.kind==4?1.f:.5f,.5f};V3 h{fabsf(o.s.x)*local.x,fabsf(o.s.y)*local.y,fabsf(o.s.z)*local.z},off{o.center.x*o.s.x,o.center.y*o.s.y,o.center.z*o.s.z};if(o.customCollider){h=o.colSize*.5f;off=o.colOff;}M r=rotate(o.rot);V3 ext{fabsf(r.m[0])*h.x+fabsf(r.m[4])*h.y+fabsf(r.m[8])*h.z,fabsf(r.m[1])*h.x+fabsf(r.m[5])*h.y+fabsf(r.m[9])*h.z,fabsf(r.m[2])*h.x+fabsf(r.m[6])*h.y+fabsf(r.m[10])*h.z};return {o.p+transform(r,off),ext};}
inline bool physical(const Obj&o){return o.visible&&(o.kind<=5||o.kind==11||o.kind==15);}
#include "proton_character.h"
// Conservative XZ grid; large colliders and huge sweeps use the full list.
struct PhysicsGrid{
 static constexpr float cell=4.f;struct Area{int x0,x1,z0,z1;bool large;};
 std::map<std::pair<int,int>,std::vector<size_t>> cells;
 std::vector<size_t> large,all;std::vector<Area> region;std::vector<unsigned> seen;unsigned epoch=0;bool enabled=false;
 explicit PhysicsGrid(size_t n):region(n),seen(n){}
 static Area area(Box b,int axis=-1,float delta=0){
  float x0=b.c.x-b.h.x,x1=b.c.x+b.h.x,z0=b.c.z-b.h.z,z1=b.c.z+b.h.z;
  if(axis==0){x0+=std::min(0.f,delta);x1+=std::max(0.f,delta);}else if(axis==2){z0+=std::min(0.f,delta);z1+=std::max(0.f,delta);}
  if(!std::isfinite(x0)||!std::isfinite(x1)||!std::isfinite(z0)||!std::isfinite(z1)||std::max({fabsf(x0),fabsf(x1),fabsf(z0),fabsf(z1)})>1e8f)return {0,0,0,0,true};
  // The padding covers roundoff at the exact grid boundary.
  int ax=int(floorf((x0-.001f)/cell)),bx=int(floorf((x1+.001f)/cell)),az=int(floorf((z0-.001f)/cell)),bz=int(floorf((z1+.001f)/cell));
  return {ax,bx,az,bz,int64_t(bx-ax+1)*int64_t(bz-az+1)>64};
 }
 void insert(size_t i,Box b){Area a=area(b);region[i]=a;if(a.large){large.push_back(i);return;}for(int x=a.x0;x<=a.x1;x++)for(int z=a.z0;z<=a.z1;z++)cells[{x,z}].push_back(i);}
 void update(size_t i,Box b){if(!enabled)return;Area a=region[i],n=area(b);if(a.large==n.large&&(a.large||(a.x0==n.x0&&a.x1==n.x1&&a.z0==n.z0&&a.z1==n.z1)))return;
  auto erase=[&](std::vector<size_t>&v){v.erase(std::remove(v.begin(),v.end(),i),v.end());};
  if(a.large)erase(large);else for(int x=a.x0;x<=a.x1;x++)for(int z=a.z0;z<=a.z1;z++){auto it=cells.find({x,z});if(it!=cells.end()){erase(it->second);if(it->second.empty())cells.erase(it);}}
  insert(i,b);
 }
 const std::vector<size_t>& query(Box b,int axis,float delta,std::vector<size_t>&out){if(!enabled)return all;auto a=area(b,axis,delta);if(a.large)return all;out.clear();++epoch;if(!epoch){std::fill(seen.begin(),seen.end(),0);epoch=1;}
  auto add=[&](size_t i){if(seen[i]!=epoch){seen[i]=epoch;out.push_back(i);}};for(auto i:large)add(i);for(int x=a.x0;x<=a.x1;x++)for(int z=a.z0;z<=a.z1;z++){auto it=cells.find({x,z});if(it!=cells.end())for(auto i:it->second)add(i);}
  // Preserve the collision loop's original object order.
  std::sort(out.begin(),out.end());return out;
 }
};
inline void stepPhysics(std::vector<Obj>&objects,float dt){
 std::vector<size_t> moving,colliders;moving.reserve(objects.size());colliders.reserve(objects.size());for(size_t i=0;i<objects.size();i++){auto&o=objects[i];if(!physical(o))continue;if(o.physics=="dynamic"&&!playerBody(o))moving.push_back(i);if(o.collision!="none")colliders.push_back(i);}if(moving.empty())return;
 std::vector<Collider> cs(objects.size());for(auto i:colliders)cs[i]=colliderShape(objects[i]);for(auto i:moving)if(objects[i].collision=="none")cs[i]=colliderShape(objects[i]);
 PhysicsGrid grid(objects.size());grid.all=std::move(colliders);grid.enabled=grid.all.size()>=48;for(auto i:grid.all)if(grid.enabled)grid.insert(i,cs[i].box);std::vector<size_t> candidates;candidates.reserve(64);
 for(size_t i:moving){auto&o=objects[i];o.vel.y=std::max(-80.f,o.vel.y-9.81f*dt);bool grounded=false;for(int a:{1,0,2}){float delta=axis(o.vel,a)*dt,allowed=delta;Collider b=cs[i];size_t hit=objects.size();if(o.collision!="none"&&fabsf(delta)>1e-8)for(size_t k:grid.query(b.box,a,delta,candidates)){if(i==k)continue;auto&q=objects[k];if(!collides(o,q))continue;float v=colliderSweep(b,cs[k],a,allowed);if(fabsf(v)<fabsf(allowed)-1e-8f){allowed=v;hit=k;}}
 axisRef(o.p,a)+=allowed;axisRef(cs[i].box.c,a)+=allowed;if(hit<objects.size()&&fabsf(allowed-delta)>1e-7f){auto&q=objects[hit];float rest=o.bodyMode=="characterbody"?0:clamp(std::min(o.restitution,q.restitution),0,1);V3 n=contactNormal(cs[i],cs[hit],a,delta);if(a==1&&delta<0&&n.y>.4f)grounded=true;
 float vn=dot(o.vel,n);if(q.physics=="dynamic"&&!playerBody(q)){float rel=dot(o.vel-q.vel,n);if(rel<0){float m=bodyMass(o),massQ=bodyMass(q);float bounce=fabsf(rel)<.8f?0:rest;float impulse=-(1+bounce)*rel/(1/m+1/massQ);o.vel=o.vel+n*(impulse/m);q.vel=q.vel-n*(impulse/massQ);}else if(vn<0)o.vel=o.vel-n*vn;}
 else if(vn<0){float bounce=fabsf(vn)<.8f?0:rest;o.vel=o.vel-n*((1+bounce)*vn);}
 }}

 if(grounded){float speed=hypotf(o.vel.x,o.vel.z),drop=9.81f*bodyFriction(o)*dt;if(speed>0){float factor=std::max(0.f,1-drop/speed);o.vel.x*=factor;o.vel.z*=factor;}}
 else{float drag=std::max(0.f,1-.08f*dt);o.vel.x*=drag;o.vel.z*=drag;}
 if(o.collision!="none")grid.update(i,cs[i].box);
 if(o.p.y<-10000||!std::isfinite(o.p.y)){o.p.y=-10000;o.vel={};}
 }}
inline M transposeRot(M m){for(int a=0;a<3;a++)for(int b=a+1;b<3;b++)std::swap(m.m[a*4+b],m.m[b*4+a]);return m;}
inline M typeRot(int k,V3 v){if(k>=7&&k<=10)return rotate({0,v.y,0})*rotate({v.x,0,0})*rotate({0,0,v.z});return rotate(v);}
inline V3 typeEuler(int k,const M&m){float x,y,z;if(k>=7&&k<=10){float a=clamp(-m.m[9],-1,1);x=asinf(a);if(fabsf(a)<.99999f){y=atan2f(m.m[8],m.m[10]);z=atan2f(m.m[1],m.m[5]);}else{y=atan2f(-m.m[2],m.m[0]);z=0;}}else{float b=clamp(m.m[8],-1,1);y=asinf(b);if(fabsf(b)<.99999f){x=atan2f(-m.m[9],m.m[10]);z=atan2f(-m.m[4],m.m[0]);}else{x=atan2f(m.m[6],m.m[5]);z=0;}}return {x*180/PI,y*180/PI,z*180/PI};}
struct TransformState{V3 p,r,s;};
inline std::vector<TransformState> states(const std::vector<Obj>&o){std::vector<TransformState> s;s.reserve(o.size());for(auto&x:o)s.push_back({x.p,x.rot,x.s});return s;}
inline void parentSync(std::vector<Obj>&o,const std::vector<TransformState>&before){if(before.size()!=o.size()||std::none_of(o.begin(),o.end(),[](const Obj&x){return !x.parent.empty();}))return;std::map<std::string,int> ids;for(size_t i=0;i<o.size();i++)ids[o[i].uid]=i;std::vector<unsigned char> done(o.size());auto visit=[&](auto&&self,int i,int depth)->void{if(done[i]||depth>128)return;done[i]=1;auto it=ids.find(o[i].parent);if(it!=ids.end()&&it->second!=i){int p=it->second;if(done[p]!=1){self(self,p,depth+1);auto&x=o[i];auto&y=o[p];auto&b=before[p];auto diff=y.rot-b.r;bool turned=x.parentRotation&&dot(diff,diff)>1e-10f;V3 sc{1,1,1};bool scaled=y.kind==6&&dot(y.s-b.s,y.s-b.s)>1e-10f;if(scaled)sc={fabsf(b.s.x)>.0001f?y.s.x/b.s.x:1,fabsf(b.s.y)>.0001f?y.s.y/b.s.y:1,fabsf(b.s.z)>.0001f?y.s.z/b.s.z:1};if(!turned&&!scaled)x.p=x.p+y.p-b.p;else{M old=x.parentRotation?typeRot(y.kind,b.r):M::identity(),now=x.parentRotation?typeRot(y.kind,y.rot):M::identity();V3 d=transform(transposeRot(old),x.p-b.p);d={d.x*sc.x,d.y*sc.y,d.z*sc.z};x.p=y.p+transform(now,d);if(scaled)x.s={x.s.x*sc.x,x.s.y*sc.y,x.s.z*sc.z};if(turned)x.rot=typeEuler(x.kind,now*transposeRot(old)*typeRot(x.kind,x.rot));}}}done[i]=2;};for(int i=0;i<int(o.size());i++)visit(visit,i,0);}
inline float keyValue(const std::vector<J>&keys,const std::string&field,int comp,float t,bool ease,float def){float lt=0,lv=def,nt=0,nv=def;bool left=false,right=false;for(auto&k:keys){auto&v=k.get(field);if(v.a.size()!=3)continue;float kt=clamp(float(k.get("t").number()),0,600),kv=safeFloat(v.at(comp),def);if(kt<=t&&(!left||kt>=lt)){lt=kt;lv=kv;left=true;}if(kt>t&&(!right||kt<nt)){nt=kt;nv=kv;right=true;}}if(!right)return lv;if(!left){lt=0;lv=def;}float u=clamp((t-lt)/std::max(.0001f,nt-lt),0,1);if(ease)u=u*u*(3-2*u);return lv+(nv-lv)*u;}
inline float clipTime(const J&clip,float t){float dur=0;for(auto&k:clip.get("keys").a)dur=std::max(dur,clamp(float(k.get("t").number()),0,600));t*=clamp(float(clip.get("speed").number(1)),.05f,10);if(dur<=0)return 0;if(clip.get("loop").boolean()){if(clip.get("pingpong").boolean()){float x=fmodf(t,2*dur);return x>dur?2*dur-x:x;}return fmodf(t,dur);}return std::min(t,dur);}
inline TransformState keyPose(const J&clip,float t){auto&keys=clip.get("keys").a;float time=clipTime(clip,t);bool ease=clip.get("ease").boolean(true);auto val=[&](const std::string&k,float d){return V3{keyValue(keys,k,0,time,ease,d),keyValue(keys,k,1,time,ease,d),keyValue(keys,k,2,time,ease,d)};};return {val("p",0),val("r",0),val("s",1)};}
inline void stepKeyframes(std::vector<Obj>&objects,float prev,float now){if(std::none_of(objects.begin(),objects.end(),[](const Obj&o){return !o.raw.get("keyAnimAuto").str().empty();}))return;auto before=states(objects);bool any=false;for(auto&o:objects){auto name=o.raw.get("keyAnimAuto").str();if(name.empty())continue;const auto&clip=o.raw.get("keyAnims").get(name);if(clip.get("keys").a.empty())continue;auto a=keyPose(clip,prev),b=keyPose(clip,now);o.p=o.p+b.p-a.p;o.rot=o.rot+b.r-a.r;o.s={o.s.x*(fabsf(a.s.x)>.0001f?b.s.x/a.s.x:1),o.s.y*(fabsf(a.s.y)>.0001f?b.s.y/a.s.y:1),o.s.z*(fabsf(a.s.z)>.0001f?b.s.z/a.s.z:1)};any=true;}if(any)parentSync(objects,before);}
