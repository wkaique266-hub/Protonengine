// Upright capsule against conservative scene boxes. Continuous axis sweeps at
// the engine's fixed timestep; rounded ends and corners, no camera teleport.
inline bool playerBody(const Obj&o){return o.kind==4&&o.raw.get("nativePlayer").boolean(false);}
inline float bodyMass(const Obj&o){return clamp(float(o.raw.get("mass").number(1)),.05f,100000.f);}
inline float bodyFriction(const Obj&o){return clamp(float(o.raw.get("friction").number(.45)),0,2);}
inline bool collides(const Obj&a,const Obj&b){return physical(b)&&b.collision!="none"&&(a.mask&(1<<b.layer))&&(b.mask&(1<<a.layer));}
struct Capsule{V3 c;float radius,segment;};
inline Capsule characterCapsule(const Obj&o){
 float r=o.customCollider?std::min(o.colSize.x,o.colSize.z)*.5f:std::min(fabsf(o.s.x),fabsf(o.s.z))*.5f;
 float h=o.customCollider?o.colSize.y*.5f:fabsf(o.s.y);
 r=clamp(r,.08f,4);h=clamp(h,r,8);return {o.p+(o.customCollider?transform(rotate({0,o.rot.y,0}),o.colOff):V3{}),r,h-r};
}
// Returns the motion up to the rounded configuration-space boundary on one axis.
inline float capsuleSweep(Capsule p,const Box&b,int a,float delta){
 if(fabsf(delta)<1e-8f)return delta;
 V3 d=b.c-p.c;float sq=0;
 for(int j=0;j<3;j++)if(j!=a){float off=std::max(0.f,fabsf(axis(d,j))-axis(b.h,j)-(j==1?p.segment:0));sq+=off*off;}
 float rr=p.radius*p.radius;
 // A tangent to the support floor must not block lateral travel.
 if(sq>=rr-1e-6f)return delta;
 float extent=axis(b.h,a)+(a==1?p.segment:0)+sqrtf(std::max(0.f,rr-sq));
 float center=axis(d,a);
 if(delta>0&&center>=0)return std::min(delta,std::max(0.f,center-extent));
 if(delta<0&&center<=0)return std::max(delta,std::min(0.f,center+extent));
 return delta;
}
inline float boxSweep(const Box&p,const Box&b,int a,float delta){
 if(fabsf(delta)<1e-8f)return delta;
 for(int j=0;j<3;j++)if(j!=a&&fabsf(axis(p.c,j)-axis(b.c,j))>=axis(p.h,j)+axis(b.h,j)-.00002f)return delta;
 float d=axis(b.c,a)-axis(p.c,a),r=axis(p.h,a)+axis(b.h,a);
 if(delta>0&&d>=0)return std::min(delta,std::max(0.f,d-r));
 if(delta<0&&d<=0)return std::max(delta,std::min(0.f,d+r));
 return delta;
}
// Collider types are independent of the render mesh. Auto selects round
// primitives; custom boxes use their rotated conservative AABB. Round shapes
// remain upright, even if their render transform rotates.
enum class ColliderKind{Box,Round,Cylinder};
struct Collider{ColliderKind kind=ColliderKind::Box;Box box{};float radius=0,segment=0;};
inline Collider colliderShape(const Obj&o){
 Box b=bounds(o);auto mode=o.collision;
 bool player=playerBody(o);
 if(player){auto p=characterCapsule(o);return {ColliderKind::Round,{p.c,{p.radius,p.radius+p.segment,p.radius}},p.radius,p.segment};}
 float sx=o.customCollider?o.colSize.x*.5f:fabsf(o.s.x)*.5f,sy=o.customCollider?o.colSize.y*.5f:fabsf(o.s.y)*(o.kind==4?1.f:.5f),sz=o.customCollider?o.colSize.z*.5f:fabsf(o.s.z)*.5f;
 if(!o.customCollider&&o.kind==11){sx=fabsf(o.s.x*o.half.x);sy=fabsf(o.s.y*o.half.y);sz=fabsf(o.s.z*o.half.z);}
 float r=std::max({.01f,sx,sz});
 if(mode=="sphere"||(mode=="auto"&&o.kind==1)){r=std::max(r,sy);return {ColliderKind::Round,{b.c,{r,r,r}},r,0};}
 if(mode=="capsule"||(mode=="auto"&&o.kind==4)){float h=std::max(r,sy);return {ColliderKind::Round,{b.c,{r,h,r}},r,h-r};}
 if(mode=="cylinder"||(mode=="auto"&&o.kind==5)){float h=std::max(.01f,sy);return {ColliderKind::Cylinder,{b.c,{r,h,r}},r,h};}
 return {ColliderKind::Box,b,0,0};
}
inline float clipInterval(float center,float extent,float delta){
 if(delta>0&&center>=0)return std::min(delta,std::max(0.f,center-extent));
 if(delta<0&&center<=0)return std::max(delta,std::min(0.f,center+extent));
 return delta;
}
inline float colliderSweep(const Collider&p,const Collider&q,int a,float delta){
 if(fabsf(delta)<1e-8f)return delta;
 auto pk=p.kind,qk=q.kind;V3 d=q.box.c-p.box.c;float center=axis(d,a);
 if(pk==ColliderKind::Box&&qk==ColliderKind::Box)return boxSweep(p.box,q.box,a,delta);
 if(pk==ColliderKind::Round&&qk==ColliderKind::Box)return capsuleSweep({p.box.c,p.radius,p.segment},q.box,a,delta);
 if(pk==ColliderKind::Box&&qk==ColliderKind::Round)return -capsuleSweep({q.box.c,q.radius,q.segment},p.box,a,-delta);
 if(pk==ColliderKind::Round&&qk==ColliderKind::Round){
  float r=p.radius+q.radius,seg=p.segment+q.segment,sq=0;
  for(int j=0;j<3;j++)if(j!=a){float off=std::max(0.f,fabsf(axis(d,j))-(j==1?seg:0));sq+=off*off;}
  if(sq>=r*r-1e-6f)return delta;
  return clipInterval(center,(a==1?seg:0)+sqrtf(std::max(0.f,r*r-sq)),delta);
 }
 if(pk==ColliderKind::Box&&qk==ColliderKind::Cylinder)return -colliderSweep(q,p,a,-delta);
 if(pk==ColliderKind::Cylinder&&qk==ColliderKind::Box){
  if(a==1){float x=std::max(0.f,fabsf(d.x)-q.box.h.x),z=std::max(0.f,fabsf(d.z)-q.box.h.z);if(x*x+z*z>=p.radius*p.radius-1e-6f)return delta;return clipInterval(center,p.segment+q.box.h.y,delta);}
  if(fabsf(d.y)>=p.segment+q.box.h.y-1e-5f)return delta;
  int j=a==0?2:0;float off=std::max(0.f,fabsf(axis(d,j))-axis(q.box.h,j));if(off*off>=p.radius*p.radius-1e-6f)return delta;
  return clipInterval(center,axis(q.box.h,a)+sqrtf(std::max(0.f,p.radius*p.radius-off*off)),delta);
 }
 if(pk==ColliderKind::Cylinder&&qk==ColliderKind::Cylinder){
  float r=p.radius+q.radius,h=p.segment+q.segment;
  if(a==1){if(d.x*d.x+d.z*d.z>=r*r-1e-6f)return delta;return clipInterval(center,h,delta);}
  if(fabsf(d.y)>=h-1e-5f)return delta;float off=axis(d,a==0?2:0);if(off*off>=r*r-1e-6f)return delta;
  return clipInterval(center,sqrtf(std::max(0.f,r*r-off*off)),delta);
 }
 if(pk==ColliderKind::Cylinder&&qk==ColliderKind::Round)return -colliderSweep(q,p,a,-delta);
 // Rounded capsule vs upright cylinder: disk and rounded axial caps.
 if(a==1){float off=std::max(0.f,hypotf(d.x,d.z)-q.radius);if(off*off>=p.radius*p.radius-1e-6f)return delta;return clipInterval(center,p.segment+q.segment+sqrtf(std::max(0.f,p.radius*p.radius-off*off)),delta);}
 float off=std::max(0.f,fabsf(d.y)-p.segment-q.segment);if(off*off>=p.radius*p.radius-1e-6f)return delta;
 float r=q.radius+sqrtf(std::max(0.f,p.radius*p.radius-off*off)),lateral=axis(d,a==0?2:0);if(lateral*lateral>=r*r-1e-6f)return delta;
 return clipInterval(center,sqrtf(std::max(0.f,r*r-lateral*lateral)),delta);
}
inline V3 contactNormal(const Collider&p,const Collider&q,int a,float delta){
 V3 fallback{};axisRef(fallback,a)=delta>0?-1.f:1.f;V3 d=p.box.c-q.box.c,n{};
 if(p.kind==ColliderKind::Round&&q.kind==ColliderKind::Round){n={d.x,std::copysign(std::max(0.f,fabsf(d.y)-p.segment-q.segment),d.y),d.z};}
 else if(p.kind==ColliderKind::Round&&q.kind==ColliderKind::Box){n={std::copysign(std::max(0.f,fabsf(d.x)-q.box.h.x),d.x),std::copysign(std::max(0.f,fabsf(d.y)-p.segment-q.box.h.y),d.y),std::copysign(std::max(0.f,fabsf(d.z)-q.box.h.z),d.z)};}
 else if(p.kind==ColliderKind::Box&&q.kind==ColliderKind::Round)return contactNormal(q,p,a,-delta)*-1.f;
 else return fallback;
 return dot(n,n)>1e-8f&&dot(n,fallback)>0?unit(n):fallback;
}
inline const char* colliderLabel(const Obj&o){if(o.collision=="none")return "Sem colisão";if(playerBody(o))return "Cápsula física";if(o.collision=="mesh")return "Malha (caixa aprox.)";auto c=colliderShape(o);return c.kind==ColliderKind::Round?(c.segment>0?"Cápsula":"Esfera"):c.kind==ColliderKind::Cylinder?"Cilindro":o.collision=="auto"?"Auto · Caixa":"Caixa";}
inline float movePushBox(std::vector<Obj>&objects,size_t object,size_t player,int a,float delta){
 auto&o=objects[object];auto b=colliderShape(o);float allowed=delta;
 for(size_t i=0;i<objects.size();i++){
  if(i==object||i==player||!collides(o,objects[i]))continue;
  allowed=colliderSweep(b,colliderShape(objects[i]),a,allowed);
 }
 axisRef(o.p,a)+=allowed;return allowed;
}
inline float pushSpeed(const Obj&o,float strength,float maxSpeed){
 float m=bodyMass(o);
 // Approximate normal load and sliding resistance; speed falls with mass.
 float net=strength-m*9.81f*bodyFriction(o);
 return net<=0?0:std::min(maxSpeed,net/(m*6.f));
}
inline bool rayBox(V3 origin,V3 direction,const Box&b,float&distance){
 float rayNear=0,rayFar=distance;
 for(int a=0;a<3;a++){float p=axis(origin,a),d=axis(direction,a),lo=axis(b.c,a)-axis(b.h,a),hi=axis(b.c,a)+axis(b.h,a);
  if(fabsf(d)<1e-6f){if(p<lo||p>hi)return false;continue;}float x=(lo-p)/d,y=(hi-p)/d;if(x>y)std::swap(x,y);rayNear=std::max(rayNear,x);rayFar=std::min(rayFar,y);if(rayFar<rayNear)return false;}
 distance=rayNear;return true;
}
inline int findGrabTarget(const std::vector<Obj>&objects,size_t player,V3 origin,V3 direction,float strength){
 int best=-1;float distance=2.6f;
 for(size_t i=0;i<objects.size();i++){if(i==player||!collides(objects[player],objects[i]))continue;float t=distance;if(rayBox(origin,direction,colliderShape(objects[i]).box,t)){distance=t;best=int(i);}}
 if(best<0||objects[best].physics!="dynamic"||playerBody(objects[best])||pushSpeed(objects[best],strength,3.2f)<=0)return -1;
 return best;
}
inline void stepCharacter(std::vector<Obj>&objects,size_t player,V3 input,float dt,float groundHint,int grabbed=-1,V3 forward={}){
 Obj&p=objects[player];float speed=clamp(float(p.raw.get("playerSpeed").number(3.2)),.1f,20),strength=clamp(float(p.raw.get("pushForce").number(240)),0,5000);
 float n=hypotf(input.x,input.z);if(n>1)input=input*(1/n);
 // Keep motion bounded and independent of frame rate. Ground support is solved on Y.
 p.vel.x=input.x*speed;p.vel.z=input.z*speed;p.vel.y=std::max(-45.f,p.vel.y-9.81f*dt);
 if(grabbed>=0&&grabbed<int(objects.size())&&size_t(grabbed)!=player){
  Obj&o=objects[grabbed];if(o.physics=="dynamic"&&collides(p,o)&&!playerBody(o)){
   Box b=colliderShape(o).box;float extent=fabsf(forward.x)*b.h.x+fabsf(forward.z)*b.h.z;V3 target=p.p+forward*(characterCapsule(p).radius+extent+.22f);
   V3 d=target-b.c;float v=pushSpeed(o,strength,speed);
   if(hypotf(d.x,d.z)<3.2f&&v>0){for(int a:{0,2}){float delta=clamp(axis(d,a),-v*dt,v*dt);auto cap=characterCapsule(p); // do not pull an object through the controller
     delta=colliderSweep(colliderShape(o),colliderShape(p),a,delta);
     float moved=movePushBox(objects,size_t(grabbed),player,a,delta);axisRef(o.vel,a)=0;(void)moved;}}
  }
 }
 for(int a:{1,0,2}){
  float delta=axis(p.vel,a)*dt,allowed=delta;if(fabsf(delta)<1e-8f)continue;int hit=-1;Capsule cap=characterCapsule(p);
  for(size_t i=0;i<objects.size();i++){if(i==player||!collides(p,objects[i])||objects[i].raw.get("nativeTerrain").boolean(false))continue;float v=colliderSweep({ColliderKind::Round,{cap.c,{cap.radius,cap.segment+cap.radius,cap.radius}},cap.radius,cap.segment},colliderShape(objects[i]),a,allowed);if(fabsf(v)<fabsf(allowed)-1e-8f){allowed=v;hit=int(i);}}
  if(a!=1&&hit>=0&&objects[hit].physics=="dynamic"&&!playerBody(objects[hit])){
   auto&o=objects[hit];float v=pushSpeed(o,strength,speed);
   float request=clamp(delta-allowed,-v*dt,v*dt);
   float moved=movePushBox(objects,size_t(hit),player,a,request);
   if(fabsf(moved)>1e-7f){axisRef(o.vel,a)=moved/dt*.35f;allowed=delta;for(size_t i=0;i<objects.size();i++)if(i!=player&&collides(p,objects[i])&&!objects[i].raw.get("nativeTerrain").boolean(false))allowed=colliderSweep({ColliderKind::Round,{cap.c,{cap.radius,cap.segment+cap.radius,cap.radius}},cap.radius,cap.segment},colliderShape(objects[i]),a,allowed);}
  }
  axisRef(p.p,a)+=allowed;if(fabsf(delta-allowed)>1e-6f)axisRef(p.vel,a)=0;
 }
 if(std::isfinite(groundHint)&&p.vel.y<=0){Capsule cap=characterCapsule(p);float foot=cap.c.y-cap.segment-cap.radius;if(foot<groundHint&&groundHint-foot<1.f){p.p.y+=groundHint-foot;p.vel.y=0;}}
}
