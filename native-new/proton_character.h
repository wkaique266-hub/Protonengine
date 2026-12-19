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
inline float movePushBox(std::vector<Obj>&objects,size_t object,size_t player,int a,float delta){
 auto&o=objects[object];Box b=bounds(o);float allowed=delta;
 for(size_t i=0;i<objects.size();i++){
  if(i==object||i==player||!collides(o,objects[i]))continue;
  allowed=boxSweep(b,bounds(objects[i]),a,allowed);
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
 for(size_t i=0;i<objects.size();i++){if(i==player||!collides(objects[player],objects[i]))continue;float t=distance;if(rayBox(origin,direction,bounds(objects[i]),t)){distance=t;best=int(i);}}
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
   Box b=bounds(o);float extent=fabsf(forward.x)*b.h.x+fabsf(forward.z)*b.h.z;V3 target=p.p+forward*(characterCapsule(p).radius+extent+.22f);
   V3 d=target-b.c;float v=pushSpeed(o,strength,speed);
   if(hypotf(d.x,d.z)<3.2f&&v>0){for(int a:{0,2}){float delta=clamp(axis(d,a),-v*dt,v*dt);auto cap=characterCapsule(p); // do not pull an object through the controller
     delta=boxSweep(bounds(o),{cap.c,{cap.radius,cap.segment+cap.radius,cap.radius}},a,delta);
     float moved=movePushBox(objects,size_t(grabbed),player,a,delta);axisRef(o.vel,a)=0;(void)moved;}}
  }
 }
 for(int a:{1,0,2}){
  float delta=axis(p.vel,a)*dt,allowed=delta;if(fabsf(delta)<1e-8f)continue;int hit=-1;Capsule cap=characterCapsule(p);
  for(size_t i=0;i<objects.size();i++){if(i==player||!collides(p,objects[i])||objects[i].raw.get("nativeTerrain").boolean(false))continue;float v=capsuleSweep(cap,bounds(objects[i]),a,allowed);if(fabsf(v)<fabsf(allowed)-1e-8f){allowed=v;hit=int(i);}}
  if(a!=1&&hit>=0&&objects[hit].physics=="dynamic"&&!playerBody(objects[hit])){
   auto&o=objects[hit];float v=pushSpeed(o,strength,speed);
   float request=clamp(delta-allowed,-v*dt,v*dt);
   float moved=movePushBox(objects,size_t(hit),player,a,request);
   if(fabsf(moved)>1e-7f){axisRef(o.vel,a)=moved/dt*.35f;allowed=delta;for(size_t i=0;i<objects.size();i++)if(i!=player&&collides(p,objects[i])&&!objects[i].raw.get("nativeTerrain").boolean(false))allowed=capsuleSweep(cap,bounds(objects[i]),a,allowed);}
  }
  axisRef(p.p,a)+=allowed;if(fabsf(delta-allowed)>1e-6f)axisRef(p.vel,a)=0;
 }
 if(std::isfinite(groundHint)&&p.vel.y<=0){Capsule cap=characterCapsule(p);float foot=cap.c.y-cap.segment-cap.radius;if(foot<groundHint&&groundHint-foot<1.f){p.p.y+=groundHint-foot;p.vel.y=0;}}
}
