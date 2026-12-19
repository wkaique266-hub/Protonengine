// Optional original training arena. Runtime state is kept separate from the scene.
 struct ArenaRun{int shots=0,hits=0,ammo=12,total=0;float elapsed=0,cooldown=0,reload=0,kick=0,flash=0,hit=0,aimBlend=0;bool aim=false,held=false,complete=false;};
 ArenaRun arenaRun;
 bool arenaEnabled()const{return worldRoot.get("nativeArena").boolean(false)&&worldRoot.get("nativeFPS").boolean(false);}
 void arenaReset(){arenaRun={};if(!arenaEnabled())return;for(auto&o:objects)if(o.visible&&o.raw.get("arenaTarget").boolean(false))arenaRun.total++;}
 void arenaReload(){if(activeFPS()&&arenaEnabled()&&arenaRun.ammo<12&&arenaRun.reload<=0&&!arenaRun.complete)arenaRun.reload=1.05f;}
 void arenaAimToggle(){if(activeFPS()&&arenaEnabled())arenaRun.aim=!arenaRun.aim;}
 void arenaFire(){
  if(!activeFPS()||!arenaEnabled()||arenaRun.complete||arenaRun.reload>0||arenaRun.cooldown>0)return;
  if(arenaRun.ammo<=0){arenaReload();return;}
  int ci=gameCameraIndex(),body=fpsBodyIndex();if(ci<0||body<0)return;
  auto&cam=objects[ci];V3 dir=unit(transform(typeRot(cam.kind,cam.rot),{0,0,-1}));float nearest=48;int found=-1;
  for(int i=0;i<int(objects.size());i++){if(i==body||i==ci)continue;auto&o=objects[i];if(!physical(o)||o.collision=="none")continue;float t=nearest;Box b=colliderShape(o).box;if(rayBox(cam.p,dir,b,t)&&t<nearest){nearest=t;found=i;}}
  arenaRun.ammo--;arenaRun.shots++;arenaRun.cooldown=.18f;arenaRun.kick=1;arenaRun.flash=.065f;
  if(found>=0){auto&o=objects[found];if(o.raw.get("arenaTarget").boolean(false)){o.visible=false;arenaRun.hits++;arenaRun.hit=.20f;if(arenaRun.hits>=arenaRun.total&&arenaRun.total>0){arenaRun.complete=true;arenaRun.held=false;}}else if(o.physics=="dynamic"){float impulse=clamp(8.f/bodyMass(o),.12f,3.5f);o.vel=o.vel+dir*impulse;}}
  // Cosmetic recoil in the viewmodel; does not move the crosshair off target unexpectedly.
 }
 void arenaTick(float dt){if(!arenaEnabled())return;auto&r=arenaRun;if(!r.complete)r.elapsed+=dt;r.cooldown=std::max(0.f,r.cooldown-dt);r.kick=moveToward(r.kick,0,dt*7);r.flash=std::max(0.f,r.flash-dt);r.hit=std::max(0.f,r.hit-dt);r.aimBlend=moveToward(r.aimBlend,r.aim?1.f:0.f,dt*7);if(r.reload>0){r.reload-=dt;if(r.reload<=0){r.reload=0;r.ammo=12;}}if(r.held)arenaFire();}
 void arenaRetry(){if(playing&&arenaEnabled()){play();play();}}
 void createArenaProject(const std::string&name){
  if(!home||playing)return;auto data=asset("proton-arena/Depot-07.zip");if(data.empty()){message("Mapa indisponível nesta compilação");return;}
  int n=freeSlot();if(!n){message("Limite de projetos");return;}auto tmp=dir+"/Deposito-07.zip";if(!pio::atomicBytes(tmp,data)){message("Falha ao preparar cenário");return;}importProject(tmp);std::error_code ec;std::filesystem::remove(tmp,ec);if(!home&&project==n){pio::atomic(projectDir(n)+"/.name",name.empty()?"Depósito 07":name);readProjects();focus={0,1,-6};dist=26;yaw=28;pitch=38;}
 }
 void drawArenaHud(R v){
  if(!arenaEnabled()||!playing)return;auto&r=arenaRun;float x=v.x+10,y=v.y+9;
  round(x,y,170,53,7,C{.04f,.08f,.12f,.86f});rect(x+2,y+6,3,41,rgb(0x47d7ef));txt(x+11,y+7,"DEPÓSITO 07",11,rgb(0x7de0ef),1);txt(x+11,y+23,"Alvos  "+std::to_string(r.hits)+"/"+std::to_string(r.total),14,WHITE,1);
  txt(x+111,y+26,std::to_string(int(r.elapsed))+" s",11,rgb(0xb6cad9),1);float fraction=r.total?float(r.hits)/r.total:0;round(x+11,y+43,148,4,2,rgb(0x33424b));round(x+11,y+43,148*fraction,4,2,rgb(0x47d7ef));
  float size=clamp(v.h*.16f,46,66),gap=8,fx=v.x+v.w-size-12,fy=v.y+v.h*.39f;
  hudButton(fx,fy,size,size,"PULSO",ArenaFire,r.held||r.flash>0,2);hudButton(fx-size-gap,fy,size,size,"Mira",ArenaAim,r.aim,2);
  hudButton(fx-2*(size+gap),fy,size,size,"Carga",ArenaReload,r.reload>0,2);
  float ax=v.x+v.w*.41f,ay=v.y+v.h-48;round(ax-48,ay,96,38,5,C{.04f,.08f,.12f,.82f});ctr(ax-48,ay+1,96,12,r.reload>0?"RECARREGANDO":"CÉLULA",9,rgb(0xa7c1d0),1);ctr(ax-48,ay+14,96,22,std::to_string(r.ammo)+" / 12",16,r.ammo?WHITE:rgb(0xffa27d),1);
  float cx=v.x+v.w/2,cy=v.y+v.h/2;C cross=r.hit>0?rgb(0x54f4df):WHITE;float spread=5+r.kick*4-r.aimBlend*2;
  g.line(D(cx-spread-5),D(cy),D(cx-spread),D(cy),cross,D(1.4));g.line(D(cx+spread),D(cy),D(cx+spread+5),D(cy),cross,D(1.4));g.line(D(cx),D(cy-spread-5),D(cx),D(cy-spread),cross,D(1.4));g.line(D(cx),D(cy+spread),D(cx),D(cy+spread+5),cross,D(1.4));g.circle(D(cx),D(cy),D(1),cross);
  if(r.hit>0){for(int i=0;i<4;i++){float a=(i+.5f)*PI/2,dx=cosf(a),dy=sinf(a);g.line(D(cx+dx*8),D(cy+dy*8),D(cx+dx*15),D(cy+dy*15),cross,D(2));}}
  if(r.complete){R d{cx-119,cy-65,238,126};round(d.x,d.y,d.w,d.h,10,C{.04f,.09f,.13f,.96f});ctr(d.x,d.y+8,d.w,26,"CIRCUITO CONCLUÍDO",16,rgb(0x73efda),1);ctr(d.x,d.y+39,d.w,20,"Tempo: "+std::to_string(int(r.elapsed))+" s  |  Precisão "+std::to_string(r.shots?100*r.hits/r.shots:0)+"%",12,WHITE);btn(d.x+26,d.y+77,d.w-52,34,"Tentar novamente",ArenaRetry,0,true);}
 }
 void drawArenaViewmodel(int x,int y,int w,int h){
  if(!playing||!arenaEnabled()||!worldRoot.get("arenaViewmodel").boolean(true))return;
  auto*model=getModel("models/arena/Pulse.glb");if(!model)return;auto&r=arenaRun;
  float sway=sinf(fpsMotion.bobPhase)*.009f*std::min(1.f,hypotf(joystickX,joystickY)),reloadDrop=r.reload>0?.13f*sinf(clamp(r.reload/1.05f,0,1)*PI):0;
  float a=r.aimBlend;V3 pos{.28f*(1-a)+sway,-.25f+.07f*a-reloadDrop+fabsf(sway)*.3f,-.79f+r.kick*.045f};
  M transformVM=perspective(float(w)/std::max(1,h))*translate(pos)*rotate({r.kick*3.f, -3.f*(1-a), -4.f*(1-a)})*scale({.55f,.55f,.55f});
  glViewport(x,y,w,h);glEnable(GL_SCISSOR_TEST);glScissor(x,y,w,h);glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
  model->draw(g,transformVM,-1,0,false,WHITE);if(r.flash>0){std::vector<Vertex> f;V3 p{0,.04f,-.78f};for(int k=0;k<10;k++){float a=k*2*PI/10,b=(k+1)*2*PI/10;Gfx::point(f,p,rgb(0xc6ffff));Gfx::point(f,p+V3{.13f*cosf(a),.13f*sinf(a),-.05f},rgb(0x3cd8ff));Gfx::point(f,p+V3{.13f*cosf(b),.13f*sinf(b),-.05f},rgb(0x3cd8ff));}g.draw(f,transformVM);}
  glDisable(GL_DEPTH_TEST);glViewport(0,0,px,py);
 }
