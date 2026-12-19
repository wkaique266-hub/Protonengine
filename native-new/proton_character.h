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
// Grab strength is a force budget. Sliding may be possible even where
// lifting against gravity is not; the player slows to the object's pace.
inline float dragSpeed(const Obj&o,float strength,float maxSpeed){
 float net=strength/bodyMass(o)-9.81f*bodyFriction(o);
 return net<=0?0:std::min(maxSpeed,sqrtf(net*1.5f));
}
inline bool grabCandidate(const Obj&p,const Obj&o,float strength){
 return collides(p,o)&&o.physics=="dynamic"&&!playerBody(o)&&o.bodyMode!="characterbody"&&dragSpeed(o,strength,5)>0;
}
inline float grabRange(const Obj&p){return clamp(float(p.raw.get("grabRange").number(3.8)),1.5f,7);}
inline bool grabVisible(const std::vector<Obj>&objects,size_t player,size_t target,V3 origin,V3 point){
 V3 direction=point-origin;float dist=sqrtf(dot(direction,direction));if(dist<.001f)return true;direction=direction*(1.f/dist);
 const auto&p=objects[player];
 // Occluder must be in front of the target's own near surface.
 float limit=dist;rayBox(origin,direction,colliderShape(objects[target]).box,limit);
 for(size_t j=0;j<objects.size();j++)if(j!=player&&j!=target&&collides(p,objects[j])){float t=limit;if(rayBox(origin,direction,colliderShape(objects[j]).box,t)&&t<limit-.015f)return false;}
 return true;
}
inline int findGrabTarget(const std::vector<Obj>&objects,size_t player,V3 origin,V3 direction,float strength){
 const auto&p=objects[player];float range=grabRange(p);direction=unit(direction);
 // Direct ray has priority. A narrow aim-assist cone helps touchscreen
 // users reach the surface of nearby objects without selecting through walls.
 int best=-1;float distance=range;
 for(size_t i=0;i<objects.size();i++){if(i==player||!collides(p,objects[i]))continue;float t=distance;if(rayBox(origin,direction,colliderShape(objects[i]).box,t)){distance=t;best=int(i);}}
 if(best>=0&&grabCandidate(p,objects[best],strength))return best;
 int fallback=-1;float bestScore=1e9f;
 for(size_t i=0;i<objects.size();i++){if(i==player||!grabCandidate(p,objects[i],strength))continue;Box b=colliderShape(objects[i]).box;
  float t=clamp(dot(b.c-origin,direction),0,range);if(t<.12f)continue;V3 ray=origin+direction*t;
  V3 close{clamp(ray.x,b.c.x-b.h.x,b.c.x+b.h.x),clamp(ray.y,b.c.y-b.h.y,b.c.y+b.h.y),clamp(ray.z,b.c.z-b.h.z,b.c.z+b.h.z)};
  V3 d=close-ray,to=close-origin;float miss=sqrtf(dot(d,d)),dist=sqrtf(dot(to,to));if(dist>range||miss>.11f+.16f*t)continue;
  float score=miss*3+dist*.13f;if(score>=bestScore||!grabVisible(objects,player,i,origin,close))continue;fallback=int(i);bestScore=score;
 }return fallback;
}
struct GrabMotion{
 float distance=0,height=0,aimY=0,blockedTime=0;
 V3 releaseVelocity{};
 bool lifting=false,blocked=false;
};
inline float grabMinDistance(const Obj&p,const Collider&c){
 // Circumscribed horizontal radius keeps the grabbed object outside the
 // capsule through a full yaw turn, even for a long rectangular box.
 float r=c.kind==ColliderKind::Box?hypotf(c.box.h.x,c.box.h.z):c.radius;
 return characterCapsule(p).radius+r+.12f;
}
inline void beginGrab(GrabMotion&g,const Obj&p,const Obj&o,V3 aim){
 auto b=colliderShape(o);auto d=b.box.c-characterCapsule(p).c;g={};
 float minimum=grabMinDistance(p,b);
 g.distance=clamp(hypotf(d.x,d.z),minimum,std::max(minimum,grabRange(p)));
 g.height=d.y;g.aimY=aim.y;
}
inline void moveGrab(std::vector<Obj>&objects,size_t player,size_t target,GrabMotion&g,V3 aim,float dt,float maxSpeed,float strength){
 Obj&p=objects[player];Obj&o=objects[target];Collider c=colliderShape(o);auto cap=characterCapsule(p);
 if(!grabCandidate(p,o,strength))return;
 if(g.distance<=0)beginGrab(g,p,o,aim);
 float minimum=grabMinDistance(p,c),distance=std::max(minimum,g.distance);
 V3 rel=c.box.c-cap.c;
 float radius=hypotf(rel.x,rel.z),angle=radius>.0001f?atan2f(rel.x,rel.z):atan2f(aim.x,aim.z);
 float desired=hypotf(aim.x,aim.z)>.05f?atan2f(aim.x,aim.z):angle;
 float diff=atan2f(sinf(desired-angle),cosf(desired-angle));
 float v=dragSpeed(o,strength,maxSpeed*1.4f+.6f);
 // Finite angular step follows the arc around the player instead of trying
 // to cut through its capsule when yaw changes by 90 or 180 degrees.
 float turn=clamp(diff,-v*dt/std::max(.2f,radius),v*dt/std::max(.2f,radius));
 float targetRadius=radius+clamp(distance-radius,-v*dt,v*dt);
 V3 targetPos=cap.c+V3{sinf(angle+turn)*targetRadius,0,cosf(angle+turn)*targetRadius};
 V3 d=targetPos-c.box.c;float len=hypotf(d.x,d.z);if(len>v*dt&&len>0){d.x*=v*dt/len;d.z*=v*dt/len;}
 // Light objects can be raised/lowered by the change in camera elevation.
 // Heavy objects stay on their support and slide with both feet on the ground.
 float liftAccel=strength/bodyMass(o)-9.81f;
 float targetY=cap.c.y+g.height+(aim.y-g.aimY)*distance;
 float liftSpeed=liftAccel>0?std::min(3.5f,sqrtf(liftAccel*1.4f)):0;
 g.lifting=liftSpeed>0&&fabsf(aim.y-g.aimY)>.055f;
 V3 requested{d.x,0,d.z},actual{};
 if(liftSpeed>0)requested.y=clamp(targetY-c.box.c.y,-liftSpeed*dt,liftSpeed*dt);
 // Axis sweeps include the player and every compatible solid. Process
 // larger horizontal delta first to reduce corner snagging and floor sliding.
 int first=fabsf(requested.x)>fabsf(requested.z)?0:2;
 for(int a:{1,first,2-first}){
  float delta=axis(requested,a);if(fabsf(delta)<1e-8f)continue;
  delta=colliderSweep(colliderShape(o),colliderShape(p),a,delta);
  axisRef(actual,a)=movePushBox(objects,target,player,a,delta);
 }
 float wanted=hypotf(hypotf(requested.x,requested.z),std::max(0.f,requested.y));float moved=hypotf(hypotf(actual.x,actual.z),std::max(0.f,actual.y));
 g.blocked=wanted>.0001f&&moved<wanted*.3f;g.blockedTime=g.blocked?g.blockedTime+dt:std::max(0.f,g.blockedTime-3*dt);
 V3 velocity=actual*(1.f/dt);g.releaseVelocity=g.releaseVelocity*.72f+velocity*.28f;
 // The free solver has already applied gravity this tick. Prevent double
 // horizontal integration; preserve falling velocity when not being lifted.
 o.vel.x=o.vel.z=0;if(liftSpeed>0&&fabsf(actual.y)>1e-6f)o.vel.y=0;
}
// Persistent controller state (runtime only; Stop restores the edited scene).
struct CharacterMotion{
 bool initialized=false,grounded=false,wantsCrouch=false,crouched=false,wantsSprint=false,sprinting=false;
 float standingHeight=0,jumpBuffer=0,coyote=0,bobPhase=0,bobOffset=0,fovBoost=0;
 V3 spawn{};
};
inline float walkSpeed(const Obj&o){return clamp(float(o.raw.get("playerSpeed").number(3.2)),.1f,20);}
inline float jumpHeight(const Obj&o){return clamp(float(o.raw.get("playerJumpHeight").number(1.2)),.15f,5);}
inline float sprintSpeed(const Obj&o){return clamp(float(o.raw.get("playerSprintSpeed").number(5.8)),.1f,20);}
inline float crouchSpeed(const Obj&o){return clamp(float(o.raw.get("playerCrouchSpeed").number(1.55)),.1f,10);}
inline float stepHeight(const Obj&o){return clamp(float(o.raw.get("playerStepHeight").number(.28)),0,.5f);}
inline float cameraBob(const Obj&o){return clamp(float(o.raw.get("playerCameraBob").number(0)),0,.08f);}
inline float moveToward(float from,float to,float amount){return from+clamp(to-from,-amount,amount);}
inline Collider capsuleCollider(Capsule c){return {ColliderKind::Round,{c.c,{c.radius,c.segment+c.radius,c.radius}},c.radius,c.segment};}
inline float characterSweep(const std::vector<Obj>&objects,size_t player,Collider shape,int a,float delta,int*hit=nullptr){
 const Obj&p=objects[player];float allowed=delta;if(hit)*hit=-1;
 for(size_t i=0;i<objects.size();i++){if(i==player||!collides(p,objects[i])||objects[i].raw.get("nativeTerrain").boolean(false))continue;
  float v=colliderSweep(shape,colliderShape(objects[i]),a,allowed);if(fabsf(v)<fabsf(allowed)-1e-8f){allowed=v;if(hit)*hit=int(i);}
 }return allowed;
}
inline bool supported(const std::vector<Obj>&objects,size_t player,float ground){
 const Obj&p=objects[player];if(p.vel.y>.05f)return false;auto cap=characterCapsule(p);float foot=cap.c.y-cap.segment-cap.radius;
 if(std::isfinite(ground)&&foot>=ground-.06f&&foot<=ground+.045f)return true;
 return characterSweep(objects,player,capsuleCollider(cap),1,-.045f)>-.04499f;
}
inline void initCharacter(Obj&p,CharacterMotion&m){
 m={};auto c=characterCapsule(p);m.standingHeight=2*(c.segment+c.radius);m.spawn=p.p;m.initialized=true;
 if(!p.customCollider){p.customCollider=true;p.colSize={2*c.radius,m.standingHeight,2*c.radius};}
}
// Resize the capsule about its feet. Increasing height sweeps its upper
// hemisphere through the ceiling first; release beneath a table is safe.
inline float resizeCharacter(std::vector<Obj>&objects,size_t player,CharacterMotion&m,float dt){
 auto&p=objects[player];auto c=characterCapsule(p);float height=2*(c.segment+c.radius),low=std::min(m.standingHeight,std::max(2*c.radius+.05f,m.standingHeight*.61f));
 float desired=m.wantsCrouch?low:m.standingHeight;
 float change=clamp(desired-height,-4.5f*dt,4.5f*dt);
 if(change>0){Capsule top{c.c+V3{0,c.segment,0},c.radius,0};change=characterSweep(objects,player,capsuleCollider(top),1,change);}
 if(fabsf(change)>1e-7f){p.colSize.y=height+change;p.p.y+=change*.5f;}
 m.crouched=height+change<m.standingHeight-.015f;return change;
}
// Attempt a small step only on ground, onto a static obstacle. All three
// legs (up, across, down) are swept; reject if no landing or head clearance.
inline bool tryCharacterStep(std::vector<Obj>&objects,size_t player,int axisNumber,float delta,float blocked,float maxHeight){
 if(maxHeight<.02f||fabsf(delta)<1e-6f)return false;auto&p=objects[player];auto cap=capsuleCollider(characterCapsule(p));
 float up=characterSweep(objects,player,cap,1,maxHeight);
 if(up<maxHeight-.0001f)return false;cap.box.c.y+=up;
 float across=characterSweep(objects,player,cap,axisNumber,delta);
 if(fabsf(across)<fabsf(delta)-.0001f||fabsf(across)<=fabsf(blocked)+.0005f)return false;axisRef(cap.box.c,axisNumber)+=across;
 float drop=characterSweep(objects,player,cap,1,-up-.035f);
 if(drop<=-up-.034f||up+drop<-.001f)return false;
 p.p.y+=up+drop;axisRef(p.p,axisNumber)+=across;p.vel.y=0;return true;
}
inline void stepCharacter(std::vector<Obj>&objects,size_t player,V3 input,float dt,float groundHint,int grabbed=-1,V3 forward={},GrabMotion*carry=nullptr,CharacterMotion*motion=nullptr){
 Obj&p=objects[player];float speed=walkSpeed(p),strength=clamp(float(p.raw.get("pushForce").number(240)),0,5000);
 float n=hypotf(input.x,input.z);if(n>1)input=input*(1/n);
 bool holding=grabbed>=0&&grabbed<int(objects.size())&&size_t(grabbed)!=player&&grabCandidate(p,objects[grabbed],strength);
 if(motion){
  auto&m=*motion;if(!m.initialized)initCharacter(p,m);resizeCharacter(objects,player,m,dt);
  m.grounded=supported(objects,player,groundHint);
  m.coyote=m.grounded?.10f:std::max(0.f,m.coyote-dt);
  if(m.jumpBuffer>0&&m.coyote>0&&!m.crouched){p.vel.y=sqrtf(2*9.81f*jumpHeight(p));m.jumpBuffer=0;m.coyote=0;m.grounded=false;}
  else m.jumpBuffer=std::max(0.f,m.jumpBuffer-dt);
  m.sprinting=m.wantsSprint&&!m.crouched&&!holding&&n>.15f;
  speed=m.crouched?crouchSpeed(p):m.sprinting?sprintSpeed(p):walkSpeed(p);
  if(holding){float v=dragSpeed(objects[grabbed],strength,speed*1.4f+.6f);speed*=clamp(v*.80f/speed,.04f,1);}
  // Ground has quick acceleration/braking; air allows limited steering,
  // keeping horizontal momentum when no direction is held.
  float accel=(m.grounded?40.f:10.f)*dt;
  if(m.grounded||n>.025f){p.vel.x=moveToward(p.vel.x,input.x*speed,accel);p.vel.z=moveToward(p.vel.z,input.z*speed,accel);}
 }else{
  p.vel.x=input.x*speed;p.vel.z=input.z*speed;
  if(holding){float v=dragSpeed(objects[grabbed],strength,speed*1.4f+.6f);float scale=clamp(v*.80f/speed,.04f,1);p.vel.x*=scale;p.vel.z*=scale;}
 }
 p.vel.y=std::max(-45.f,p.vel.y-9.81f*dt);
 for(int a:{1,0,2}){
  float delta=axis(p.vel,a)*dt,allowed=delta;if(fabsf(delta)<1e-8f)continue;int hit=-1;Capsule cap=characterCapsule(p);
  allowed=characterSweep(objects,player,capsuleCollider(cap),a,delta,&hit);
  if(a!=1&&hit>=0&&objects[hit].physics=="dynamic"&&!playerBody(objects[hit])){
   auto&o=objects[hit];float v=holding&&hit==grabbed?dragSpeed(o,strength,speed):pushSpeed(o,strength,speed);
   float request=clamp(delta-allowed,-v*dt,v*dt);
   float moved=movePushBox(objects,size_t(hit),player,a,request);
   if(fabsf(moved)>1e-7f){axisRef(o.vel,a)=moved/dt*.35f;allowed=delta;for(size_t i=0;i<objects.size();i++)if(i!=player&&collides(p,objects[i])&&!objects[i].raw.get("nativeTerrain").boolean(false))allowed=colliderSweep({ColliderKind::Round,{cap.c,{cap.radius,cap.segment+cap.radius,cap.radius}},cap.radius,cap.segment},colliderShape(objects[i]),a,allowed);}
  }
  if(a!=1&&hit>=0&&motion&&motion->grounded&&!holding&&objects[hit].physics!="dynamic"&&fabsf(delta-allowed)>1e-6f&&tryCharacterStep(objects,player,a,delta,allowed,stepHeight(p)*(motion->crouched?.55f:1.f)))continue;
  axisRef(p.p,a)+=allowed;if(fabsf(delta-allowed)>1e-6f){if(a==1&&delta<0&&motion)motion->grounded=true;axisRef(p.vel,a)=0;}
 }
 if(std::isfinite(groundHint)&&p.vel.y<=0){Capsule cap=characterCapsule(p);float foot=cap.c.y-cap.segment-cap.radius;if(foot<groundHint&&groundHint-foot<1.f){p.p.y+=groundHint-foot;p.vel.y=0;if(motion)motion->grounded=true;}}
 if(motion){motion->grounded=supported(objects,player,groundHint);if(motion->grounded)motion->coyote=.10f;}
 if(holding){GrabMotion temporary;if(!carry){beginGrab(temporary,p,objects[grabbed],forward);temporary.distance=grabMinDistance(p,colliderShape(objects[grabbed]));carry=&temporary;}moveGrab(objects,player,size_t(grabbed),*carry,forward,dt,speed,strength);}

}
