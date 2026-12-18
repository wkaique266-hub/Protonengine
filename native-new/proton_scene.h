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
inline Box bounds(const Obj&o){V3 local=o.kind==11?o.half:V3{.5f,o.kind==2?.015f:o.kind==4?1.f:.5f,.5f};V3 h{fabsf(o.s.x)*local.x,fabsf(o.s.y)*local.y,fabsf(o.s.z)*local.z},off{o.center.x*o.s.x,o.center.y*o.s.y,o.center.z*o.s.z};if(o.customCollider){h=o.colSize*.5f;off=o.colOff;}M r=rotate(o.rot);V3 ext{fabsf(r.m[0])*h.x+fabsf(r.m[4])*h.y+fabsf(r.m[8])*h.z,fabsf(r.m[1])*h.x+fabsf(r.m[5])*h.y+fabsf(r.m[9])*h.z,fabsf(r.m[2])*h.x+fabsf(r.m[6])*h.y+fabsf(r.m[10])*h.z};return {o.p+transform(r,off),ext};}
inline bool physical(const Obj&o){return o.visible&&(o.kind<=5||o.kind==11||o.kind==15);}
inline void stepPhysics(std::vector<Obj>&objects,float dt){std::vector<Box> bb;bb.reserve(objects.size());for(auto&o:objects)bb.push_back(bounds(o));for(size_t i=0;i<objects.size();i++){auto&o=objects[i];if(!physical(o)||o.physics!="dynamic")continue;o.vel.y-=9.81f*dt;for(int a=0;a<3;a++){float delta=axis(o.vel,a)*dt,allowed=delta;Box b=bb[i];if(o.collision!="none"&&fabsf(delta)>1e-8)for(size_t k=0;k<objects.size();k++){if(i==k)continue;auto&q=objects[k];if(!physical(q)||q.physics=="none"||q.collision=="none"||!(o.mask&(1<<q.layer))||!(q.mask&(1<<o.layer)))continue;const Box&c=bb[k];bool overlap=true;for(int j=0;j<3;j++)if(j!=a&&fabsf(axis(b.c,j)-axis(c.c,j))>=axis(b.h,j)+axis(c.h,j)-.00001f)overlap=false;if(!overlap)continue;float d=axis(c.c,a)-axis(b.c,a),range=axis(c.h,a)+axis(b.h,a);if(delta>0&&d>=0){float gap=d-range;if(gap<allowed)allowed=std::max(0.f,gap);}if(delta<0&&d<=0){float gap=d+range;if(gap>allowed)allowed=std::min(0.f,gap);}}
 axisRef(o.p,a)+=allowed;axisRef(bb[i].c,a)+=allowed;if(fabsf(allowed-delta)>1e-6){float&v=axisRef(o.vel,a);float rest=o.bodyMode=="characterbody"?0:o.restitution;v=fabsf(v)<.8f?0:-v*rest;}}
 if(o.p.y<-10000||!std::isfinite(o.p.y)){o.p.y=-10000;o.vel={};}
 }}
