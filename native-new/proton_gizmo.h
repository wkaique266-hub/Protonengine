// Screen-sized, world-axis manipulation handles. Hit testing uses the same
// projected geometry as drawing; no fixed world-length tips or camera drift.
 struct HandleSegment{float ax,ay,bx,by;int axis;float worldStep;};
 std::vector<HandleSegment> handleSegments;
 V3 gizmoBasis[3]={{1,0,0},{0,1,0},{0,0,1}};
 float gizmoPixels=1,gizmoWorld=1,gizmoTX=0,gizmoTY=0,gizmoFactor=0,panX=0,panY=0;bool pinching=false;
 float gizmoOriginX=0,gizmoOriginY=0;
 bool projected(V3 p,float&x,float&y){return screen(p,x,y)&&std::isfinite(x)&&std::isfinite(y);}
 bool makeGizmo(bool draw){
  handleSegments.clear();auto*o=sel();if(!o||!o->visible||playing||!showGizmo||view.w<D(40)||view.h<D(40))return false;
  V3 origin=o->p;float ox,oy;if(!projected(origin,ox,oy)||!view.inside(ox,oy))return false;gizmoOriginX=ox;gizmoOriginY=oy;
  M m=vp();float depth=m.m[3]*origin.x+m.m[7]*origin.y+m.m[11]*origin.z+m.m[15];gizmoPixels=std::max(D(26),std::min(D(66),std::min(view.w,view.h)*.27f));gizmoWorld=clamp(gizmoPixels*2*depth*tanf(48*PI/360)/view.h,.035f,500.f);
  for(int i=0;i<3;i++){V3 a{i==0?1.f:0.f,i==1?1.f:0.f,i==2?1.f:0.f};gizmoBasis[i]=mode==2?unit(transform(typeRot(o->kind,o->rot),a)):a;}
  C cl[3]={rgb(0xf45a55),rgb(0x64df7a),rgb(0x559eff)};C outline{.07f,.07f,.08f,.85f};
  auto segment=[&](float ax,float ay,float bx,float by,int i,float step){if(!std::isfinite(ax)||!std::isfinite(bx)||hypotf(bx-ax,by-ay)<.35f)return;handleSegments.push_back({ax,ay,bx,by,i,step});if(draw){g.line(ax,ay,bx,by,outline,D(4.7f));g.line(ax,ay,bx,by,gizmoAxis==i?rgb(0xffe08a):cl[i],D(2.5f));}};
  if(mode==1){
   for(int i=0;i<3;i++){V3 v=gizmoBasis[(i+1)%3],z=gizmoBasis[(i+2)%3];float px=0,py=0;bool prev=false;for(int j=0;j<=64;j++){float a=j*2*PI/64;V3 p=origin+(v*cosf(a)+z*sinf(a))*gizmoWorld;float x,y;bool ok=projected(p,x,y);if(ok&&prev)segment(px,py,x,y,i,2*PI/64);prev=ok;px=x;py=y;}}
   if(draw){g.circle(ox,oy,D(3.5f),WHITE);g.circle(ox,oy,gizmoPixels*1.12f,{.9f,.9f,.9f,.25f},false);}
  }else{
   // Far handles first; the small uniform-scale / free-move center stays accessible.
   for(int i=0;i<3;i++){float x,y;if(!projected(origin+gizmoBasis[i]*gizmoWorld,x,y))continue;float len=hypotf(x-ox,y-oy);if(len<D(5))continue;float ux=(x-ox)/len,uy=(y-oy)/len;float head=std::min(D(12),len*.32f);
    segment(ox+ux*D(5),oy+uy*D(5),x-ux*head*.6f,y-uy*head*.6f,i,gizmoWorld);
    handleSegments.push_back({x-ux*head,y-uy*head,x,y,i,gizmoWorld});
    if(draw){C c=gizmoAxis==i?rgb(0xffe08a):cl[i];if(mode==0){float bx=x-ux*head,by=y-uy*head;float hw=head*.55f;g.tri(x,y,bx-uy*hw,by+ux*hw,bx+uy*hw,by-ux*hw,outline);g.tri(x-ux*D(1),y-uy*D(1),bx-uy*(hw-D(1)),by+ux*(hw-D(1)),bx+uy*(hw-D(1)),by-ux*(hw-D(1)),c);}else{float r=D(5);g.rect({x-r-1,y-r-1,2*r+2,2*r+2},outline);g.rect({x-r,y-r,2*r,2*r},c);g.rect({x-r,y-r,2*r,D(1)},WHITE);}
     if(len>D(24))g.text(x+ux*D(5)-D(3),y+uy*D(5)-D(5),std::string(1,"XYZ"[i]),D(9),c,1);
    }
   }
   if(draw){float r=D(4.7f);g.rect({ox-r-1,oy-r-1,r*2+2,r*2+2},outline);g.rect({ox-r,oy-r,r*2,r*2},gizmoAxis==3?rgb(0xffe08a):WHITE);}
  }
  return true;
 }
 int pickGizmo(float x,float y){if(!makeGizmo(false))return -1;float best=D(11),dist0=hypotf(x-gizmoOriginX,y-gizmoOriginY);if(mode!=1&&dist0<D(7)){gizmoTX=0;gizmoTY=1;gizmoFactor=gizmoWorld/std::max(1.f,gizmoPixels);return 3;}int result=-1;for(auto&s:handleSegments){float dx=s.bx-s.ax,dy=s.by-s.ay,l=hypotf(dx,dy);if(l<.1f)continue;float t=clamp(((x-s.ax)*dx+(y-s.ay)*dy)/(l*l),0,1);float d=hypotf(x-s.ax-dx*t,y-s.ay-dy*t);if(d<best){best=d;result=s.axis;gizmoTX=dx/l;gizmoTY=dy/l;gizmoFactor=mode==1?s.worldStep/l*180/PI:gizmoWorld/std::max(D(8),hypotf(s.bx-gizmoOriginX,s.by-gizmoOriginY));}}
  if(result>=0&&mode!=1){float ex,ey;if(projected(sel()->p+gizmoBasis[result]*gizmoWorld,ex,ey)){float a=ex-gizmoOriginX,b=ey-gizmoOriginY,l=hypotf(a,b);if(l>D(4)){gizmoTX=a/l;gizmoTY=b/l;gizmoFactor=gizmoWorld/l;}}}return result;
 }
 void dragGizmo(float dx,float dy){if(!sel()||gizmoAxis<0)return;if(!editStarted){checkpoint();editStarted=true;}
  auto old=states(objects);auto&o=*sel();float d=dx*gizmoTX+dy*gizmoTY;
  if(gizmoAxis==3){if(mode==2){float a=expf(clamp(-dy*.012f/U,-.25f,.25f));o.s={clamp(o.s.x*a,.001f,10000),clamp(o.s.y*a,.001f,10000),clamp(o.s.z*a,.001f,10000)};}else {float ya=yaw*PI/180,pi=pitch*PI/180;V3 right{cosf(ya),0,-sinf(ya)},up{-sinf(ya)*sinf(pi),cosf(pi),-cosf(ya)*sinf(pi)};o.p=o.p+right*(dx*gizmoFactor)-up*(dy*gizmoFactor);}}
  else if(mode==0)o.p=o.p+gizmoBasis[gizmoAxis]*(d*gizmoFactor);
  else if(mode==1){auto&v=component(o.rot,gizmoAxis);v=clamp(v+d*clamp(gizmoFactor,.06f,3.0f),-10000,10000);}
  else{auto&v=component(o.s,gizmoAxis);v=clamp(v*expf(clamp(d/std::max(1.f,gizmoPixels)*1.6f,-.3f,.3f)),.001f,10000);}
  parentSync(objects,old);dirty=true;
 }
 void panViewport(float dx,float dy){float ya=yaw*PI/180,pi=pitch*PI/180;V3 right{cosf(ya),0,-sinf(ya)},up{-sinf(ya)*sinf(pi),cosf(pi),-cosf(ya)*sinf(pi)};float k=2*dist*tanf(48*PI/360)/std::max(1.f,view.h);focus=focus-right*(dx*k)+up*(dy*k);}
