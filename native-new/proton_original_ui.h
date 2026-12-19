// Native rendering of the supplied Preview 28 layout. All sizes are Android dp.
// Icons are indexed in the original private atlas; no HTML, Java, or WebView.
 float U=2,hierarchyWidth=155,inspectorWidth=205,assetsHeight=195;
 float hierarchyOffset=0,inspectorOffset=0,homeOffset=0,assetsOffset=0,geometryOffset=0,toolbarOffset=0,toolbarLeftOffset=0;
 float hierarchyMax=0,inspectorMax=0,homeMax=0,assetsMax=0,geometryMax=0,toolbarMax=0,toolbarLeftMax=0;
 bool assetsOpen=false,rootOpen=true,geoOpen=true,uiOpen=true,envSelected=false,paused=false,assetList=false;
 int assetFolder=0,geometryFold=0,sectionFold=0,modal=0,templateChoice=0,editKind=0,dropdown=0,contextIndex=-1,dragPanel=0;bool keyboard=false;
 std::string editText,projectDraft,assetQuery;std::set<std::string> collapsedParents;
 double pressTime=0;bool gestureVertical=false;R dividerLeft{},dividerRight{},dividerBottom{},hitClip{};
 struct Hit{R r;int cmd,arg,aux;};std::vector<Hit> hits;
 enum Cmd{No=0,New,Import,Open,Back,AddGeometry,Save,Assets,Unported,Play,Pause,Stop,Settings,Export,Undo,Redo,Duplicate,Diagnose,Console,ResetCam,
 Root,Geo,UIBranch,Node,DeleteNode,Environment,NodeFold,SelectMode,EditName,CheckActive,Section,Vec,ResetVec,Dropdown,Choose,ColorPick,PhysicsMask,Restitution,Layer,Parent,ParentRot,
 AnimClip,AnimPlay,AnimLoop,AnimSpeed,KeyClip,KeyPlay,ColliderCustom,ColliderValue,ChangeScalar,AssetFolder,AssetSearch,AssetModel,AssetImport,AssetStore,AssetView,Refresh,NewFolder,
 Close,Create,Template,Key,EditCommit,ImportItem,ImportRefresh,ImportPerm,ImportPage,ParentItem,ParentPage,GeomFold,GeomItem,ClearConsole,ContextRename,ContextDelete,ContextDuplicate,ProjectRename,ProjectDelete,ProjectBackup,Confirm,ToggleGizmo,ToggleSky,GraphDropdown,GraphToggle,EnvToggle,EnvValue,EnvColor,GraphicsScene,GraphicsCache,WorldFxValue,WorldFxToggle,UiNode,UiDelete,UiEdit,UiToggle,KeyBase,KeyTime,KeyRecord,KeyApply,KeyRestore,KeyLoop,KeyDelete,KeySelect,SkyImage,HierarchySearch,HierarchyClear,HierarchyFilter,HierarchyFold,NodeVisibility,NodeContext,NodeLock,NodeFocus,NodeGroup,InspectorTab,GeometrySearch,GeometryClear,GeometryFilter,GeometryTab,CompactView,UiFold,UiParent,UiMoveOrder,UiDuplicate,UiAction,AudioChoose,AudioPreview,AudioToggle,AudioValue,LabelEdit,LabelValue,BehaviorPick,BehaviorValue,TextureChoose,ComponentMenu,AttachScript,RemoveScript,MaterialParam,MaterialFlag,ProjectOptions,WorkspaceTab,SettingsTab,GraphicsWarm,GraphicsDiskClear,GraphicsStress,PlayerActivate,GrabObject,ImportUp,ImportRoot,ImportFolderAll,AssetUp,ImportExtraFile,PhysicsParam,PhysicsLab,HierarchyOrganize,HierarchyScroll,NazNew,NazFile,NazSave,NazValidate,NazBind,NazKey,NazKeyboard,NazOpenAttached,NazLinkEditor,PlayerJump,PlayerSprint,PlayerCrouch,PlayerParam,PlayerHudToggle,PlayerHudStyle,NazTool,ArenaFire,ArenaAim,ArenaReload,ArenaRetry};
 enum Modal{None=0,NewProject,Geometry,SettingsBox,ExportBox,ConsoleBox,ChoiceBox,ColorBox,ModelStore,TextBox,ProjectContext,ObjectContext,DeleteConfirm,NotPorted,ComponentsBox};
 #include "proton_gizmo.h"
 #include "proton_graphics_ui.h"
 #include "proton_worldfx_ui.h"
 #include "proton_gameui.h"
 #include "proton_arena.h"
 #include "proton_keyframes_ui.h"
 #include "proton_organization.h"
 #include "proton_extended.h"
 #include "proton_naz_ui.h"
 float D(float v)const{return v*U;} float dw()const{return W/U;}float dh()const{return H/U;}
 R dp(float x,float y,float w,float h){return{D(x),D(y),D(w),D(h)};}
 R logical(R r){return{r.x/U,r.y/U,r.w/U,r.h/U};}
 C aColor=rgb(0x7fb2e5),hair=rgb(0x191919),surfaceColor=rgb(0x3c3c3c),surface2=rgb(0x4a4a4a),line2=rgb(0x555555);
 void readPanelPrefs(){try{auto b=pio::read(dir+"/panels-native.json",8192);if(!b.empty()){auto j=pj::parse(pio::asString(b));hierarchyWidth=clamp(j.get("hierarchyWidth").number(155),100,1000);inspectorWidth=clamp(j.get("inspectorWidth").number(205),100,1000);assetsHeight=clamp(j.get("assetsHeight").number(195),85,1000);}}catch(...){}}
 void savePanelPrefs(){J j=J::object();j["hierarchyWidth"]=double(hierarchyWidth);j["inspectorWidth"]=double(inspectorWidth);j["assetsHeight"]=double(assetsHeight);pio::atomic(dir+"/panels-native.json",pj::dump(j));}
 int visibleRows(){return std::max(1,int((left.h/U-100)/25));}
 void layout(){float w=dw(),h=dh();float bar=!home&&!playing?28.f:0.f;if(scriptEditor&&!home&&!playing){left=right=bottom=dividerLeft=dividerRight=dividerBottom={};view=dp(0,76,w,std::max(1.f,h-76));return;}if(compactView&&!home){left=right=bottom=dividerLeft=dividerRight=dividerBottom={};view=dp(0,48+bar,w,std::max(1.f,h-48-bar));return;}float sides=std::max(200.f,w-174.f);float lw=clamp(hierarchyWidth,100.f,std::max(100.f,sides-100));float rw=clamp(inspectorWidth,100.f,std::max(100.f,sides-lw));if(w<390){lw=w*.24f;rw=w*.31f;}float ah=assetsOpen?clamp(assetsHeight,85.f,std::max(85.f,h-155.f)):0;float by=h-ah,ph=std::max(35.f,by-48-(assetsOpen?14.f:0.f));left=dp(0,48,lw,ph);dividerLeft=dp(lw,48,12,ph);right=dp(w-rw,48,rw,ph);dividerRight=dp(w-rw-12,48,12,ph);view=dp(lw+12,48+bar,std::max(10.f,w-lw-rw-24),std::max(1.f,ph-bar));bottom=dp(0,by,w,ah);dividerBottom=dp(0,by-14,w,14);}
 void rect(float x,float y,float w,float h,C c){g.rect(dp(x,y,w,h),c);}
 void round(float x,float y,float w,float h,float radius,C c){g.round(dp(x,y,w,h),D(radius),c);}
 void box(float x,float y,float w,float h,C c,C edge,float radius=3){if(w<=0||h<=0)return;if(radius>0){round(x,y,w,h,radius,edge);round(x+1,y+1,w-2,h-2,std::max(0.f,radius-1),c);}else{rect(x,y,w,h,c);g.border(dp(x,y,w,h),edge,std::max(1.f,D(1)));}}
 void txt(float x,float y,const std::string&s,float size=12,C c=TEXT,int font=0){g.text(D(x),D(y),s,D(size),c,font);}
 void ctr(float x,float y,float w,float h,const std::string&s,float size=12,C c=TEXT,int font=0){g.center(dp(x,y,w,h),s,D(size),c,font);}
 float tw(const std::string&s,float size,int font=0){return g.textWidth(s,D(size),font)/U;}
 std::string fit(const std::string&s,float w,float size=12,int f=0){if(w<=0)return "";if(tw(s,size,f)<=w)return s;std::string t=s;while(!t.empty()&&tw(t+"…",size,f)>w){size_t i=t.size()-1;while(i>0&&(static_cast<unsigned char>(t[i])&0xc0)==0x80)i--;t.resize(i);}return t.empty()?"":t+"…";}
 void ico(float x,float y,int id,float sz=16,C c=TEXT){g.originalIcon(D(x),D(y),id,D(sz),c);}
 void gradient(float x,float y,float w,float h,C a,C b){R r=dp(x,y,w,h);Gfx::point(g.ui,{r.x,r.y,0},a);Gfx::point(g.ui,{r.x+r.w,r.y,0},a);Gfx::point(g.ui,{r.x+r.w,r.y+r.h,0},b);Gfx::point(g.ui,{r.x,r.y,0},a);Gfx::point(g.ui,{r.x+r.w,r.y+r.h,0},b);Gfx::point(g.ui,{r.x,r.y+r.h,0},b);}
 void wideHit(R r,int cmd,int arg=0,int aux=0){if(cmd==No)return;float x=std::max(r.x,hitClip.x),y=std::max(r.y,hitClip.y),x2=std::min(r.x+r.w,hitClip.x+hitClip.w),y2=std::min(r.y+r.h,hitClip.y+hitClip.h);if(x2>x&&y2>y)hits.push_back({{x,y,x2-x,y2-y},cmd,arg,aux});}
 void hit(float x,float y,float w,float h,int cmd,int arg=0,int aux=0){wideHit(dp(x,y,w,h),cmd,arg,aux);}
 Hit findHit(float x,float y){for(auto i=hits.rbegin();i!=hits.rend();++i)if(i->r.inside(x,y)&&(i->aux<1700||i->aux>1703||shapeInside(i->r,i->aux-1700,x,y)))return *i;return{{},No,0,0};}
 void beginUi(){hits.clear();hitClip={0,0,W,H};}
 void beginClip(R r){g.flush(W,H);hitClip=r;int x=std::max(0,int(r.x*ratio)),y=std::max(0,py-int((r.y+r.h)*ratio)),w=std::max(0,std::min(px-x,int(r.w*ratio))),h=std::max(0,std::min(py-y,int(r.h*ratio)));glScissor(x,y,w,h);glEnable(GL_SCISSOR_TEST);}
 void endClip(){g.flush(W,H);glDisable(GL_SCISSOR_TEST);hitClip={0,0,W,H};}
 void btn(float x,float y,float w,float h,const std::string&s,int cmd=No,int arg=0,bool on=false,int icon=-1,int aux=0){box(x,y,w,h,on?ACC:rgb(0x585858),on?SEL:BORDER);if(icon>=0){float len=tw(s,11);float bx=x+(w-len-19)/2;ico(bx,y+(h-15)/2,icon,15,on?WHITE:TEXT);txt(bx+19,y+(h-11)/2,s,11,on?WHITE:TEXT);}else ctr(x,y,w,h,fit(s,w-4,11),11,on?WHITE:TEXT);hit(x,y,w,h,cmd,arg,aux);}
 void ibtn(float x,float y,float w,float h,int icon,int cmd,int arg=0,bool on=false,C c=TEXT){box(x,y,w,h,on?ACC:surfaceColor,on?aColor:BORDER);ico(x+(w-17)/2,y+(h-17)/2,icon,17,c);hit(x,y,w,h,cmd,arg);}
 void menuButton(float x,float y,float w,float h,const std::string&s,int cmd,bool primary,int arg=0){box(x,y,w,h,primary?rgb(0xf0f0f0):rgb(0x151515),primary?rgb(0xf0f0f0):rgb(0x2f2f2f),9);ctr(x,y,w,h,s,13,primary?rgb(0x0a0a0a):rgb(0xe2e2e2),primary?3:2);hit(x,y,w,h,cmd,arg);}
 void dashed(R r,C c){float t=D(1),d=D(5);for(float i=r.x+D(8);i<r.x+r.w-D(8);i+=d*2){g.rect({i,r.y,std::min(d,r.x+r.w-D(8)-i),t},c);g.rect({i,r.y+r.h-t,std::min(d,r.x+r.w-D(8)-i),t},c);}for(float i=r.y+D(8);i<r.y+r.h-D(8);i+=d*2){g.rect({r.x,i,t,std::min(d,r.y+r.h-D(8)-i)},c);g.rect({r.x+r.w-t,i,t,std::min(d,r.y+r.h-D(8)-i)},c);}}
 void drawHome(){
  beginUi();float w=dw(),h=dh(),side=w<650?125:176,pad=w<650?15:24;
  C shell=rgb(0x101722),panel=rgb(0x161f2c),edge=rgb(0x293647),sub=rgb(0x9cabc0),accent=rgb(0x67bdff);
  rect(0,0,w,h,shell);rect(0,0,side,h,rgb(0x0d131c));rect(side-1,0,1,h,edge);
  ico(14,15,ix_model,27,accent);txt(48,17,"Proton",18,WHITE,3);txt(48,39,"Native 11",10,sub,2);
  box(10,70,side-20,39,panel,edge,7);ico(20,81,ix_layers,17,accent);txt(42,83,"Projetos",12,WHITE,2);
  box(10,115,side-20,37,rgb(0x0d131c),edge,7);ico(20,125,ix_sliders,15,sub);txt(42,126,"Ajustes",12,sub,2);hit(10,115,side-20,37,Settings);
  long rss=pio::memoryKiB("/proc/self/status","VmRSS:");txt(14,h-49,"Memória do app",10,sub,2);txt(14,h-31,rss>=0?std::to_string(rss/1024)+" MB RAM":"RAM indisponível",12,accent,3);
  float x=side+pad,mw=w-x-pad,top=15,bw=w<650?105:126,iw=w<650?86:102;
  txt(x,top,"Seus projetos",w<650?20:25,WHITE,3);txt(x,top+31,std::to_string(projects.size())+(projects.size()==1?" projeto local":" projetos locais"),11,sub,2);
  float by=top+1;if(mw<360)by=top+52;
  auto action=[&](float ax,float aw,const char*label,int cmd,bool primary){box(ax,by,aw,36,primary?rgb(0x2478bc):panel,primary?accent:edge,7);ctr(ax,by,aw,36,label,12,WHITE,2);hit(ax,by,aw,36,cmd);};
  action(w-pad-bw-iw-8,iw,"Importar",Import,false);action(w-pad-bw,bw,"+ Novo projeto",New,true);
  float gy=std::max(top+64,by+49);rect(x,gy-8,mw,1,edge);
  int cols=mw>=570?2:1;float gap=10,cw=(mw-(cols-1)*gap)/cols,row=89;
  homeMax=std::max(0.f,float((projects.size()+cols-1)/cols)*row-(h-gy-10));homeOffset=clamp(homeOffset,0,homeMax);
  beginClip(dp(x,gy,mw,std::max(1.f,h-gy)));float start=gy-homeOffset;
  if(projects.empty()){float hh=std::min(141.f,h-gy-10);if(hh>30){box(x,start,mw,hh,panel,edge,9);ico(x+15,start+17,ix_model,30,accent);txt(x+55,start+19,"Nenhum projeto ainda",14,WHITE,3);txt(x+55,start+42,fit("Crie um mundo ou importe um ZIP.",mw-67,11),11,sub,2);}}
  else for(int i=0;i<int(projects.size());i++){auto&p=projects[i];float cx=x+(i%cols)*(cw+gap),cy=start+(i/cols)*row;if(cy+80<gy||cy>h)continue;
   box(cx,cy,cw,80,panel,edge,8);box(cx+9,cy+10,60,60,rgb(0x213348),edge,8);ico(cx+24,cy+25,ix_model,30,accent);
   float tx=cx+80;txt(tx,cy+14,fit(p.name,cw-177,14,3),14,WHITE,3);txt(tx,cy+36,std::to_string(p.objects)+(p.objects==1?" objeto · 3D":" objetos · 3D"),10,sub,2);
   hit(cx,cy,cw,80,Open,p.number);
   box(cx+cw-92,cy+22,40,36,rgb(0x1b2838),edge,7);ctr(cx+cw-92,cy+22,40,36,"···",19,WHITE,3);hit(cx+cw-92,cy+22,40,36,ProjectOptions,p.number);
   box(cx+cw-46,cy+22,36,36,rgb(0x38232b),rgb(0x653541),7);ico(cx+cw-36,cy+32,ix_trash,16,rgb(0xff8d9a));hit(cx+cw-46,cy+22,36,36,ProjectDelete,p.number);
  }
  endClip();
 }
 int objectIcon(int k){const int a[]={ix_cube,ix_sphere,ix_plane,ix_cone,ix_capsule,ix_cylinder,ix_empty,ix_camera,ix_sun,ix_bulb,ix_light_dir,ix_model,ix_speaker,ix_ear,ix_sparkle,ix_cube,ix_cube};return a[std::max(0,std::min(16,k))];}
 C objectTint(int k){return k>=8&&k<=10?rgb(0xf2cf6b):k==7?rgb(0x8ec5ff):k==12||k==13?rgb(0x7fe0c8):rgb(0x9fb0cc);}
 void drawToolbar(){
  float w=dw();rect(0,0,w,48,PANEL);rect(0,0,w,40,HEADER);rect(0,39,w,1,hair);
  float leftEnd=w*.5f-65,rightStart=w*.5f+65;float rightW=w-rightStart-8;
  const int lc[]={Back,AddGeometry,Save,Assets,WorkspaceTab,NodeFocus};beginClip(dp(8,0,std::max(1.f,leftEnd-8),40));
  for(int i=0;i<6;i++)if(i!=4)ibtn(10+i*41-toolbarLeftOffset,6,34,28,ix_toolbar_0+i,lc[i],i==4?1:i==5?2:0,(i==3&&assetsOpen)||(i==4&&uiEditor&&!playing));
  {float x=10+4*41-toolbarLeftOffset;box(x,6,34,28,uiEditor?SEL:surfaceColor,BORDER);ctr(x,6,34,28,"UI",11,TEXT,1);hit(x,6,34,28,WorkspaceTab,uiEditor?0:1);}endClip();toolbarLeftMax=std::max(0.f,6*41+10-leftEnd);
  box(w/2-54,2,108,36,HEADER,BORDER,10);ibtn(w/2-50,6,32,28,ix_toolbar_6,Play,0,playing&&!paused,playing?WHITE:rgb(0x8fe0a8));ibtn(w/2-16,6,32,28,ix_toolbar_7,Pause,0,playing&&paused,playing?TEXT:rgb(0x979797));ibtn(w/2+18,6,32,28,ix_toolbar_8,Stop,0,!playing);
  beginClip(dp(rightStart,0,std::max(1.f,rightW),40));
  const int rc[]={Settings,Export,Undo,Redo,Duplicate,Diagnose,Console,Unported,ResetCam};float total=9*41-7;float x=rightStart+std::max(0.f,rightW-total)-toolbarOffset;
  for(int i=0;i<9;i++){float bx=x+i*41;if(i==6||i==7){box(bx,6,34,28,surfaceColor,BORDER);ctr(bx,6,34,28,i==6?">_":"IA",12,TEXT,1);hit(bx,6,34,28,rc[i],i==7?3:0);}else ibtn(bx,6,34,28,i==8?ix_toolbar_15:ix_toolbar_9+i,rc[i],0,false,(i==2&&undoStack.empty())||(i==3&&redoStack.empty())?rgb(0x666666):TEXT);}
  endClip();toolbarMax=std::max(0.f,total-rightW);
 }
 void branch(float x,float y,float w,const std::string&s,int icon,int cmd,bool opened,int arg=0){ico(x+1,y+6,opened?ix_chevron_down:ix_chevron_right,11,MUTED);ico(x+16,y+4,icon,15,rgb(0x9fb0cc));txt(x+35,y+5,fit(s,w-35,11.5f,1),11.5f,rgb(0xd6d6d6),1);hit(x,y,w,24,cmd,arg);}
 void drawObjectRow(int idx,int depth,float y,float x,float w,bool children){auto&o=objects[idx];float bx=x+std::min(3,depth)*9;float bw=std::max(25.f,w-(bx-x));if(children){ico(bx,y+7,collapsedParents.count(o.uid)&&hierarchyQuery.empty()?ix_chevron_right:ix_chevron_down,10,MUTED);hit(bx,y,12,26,NodeFold,idx);bx+=12;bw-=12;}
  bool sel=idx==selected&&!envSelected;if(sel)hierarchySelectedY=y;C color=o.visible?(sel?WHITE:TEXT):MUTED;if(sel){rect(bx,y,bw,25,SEL);rect(bx,y,3,25,ACC);}int icon=o.raw.get("worldLabel").t==J::Obj?ix_text:o.raw.get("editorGroup").boolean()?ix_folder:objectIcon(o.kind);ico(bx+4,y+5,icon,15,o.visible?objectTint(o.kind):MUTED);
  float action=bw>=145?43.f:23.f;txt(bx+22,y+6,fit((isLocked(o)?"* ":"")+objectName(o),std::max(0.f,bw-action-25),11.5f),11.5f,color);
  hit(bx,y,std::max(1.f,bw-action),25,Node,idx);if(action>=34){ico(bx+bw-39,y+6,o.visible?ix_check:ix_eye_off,13,o.visible?rgb(0x8bc897):MUTED);hit(bx+bw-42,y,21,25,NodeVisibility,idx);}ico(bx+bw-18,y+6,ix_menu,13,MUTED);hit(bx+bw-21,y,21,25,NodeContext,idx);;}
 void drawHierarchy(){updateHierarchySelection();hierarchySelectedY=-1;R p=logical(left);float header=hierarchyHeaderHeight();rect(p.x,p.y,p.w,p.h,PANEL);rect(p.x,p.y,p.w,header,HEADER);rect(p.x,p.y+header-1,p.w,1,hair);txt(p.x+8,p.y+8,"HIERARCHY",11.5f,rgb(0xcfcfcf),1);btn(p.x+p.w-65,p.y+4,59,24,"Agrupar",HierarchyOrganize);hierarchyControls(p);hierarchyTop=p.y+header;hierarchyBottom=p.y+p.h;
  beginClip(dp(p.x,p.y+header,p.w,std::max(1.f,p.h-header)));float y=p.y+header+1-hierarchyOffset;branch(p.x+6,y,p.w-12,"Cena principal",ix_world,Root,rootOpen);y+=26;if(rootOpen||!hierarchyQuery.empty()){if(hierarchyCategory<0&&matchText("Skybox e Ambiente",hierarchyQuery)){if(envSelected){hierarchySelectedY=y;rect(p.x+18,y,p.w-20,25,SEL);rect(p.x+18,y,3,25,ACC);}ico(p.x+24,y+4,ix_sun,15,rgb(0xf2cf6b));txt(p.x+44,y+6,fit("Skybox e Ambiente",p.w-49,11.5f),11.5f,TEXT);hit(p.x+18,y,p.w-20,25,Environment);y+=26;}
   if(hierarchyCategory!=6){branch(p.x+8,y,p.w-11,"Objetos e luzes ("+std::to_string(objects.size())+")",ix_cube,Geo,geoOpen);y+=26;if(geoOpen||!hierarchyQuery.empty())hierarchyGroups(y,p.x+17,p.w-28);}
  }int count=worldRoot.get("ui").a.size();if(hierarchyCategory<0||hierarchyCategory==6){branch(p.x+6,y,p.w-8,"UI Interface ("+std::to_string(count)+")",ix_touch,UIBranch,uiOpen);y+=26;if(uiOpen||!hierarchyQuery.empty())drawUiHierarchy(y,p.w);}
  fixHierarchyScroll(p.y+header,y,p.y+header,p.y+p.h);endClip();if(hierarchyMax>0){float h=hierarchyBottom-hierarchyTop,th=std::max(22.f,h*h/(h+hierarchyMax)),ty=hierarchyTop+(h-th)*hierarchyOffset/hierarchyMax;rect(p.x+p.w-7,hierarchyTop,6,h,rgb(0x272b31));round(p.x+p.w-7,ty,6,th,3,rgb(0x909aa6));hit(p.x+p.w-10,hierarchyTop,10,h,HierarchyScroll);}
 }
 std::string num(float v,int decimals=2){char b[32];snprintf(b,sizeof b,decimals==0?"%.0f":decimals==1?"%.1f":"%.2f",v);std::string s=b;if(decimals){while(s.size()&&s.back()=='0')s.pop_back();if(s.size()&&s.back()=='.')s.pop_back();}return s;}
 void check(float x,float y,bool enabled,int cmd,int arg=0){box(x,y,16,16,enabled?ACC:FIELD,enabled?SEL:rgb(0x1d1d1d),3);if(enabled)ico(x+1,y+1,ix_check,14,rgb(0xe8e8e8));hit(x-8,y-5,32,26,cmd,arg);}
 void rowCheck(float x,float&y,float w,const std::string&name,bool val,int cmd,int arg=0){txt(x+2,y+5,name,11,TEXT);check(x+w-19,y+3,val,cmd,arg);hit(x,y,w,24,cmd,arg);y+=25;}
 bool section(float x,float&y,float w,const std::string&name,int id){bool opened=!(sectionFold&(1<<id));rect(x,y,w,25,rgb(0x3e3e3e));rect(x,y,w,1,rgb(0x4a4a4a));rect(x,y+24,w,1,BORDER);ico(x+5,y+7,opened?ix_chevron_down:ix_chevron_right,10,TEXT);txt(x+20,y+6,name,11,TEXT,1);hit(x,y,w,25,Section,id);y+=26;return opened;}
 void smallNote(float x,float&y,float w,std::string s){while(!s.empty()){size_t count=s.size();while(count>1&&tw(s.substr(0,count),10)>w){count--;while(count>1&&(static_cast<unsigned char>(s[count])&0xc0)==0x80)count--;}if(count<s.size()){size_t sp=s.rfind(' ',count);if(sp!=std::string::npos&&sp>count/3)count=sp;}txt(x,y,s.substr(0,count),10,MUTED);s.erase(0,count);while(!s.empty()&&s.front()==' ')s.erase(0,1);y+=13;}y+=4;}
 void selectRow(float x,float&y,float w,const std::string&label,const std::string&value,int cmd,int arg=0,int aux=0,bool enabled=true){float labw=std::min(std::max(48.f,tw(label,11)+10),w*.51f),rw=w-labw-1;txt(x+2,y+8,fit(label,labw-4,11),11,TEXT);if(rw>2){box(x+labw,y+2,rw,25,rgb(0x515151),FIELD);txt(x+labw+6,y+9,fit(value,rw-14,11),11,enabled?rgb(0xe2e2e2):MUTED);ico(x+w-13,y+11,ix_chevron_down,8,rgb(0xc8c8c8));hit(x+labw,y+2,rw,25,cmd,arg,aux);}y+=31;}
 void numberRow(float x,float&y,float w,const std::string&label,float v,int cmd,int arg=0){float labw=std::min(std::max(56.f,tw(label,11)+10),w*.56f);txt(x+2,y+8,fit(label,labw-3,11),11,TEXT);box(x+labw,y+2,w-labw,25,FIELD,rgb(0x212121));txt(x+labw+7,y+8,num(v),11,rgb(0xe2e2e2));hit(x+labw,y+2,w-labw,25,cmd,arg);y+=31;}
 void vectors(float x,float&y,float w,Obj&o){const char* names[]={"Position","Rotation","Scale"};const C axis[]={rgb(0xef8f8f),rgb(0x8fd6a0),rgb(0x8eb6f2)};for(int k=0;k<3;k++){txt(x+8,y+5,names[k],10.5f,rgb(0xcccccc));ico(x+w-24,y+1,ix_refresh,14,MUTED);hit(x+w-29,y,29,20,ResetVec,k);float xx=x+8,gap=5,cw=(w-16-2*gap)/3;for(int j=0;j<3;j++){float bx=xx+j*(cw+gap);box(bx,y+21,cw,29,FIELD,BORDER,3);float aw=std::min(18.f,cw*.40f);rect(bx+1,y+22,aw,27,axis[j]);ctr(bx+1,y+22,aw,27,std::string(1,"XYZ"[j]),10,rgb(0x141414),1);txt(bx+aw+3,y+29,fit(num(component(values(o,k),j)),cw-aw-5,11),11,rgb(0xe2e2e2));hit(bx,y+21,cw,29,Vec,k,j);}y+=58;if(k<2)rect(x,y-3,w,1,BORDER);}}
 void drawInspector(){R p=logical(right);rect(p.x,p.y,p.w,p.h,PANEL);rect(p.x,p.y,p.w,44,HEADER);rect(p.x,p.y+43,p.w,1,hair);txt(p.x+10,p.y+16,"INSPECTOR",11.5f,rgb(0xcfcfcf),1);if(sel()&&!envSelected&&!uiItem()&&!playing)ibtn(p.x+p.w-39,p.y+7,30,30,ix_plus,ComponentMenu);
  float inset=44;if((sel()&&!envSelected)||uiItem()){inspectorTabs(p);inset+=tabsHeight(p);}
  beginClip(dp(p.x,p.y+inset,p.w,std::max(1.f,p.h-inset)));float y=p.y+inset+8-inspectorOffset,x=p.x+10,w=p.w-20;Obj*o=sel();
  if(uiItem()){drawUiInspector(x,y,w,*uiItem());}
  else if(envSelected){environmentInspector(x,y,w);}
  else if(!o){ctr(p.x,p.y+64,p.w,28,"Selecione um objeto",11,MUTED);y+=30;}
  else{
   box(x,y,w,25,FIELD,rgb(0x212121));ico(x+5,y+5,objectIcon(o->kind),15,aColor);txt(x+25,y+7,fit(o->name,w-30,12),12,rgb(0xe2e2e2));hit(x,y,w,25,EditName);y+=30;
   if(inspectorTab==0){rowCheck(x+8,y,w-16,"Ativo",o->visible,CheckActive);y+=7;
   if(section(x,y,w,"Transforms",0))vectors(x,y,w,*o);y+=7;
   rowCheck(x+8,y,w-16,"Bloquear transformação",isLocked(*o),NodeLock);
   btn(x+6,y+2,w-12,27,"Centralizar na cena",NodeFocus);y+=34;
   if(nativeTerrain(*o)||o->kind==14)worldFxInspector(x,y,w,*o);
   if(o->kind==12||o->kind==13)audioInspector(x,y,w,*o);
   if(o->raw.get("worldLabel").t==J::Obj)labelInspector(x,y,w,*o);
   if(o->kind>=8&&o->kind<=10){if(section(x,y,w,"Luz",1)){numberRow(x+8,y,w-16,"Intensidade",o->raw.get("intensity").number(1),ChangeScalar,1);if(o->kind==9)numberRow(x+8,y,w-16,"Alcance",o->raw.get("range").number(10),ChangeScalar,2);btn(x+6,y+2,w-12,26,"Cor da luz",ColorPick);y+=33;}}
   }
   if(inspectorTab==1&&section(x,y,w,"Material",1)){
    selectRow(x+8,y,w-16,"Surface",o->raw.get("surface").str("default")=="default"?"Padrão · mapas/luzes":o->raw.get("surface").str(),Dropdown,1);
    selectRow(x+8,y,w-16,"Renderização",o->raw.get("renderer").str("normal")=="normal"?"Normal (clássico)":"Filament",Dropdown,2);
    selectRow(x+8,y,w-16,"Shader",o->material=="basic"?"Basic":"Standard",Dropdown,3);
    if(o->kind>=8&&o->kind<=10){numberRow(x+8,y,w-16,"Intensity",o->raw.get("intensity").number(1),ChangeScalar,1);if(o->kind==9)numberRow(x+8,y,w-16,"Range",o->raw.get("range").number(10),ChangeScalar,2);}
    txt(x+8,y+9,"Color",11,TEXT);C c=o->tintCustom?o->tint:colors[o->color];char b[16];snprintf(b,sizeof b,"#%02x%02x%02x",int(c.r*255),int(c.g*255),int(c.b*255));box(x+53,y+2,w-61,25,c,BORDER);ctr(x+53,y+2,w-61,25,b,11,(c.r+c.g+c.b>1.5)?rgb(0x151515):WHITE);hit(x+53,y,w-61,28,ColorPick);y+=31;numberRow(x+8,y,w-16,"Roughness",o->raw.get("roughness").number(.62),WorldFxValue,5);numberRow(x+8,y,w-16,"Metallic",o->raw.get("metallic").number(0),WorldFxValue,6);smallNote(x+8,y,w-16,"Basic: cor uniforme · Standard: luzes e sombras reais");
   }y+=7;
   if(inspectorTab==2&&physical(*o)&&section(x,y,w,"Physics",2)){
    selectRow(x+8,y,w-16,"Camada",std::to_string(o->layer),Dropdown,4);
    numberRow(x+8,y,w-16,"Máscara",o->mask,PhysicsMask);smallNote(x+8,y,w-16,"Máscara bit: 1,2,4,8,16,32,64,128. 255=todas. Ambos os corpos devem permitir contato.");
    selectRow(x+8,y,w-16,"Body",o->physics=="none"?"Sem física":o->physics=="static"?"Estático":"Dinâmico",Dropdown,5);
    selectRow(x+8,y,w-16,"Collision",colliderLabel(*o),Dropdown,6);
    numberRow(x+8,y,w-16,"Massa (kg)",bodyMass(*o),ChangeScalar,3);numberRow(x+8,y,w-16,"Atrito",bodyFriction(*o),PhysicsParam,0);numberRow(x+8,y,w-16,"Elasticidade",o->restitution,Restitution);if(playerBody(*o)){numberRow(x+8,y,w-16,"Força (N)",o->raw.get("pushForce").number(240),PhysicsParam,1);numberRow(x+8,y,w-16,"Velocidade (m/s)",o->raw.get("playerSpeed").number(3.2),PhysicsParam,2);numberRow(x+8,y,w-16,"Pulo (m)",jumpHeight(*o),PlayerParam,0);numberRow(x+8,y,w-16,"Corrida (m/s)",sprintSpeed(*o),PlayerParam,1);numberRow(x+8,y,w-16,"Agachar (m/s)",crouchSpeed(*o),PlayerParam,2);numberRow(x+8,y,w-16,"Degrau (m)",stepHeight(*o),PlayerParam,3);numberRow(x+8,y,w-16,"Balanço (m)",cameraBob(*o),PlayerParam,4);rowCheck(x+8,y,w-16,"HUD FPP padrão",o->raw.get("playerHud").boolean(true),PlayerHudToggle);selectRow(x+8,y,w-16,"Estilo do HUD",buttonStyles()[fpsHudStyle(*o)],PlayerHudStyle);smallNote(x+8,y,w-16,"Cápsula com câmera filha · pulo, corrida, agachar. Balanço 0 = câmera estável.");}
    selectRow(x+8,y,w-16,"Modo do corpo",o->bodyMode=="characterbody"?"CharacterBody":"Rigidbody",Dropdown,7);
    if(o->collision!="none"){rowCheck(x+8,y,w-16,"Manual",o->customCollider,ColliderCustom);if(o->customCollider){for(int j=0;j<6;j++){const char* names[]={"Largura (m)","Altura (m)","Profund. (m)","Centro X","Centro Y","Centro Z"};numberRow(x+8,y,w-16,names[j],component(j<3?o->colSize:o->colOff,j%3),ColliderValue,j);}}}
    if(!playerBody(*o))smallNote(x+8,y,w-16,"Auto: esfera, cápsula e cilindro reais; cone e malha usam caixa aproximada. Cápsulas e cilindros verticais.");
   }y+=7;
   if(inspectorTab==2&&!physical(*o))smallNote(x,y,w,"Este tipo de objeto não possui corpo físico.");
   auto*m=inspectorTab==3&&o->kind==11?getModel(o->modelPath,false):nullptr;
   if(m&&!m->clips.empty()){if(section(x,y,w,"Animations",3)){int idx=std::max(0,std::min(o->animClip,int(m->clips.size())-1));selectRow(x+8,y,w-16,"Clip",m->clips[idx].name,Dropdown,8);rowCheck(x+8,y,w-16,"Play no Game",o->animPlay,AnimPlay);rowCheck(x+8,y,w-16,"Loop",o->animLoop,AnimLoop);numberRow(x+8,y,w-16,"Velocidade",o->animSpeed,AnimSpeed);}y+=7;if(section(x,y,w,"Esqueleto (ossos)",4)){btn(x+6,y+3,w-12,27,"Entrar no modo Skinning",Unported,7);y+=35;}y+=7;}
   if(inspectorTab==0&&o->kind==7){if(section(x,y,w,"Camera · Perspective",5)){numberRow(x+8,y,w-16,"FOV °",o->raw.get("cameraFov").number(60),ChangeScalar,4);numberRow(x+8,y,w-16,"Near",o->raw.get("cameraNear").number(.05),ChangeScalar,5);numberRow(x+8,y,w-16,"Far / distância",o->raw.get("cameraFar").number(300),ChangeScalar,6);}y+=7;}
   if(inspectorTab==1&&section(x,y,w,"Reflexo e sombra",13)){renderInspector(x,y,w,*o);}y+=7;if(inspectorTab==1&&section(x,y,w,"Texturas e Maps",6)){textureInspector(x,y,w,*o);}y+=7;
   if(inspectorTab==3&&section(x,y,w,"Animação por keyframes",7))keyInspector(x,y,w,*o);y+=7;
   if(inspectorTab==3&&section(x,y,w,"Comportamento nativo",8))behaviorInspector(x,y,w,*o);y+=7;
   if(inspectorTab==3&&section(x,y,w,"Scripts e componentes",12))nazInspector(x,y,w,*o);
   if(inspectorTab==0&&section(x,y,w,"Organização",9)){std::string pn="Sem pai";for(auto&parent:objects)if(parent.uid==o->parent)pn=parent.name;btn(x+6,y+3,w-12,27,pn,Parent);y+=35;if(!o->parent.empty())rowCheck(x+8,y,w-16,"Seguir rotação",o->parentRotation,ParentRot);btn(x+6,y+3,w-12,28,"Criar grupo pai",NodeGroup);y+=35;}
  }
  inspectorMax=std::max(0.f,y+inspectorOffset-(p.y+p.h)+8);endClip();
 }
 const char* folderTitle(int i){const char* names[]={"Assets","models","textures","scripts","sounds","roads","worlds"};return names[std::max(0,std::min(6,i))];}
 std::vector<std::string> diskFiles;
 void refreshAssets(){diskFiles.clear();if(project<=0)return;std::string root=currentAssetDir();std::error_code ec;std::filesystem::create_directories(root,ec);for(auto i=std::filesystem::directory_iterator(root,ec);!ec&&i!=std::filesystem::directory_iterator();i.increment(ec)){if(i->is_symlink()||i->path().filename().string().empty()||i->path().filename().string()[0]=='.')continue;diskFiles.push_back(i->path().filename().string());}std::sort(diskFiles.begin(),diskFiles.end());}
 void drawAssets(){R p=logical(bottom);float w=p.w,y=p.y;rect(0,y,w,p.h,PANEL);rect(0,y,w,42,HEADER);ico(8,y+12,ix_folder,18,ACC);txt(31,y+15,"ASSETS",10,rgb(0x9a9a9a),1);float searchWidth=std::max(30.f,w-300);box(84,y+6,searchWidth,30,FIELD,BORDER,15);ico(92,y+14,ix_search,14,MUTED);txt(112,y+15,assetQuery.empty()?"Pesquisar…":fit(assetQuery,searchWidth-35,11),11,MUTED);hit(84,y+6,searchWidth,30,AssetSearch);
  float b=89+searchWidth;btn(b,y+6,66,30,"Loja",AssetStore,0,true,ix_store);ibtn(b+70,y+6,30,30,ix_folder_plus,NewFolder);ibtn(b+104,y+6,30,30,ix_refresh,Refresh);ibtn(b+138,y+6,30,30,ix_close,Assets);
  rect(0,y+42,w,30,PANEL);rect(0,y+71,w,1,BORDER);ico(9,y+49,ix_folder,16,aColor);txt(30,y+51,"Assets",11,TEXT,1);hit(6,y+43,66,28,AssetFolder,0);if(assetFolder){ico(75,y+52,ix_chevron_right,10,MUTED);box(90,y+46,80,20,surface2,BORDER,4);ctr(90,y+46,80,20,folderTitle(assetFolder),10,TEXT,1);if(!assetSubfolder.empty()){btn(175,y+44,42,26,"Voltar",AssetUp);txt(221,y+51,fit(assetSubfolder,std::max(40.f,w-345),10),10,TEXT);}}
  txt(w-110,y+51,std::to_string(diskFiles.size())+" itens",10,MUTED);ibtn(w-35,y+44,26,26,assetList?ix_grid:ix_list,AssetView);
  float tree=clamp(w*.24f,128,260),ct=y+72,foot=y+p.h-24;rect(0,ct,tree,std::max(0.f,foot-ct),rgb(0x171717));rect(tree-1,ct,1,std::max(0.f,foot-ct),BORDER);
  beginClip(dp(0,ct,tree,std::max(1.f,foot-ct)));for(int j=0;j<7;j++){float yy=ct+6+j*28;if(assetFolder==j)rect(4,yy,tree-8,27,SEL);ico(j?23:8,yy+6,ix_folder,16,j?rgb(0xd5bd77):aColor);txt(j?44:31,yy+8,folderTitle(j),11,TEXT);hit(0,yy,tree,27,AssetFolder,j);}endClip();
  beginClip(dp(tree+1,ct,w-tree-1,std::max(1.f,foot-ct)));float xx=tree+7;const char* chips[]={"Todos","Modelos","Texturas","Scripts","Sons"};for(int i=0;i<5;i++){float cw=tw(chips[i],10)+16;btn(xx,ct+7,cw,23,chips[i],AssetFolder,i==0?0:i==1?1:i==2?2:i==3?3:4,(assetFolder==i));xx+=cw+5;}btn(w-98,ct+7,91,23,"Importar",AssetImport,0,false,ix_import);
  float sy=ct+38-assetsOffset;int cols=assetList?1:std::max(1,int((w-tree-13)/95));float tileW=(w-tree-15-(cols-1)*6)/cols,tileH=assetList?29:76;int idx=0;
  auto tile=[&](const std::string&name,int icon,int action,int arg){float tx=tree+7+(idx%cols)*(tileW+6),ty=sy+(idx/cols)*(tileH+5);box(tx,ty,tileW,tileH,FIELD,BORDER,5);if(assetList){ico(tx+7,ty+6,icon,17,aColor);txt(tx+30,ty+8,fit(name,tileW-36,11),11,TEXT);}else{ico(tx+tileW/2-15,ty+8,icon,30,icon==ix_folder?rgb(0xd5bd77):aColor);ctr(tx+3,ty+44,tileW-6,23,fit(name,tileW-8,10),10,TEXT);}hit(tx,ty,tileW,tileH,action,arg);idx++;};
  if(assetFolder==0){for(int i=1;i<=6;i++)tile(folderTitle(i),ix_folder,AssetFolder,i);tile("world.json",ix_world,Environment,0);}
  else {if(assetFolder==1&&assetSubfolder.empty()){tile("Loja",ix_store,AssetStore,0);}for(int k=0;k<int(diskFiles.size());k++){auto&s=diskFiles[k];if(!assetQuery.empty()&&s.find(assetQuery)==std::string::npos)continue;std::error_code ec;int icon=std::filesystem::is_directory(currentAssetDir()+"/"+s,ec)?ix_folder:extOf(s)==".glb"?ix_model:assetType(s)==2?ix_image:ix_file;tile(s,icon,AssetModel,k);}}
  assetsMax=std::max(0.f,ct+38+((idx+cols-1)/cols)*(tileH+5)-foot);endClip();rect(0,foot,w,24,HEADER);rect(0,foot,w,1,BORDER);txt(10,foot+7,"Pastas reais do projeto",10,MUTED);
 }
 void drawEditor(){beginUi();if(scriptEditor&&!playing){drawToolbar();drawScriptWorkspace();return;}if(!compactView){R l=logical(dividerLeft),r=logical(dividerRight),b=logical(dividerBottom);rect(l.x,l.y,l.w,l.h,rgb(0x2c2c2c));rect(r.x,r.y,r.w,r.h,rgb(0x2c2c2c));rect(l.x+5,l.y+l.h/2-16,2,32,rgb(0x8e8e8e));rect(r.x+5,r.y+r.h/2-16,2,32,rgb(0x8e8e8e));if(assetsOpen){rect(b.x,b.y,b.w,b.h,rgb(0x2c2c2c));rect(b.w/2-20,b.y+6,40,2,rgb(0x8e8e8e));}
  }drawToolbar();if(!compactView){drawHierarchy();drawInspector();}R v=logical(view);
  if(!playing)drawWorkspaceTabs(v);
  if(uiEditor&&!playing){drawUICanvas();if(assetsOpen&&!compactView)drawAssets();return;}
  beginClip(view);drawWorldLabels();if(playing){drawGameUI();drawFpsControls(v);drawArenaHud(v);}
  if(!playing){const char* labels[]={"W","S","D"};int modes[]={0,2,1};for(int i=0;i<3;i++){float x=v.x+i*44;box(x+2,v.y+3,40,34,mode==modes[i]?rgb(0x4f5356):rgb(0x3c3c3c),rgb(0x262626),2);rect(x+3,v.y+4,38,1,rgb(0x606060));ctr(x,v.y,44,40,labels[i],12,WHITE,1);hit(x,v.y,44,40,SelectMode,modes[i]);}
   if(!sel()||!isLocked(*sel()))makeGizmo(true);
  }else{round(v.x+v.w-66,v.y+6,60,19,3,C{0,0,0,.55f});ctr(v.x+v.w-66,v.y+6,60,19,paused?"Pausado":"Game",11,WHITE);}
  if(graphics.fpsDisplay){round(v.x+v.w-72,v.y+28,66,20,3,C{0,0,0,.55f});ctr(v.x+v.w-72,v.y+28,66,20,std::to_string(int(measuredFPS+.5f))+" FPS",11,WHITE);}
  endClip();if(assetsOpen&&!compactView)drawAssets();
 }
 // Modal layers use native hit regions and clipping. Original geometry groups are
 // laid out as the source's expandable grid (minimum tile width 96 dp).
 R dlg(float width,float height){float w=std::min(dw()-24,width),h=std::min(dh()-24,height);return{(dw()-w)/2,(dh()-h)/2,w,h};}
 void veil(){g.flush(W,H);hits.clear();uiImages.clear();hitClip={0,0,W,H};rect(0,0,dw(),dh(),C{0,0,0,.72f});}
 void titleBox(R d,const std::string&title){box(d.x,d.y,d.w,d.h,PANEL,BORDER,4);rect(d.x,d.y,d.w,44,HEADER);txt(d.x+14,d.y+15,title,13,TEXT,1);ibtn(d.x+d.w-39,d.y+7,30,30,ix_close,Close);}
 void drawKeyboard(float y){float w=dw();rect(0,y,w,dh()-y,rgb(0x202020));std::vector<std::string> rows={"1234567890","QWERTYUIOP","ASDFGHJKL","ZXCVBNM.-"};float rh=(dh()-y-32)/4;for(int i=0;i<4;i++){float cw=std::min(42.f,(w-16)/rows[i].size()),x=(w-cw*rows[i].size())/2;for(size_t j=0;j<rows[i].size();j++){unsigned char k=rows[i][j];btn(x+j*cw+2,y+i*rh+2,cw-4,rh-4,std::string(1,k),Key,k);}}float ky=dh()-30;btn(w/2-180,ky,75,27,"Apagar",Key,8);btn(w/2-101,ky,202,27,"Espaço",Key,32);btn(w/2+105,ky,75,27,"OK",Key,13);}
 void edit(int kind,const std::string&value){editKind=kind;editText=value;keyboard=true;modal=TextBox;}
 void drawNewProject(){
  R d=dlg(420,410);if(keyboard)d={std::max(12.f,(dw()-420)/2),8,std::min(420.f,dw()-24),std::min(170.f,dh()*.47f)};box(d.x,d.y,d.w,d.h,rgb(0x121212),rgb(0x2a2a2a),15);float x=d.x+24,w=d.w-48;
  txt(x,d.y+18,"Novo projeto 3D",21,rgb(0xeeeeee),3);
  if(keyboard){txt(x,d.y+51,"Nome do projeto",12,rgb(0xcccccc),2);box(x,d.y+72,w,34,rgb(0x0b0b0b),rgb(0x9a9a9a),8);txt(x+10,d.y+83,fit(projectDraft+"|",w-20,14,2),14,WHITE,2);menuButton(d.x+d.w-132,d.y+116,108,36,"Concluir",Key,true,13);drawKeyboard(dh()*.50f);return;}
  // Scroll-free compact variant for landscape, matches the original dialog hierarchy.
  float y=d.y+50;float gap=d.h<340?9:15;txt(x,y,fit("Uma nova cena, pronta para começar.",w,12,2),12,rgb(0x9a9a9a),2);y+=17;txt(x,y,fit("Os dados são salvos no seu celular, sem arquivos HTML.",w,11,2),11,rgb(0x9a9a9a),2);y+=gap+14;
  txt(x,y,"Template",12,rgb(0xececec),2);y+=18;box(x,y,w,32,rgb(0x0b0b0b),rgb(0x333333),8);txt(x+10,y+10,templateChoice==2?"Depósito 07 · Arena FPS":templateChoice==1?"FPS · player e controles de toque":"Projeto vazio",12,WHITE,2);ico(x+w-23,y+9,ix_chevron_down,14,MUTED);hit(x,y,w,32,Template);y+=32+gap;txt(x,y,"Nome do projeto",12,rgb(0xececec),2);y+=17;box(x,y,w,35,rgb(0x0b0b0b),rgb(0x333333),8);txt(x+10,y+11,projectDraft.empty()?"Meu universo":fit(projectDraft,w-20,13,2),13,projectDraft.empty()?MUTED:WHITE,2);hit(x,y,w,35,EditName,1);y+=35+gap;
  if(y+38<d.y+d.h-48){box(x,y,w,35,rgb(0x121212),rgb(0x333333),8);ico(x+11,y+8,ix_model,18,rgb(0xcfcfcf));txt(x+36,y+11,templateChoice==2?"Mapa texturizado · Treino FPS":templateChoice?"Projeto 3D · FPS":"Projeto 3D · Cena vazia",12,rgb(0xcfcfcf),2);}
  menuButton(d.x+d.w-234,d.y+d.h-48,100,36,"Cancelar",Close,false);menuButton(d.x+d.w-125,d.y+d.h-48,108,36,"Criar projeto",Create,true);
 }
 struct GeomOpt{const char* name;int icon;int kind;};
 std::vector<std::pair<std::string,std::vector<GeomOpt>>> geomGroups(){
 return {{"Organização",{{"Empty / Pivô",ix_empty,6}}},{"UI Interface",{{"Joystick",ix_joystick,80},{"Slider",ix_slider,81},{"Touch Area",ix_touch,82},{"Painel",ix_panel,83},{"Imagem / Sprite",ix_image,84},{"Menu pronto (painel + botões)",ix_panel,85},{"Título",ix_text,86},{"Barra de vida",ix_slider,87},{"Mira",ix_touch,88},{"Inventário",ix_panel,89},{"Texto",ix_text,90},{"Botão",ix_button,91}}},{"UI 3D (no mundo)",{{"Texto 3D",ix_text,100},{"Barra 3D (vida em cima)",ix_slider,101},{"Placa com texto",ix_cube,102}}},{"Câmera",{{"Perspective Camera",ix_camera,7}}},{"Primitivos",{{"Cubo",ix_cube,0},{"Esfera",ix_sphere,1},{"Cápsula",ix_capsule,4},{"Cilindro",ix_cylinder,5},{"Cone",ix_cone,3},{"Plano",ix_plane,2},{"Água com ondas",ix_plane,30}}},{"Sound",{{"Sound Player",ix_speaker,12},{"Audio Listener",ix_ear,13}}},{"Terreno (gerar)",{{"Montanhas",ix_cube,40},{"Colinas",ix_cube,41},{"Ilha + água",ix_plane,42},{"Vale com rio",ix_plane,43},{"Cânion",ix_cube,44},{"Planície",ix_plane,45},{"Dunas",ix_plane,46},{"Vulcão",ix_cube,47}}},{"Efeitos (Partículas)",{{"Fogo",ix_sparkle,60},{"Fumaça",ix_sparkle,61},{"Explosão",ix_sparkle,62},{"Explosão pequena",ix_sparkle,63},{"Faíscas",ix_sparkle,64},{"Chuva",ix_sparkle,65},{"Neve",ix_sparkle,66},{"Poeira",ix_sparkle,67},{"Sangue",ix_sparkle,68},{"Magia",ix_sparkle,69},{"Portal",ix_sparkle,70},{"Fumaça da arma",ix_sparkle,71},{"Impacto de bala",ix_sparkle,72},{"Vapor / névoa",ix_sparkle,73},{"Folhas caindo",ix_sparkle,74},{"Vaga-lumes",ix_sparkle,75}}},{"Lights",{{"Sun Light",ix_sun,8},{"Pontual Light",ix_bulb,9},{"Directional Light",ix_light_dir,10}}}};
 }
 void drawGeometry(){R d=dlg(590,600);titleBox(d,"Adicionar à cena");geometryToolbar(d);float top=d.y+112;beginClip(dp(d.x,top,d.w,std::max(1.f,d.y+d.h-top)));float x=d.x+10,y=top+4-geometryOffset,w=d.w-20;auto groups=geomGroups();int count=0;for(int i=0;i<int(groups.size());i++){std::vector<GeomOpt> items;for(auto&o:groups[i].second)if((geometryCategory==-1||geomFilter(o.kind)==geometryCategory)&&matchText(std::string(o.name)+" "+groups[i].first,geometryQuery))items.push_back(o);if(items.empty())continue;count+=items.size();bool open=!(geometryFold&(1<<i))||!geometryQuery.empty()||geometryCategory!=-1;rect(x,y,w,25,rgb(0x3e3e3e));ico(x+5,y+8,open?ix_chevron_down:ix_chevron_right,10,MUTED);txt(x+21,y+6,fit(groups[i].first+" ("+std::to_string(items.size())+")",w-29,11.5),11.5,TEXT,1);hit(x,y,w,27,GeomFold,i);y+=28;if(open){int cols=std::max(1,int((w-12+6)/102));float cw=(w-16-(cols-1)*6)/cols;int k=0;for(auto&o:items){float xx=x+8+(k%cols)*(cw+6),yy=y+(k/cols)*69;box(xx,yy,cw,63,PANEL,BORDER,3);ico(xx+cw/2-12,yy+7,o.icon,24,aColor);ctr(xx+2,yy+30,cw-4,27,fit(o.name,cw-8,10.5f),10.5f,TEXT);hit(xx,yy,cw,63,GeomItem,o.kind);k++;}y+=((k+cols-1)/cols)*69;}y+=5;}if(!count)smallNote(x+3,y,w-6,"Nenhum elemento encontrado.");geometryMax=std::max(0.f,y+geometryOffset-d.y-d.h+5);endClip();}
 std::vector<std::string> skyImages;
 std::vector<std::string> choiceItems(){if(dropdown==224)return scriptChoices();if(dropdown==225)return nazTargetChoices();if(dropdown==228)return nazApiChoices();if(dropdown==229)return buttonStyles();if(dropdown==226||dropdown==227)return uiChoices(dropdown);if(dropdown==210)return{"Todos os objetos","Grupos e pivôs","Geometria e modelos","Câmeras e luzes","Áudio","UI 3D","Efeitos","UI Interface"};if(dropdown==211)return{"Ordem original","Ordenar por nome","Recolher filhos","Expandir filhos","Agrupamento automático: "+std::string(worldRoot.get("nativeAutoGroups").boolean(true)?"ON":"OFF")};if(dropdown==212)return{"Tudo","Geometria","UI 2D e 3D","Câmeras e luzes","Partículas","Áudio"};if(dropdown>=220&&dropdown<=223)return uiChoices(dropdown);if(dropdown>=215&&dropdown<220)return extendedChoices(dropdown);if(dropdown==202){std::vector<std::string> r;for(auto&x:skyImages)r.push_back(x.empty()?"Céu procedural":std::filesystem::path(x).filename().string());return r;}if(dropdown>=100)return moreChoices(dropdown);if(dropdown==1)return{"Padrão · mapas/luzes","Água estilizada","Metal polido estilizado","Toon estilizado","Vidro transparente","Espelho / cromado"};if(dropdown==2)return{"Normal (clássico)","Filament (realista, só este objeto)"};if(dropdown==3)return{"Basic","Standard"};if(dropdown==4)return{"0","1","2","3","4","5","6","7"};if(dropdown==5)return{"Sem física","Estático","Dinâmico"};if(dropdown==6)return{"Sem colisão","Auto (forma primitiva)","Caixa","Esfera","Cápsula","Cilindro","Malha (caixa aprox.)"};if(dropdown==7)return{"Rigidbody","CharacterBody"};if(dropdown==8&&sel()){auto*m=getModel(sel()->modelPath,false);std::vector<std::string> r;if(m)for(auto&c:m->clips)r.push_back(c.name);return r;}return{};}
 int choicePage=0;
 int choiceRows(){return std::max(1,std::min(7,int((dh()-24-95-((dropdown==215||dropdown==216)?32:0))/33)));}
 void drawChoice(){auto list=choiceItems();bool filePick=dropdown==215||dropdown==216;R d=dlg(360,55+std::min(choiceRows(),int(list.size()))*33+40+(filePick?32:0));titleBox(d,dropdown==226?"Formato do botão":dropdown==227?"Estilo do joystick":dropdown==228?"API NAZ · inserir na função":dropdown==229?"Estilo do HUD":"Selecionar");if(filePick)btn(d.x+10,d.y+45,d.w-20,28,"Procurar nas pastas…",ImportExtraFile);for(int j=0;j<choiceRows()&&choicePage*choiceRows()+j<int(list.size());j++){float y=d.y+49+j*33+(filePick?32:0);int i=choicePage*choiceRows()+j;if(dropdown==226||dropdown==227||dropdown==229){int active=dropdown==229&&sel()?fpsHudStyle(*sel()):uiItem()?(dropdown==227?joystickStyle(*uiItem()):buttonStyle(*uiItem())):-1;box(d.x+10,y,d.w-20,30,i==active?rgb(0x294b69):rgb(0x273341),i==active?ACC:rgb(0x445264));R p=dp(d.x+20,y+3,46,24);C fc=rgb(0x375b78),ec=rgb(0x91cde5);if(dropdown==227){p=shapeRect(p,2);drawControlShape(p,i==1?1:2,i==2?C{.1f,.2f,.3f,.3f}:fc,ec,D(1));float x=p.x+p.w/2,z=p.y+p.h/2;if(i==2)g.circle(x,z,p.w*.35f,ec,false);if(i==3){g.line(x-p.w*.39f,z,x+p.w*.39f,z,ec,D(1));g.line(x,z-p.h*.39f,x,z+p.h*.39f,ec,D(1));}drawControlShape({x-p.w*.14f,z-p.h*.14f,p.w*.28f,p.h*.28f},i==1?1:2,ec,ec,0);}else drawControlShape(p,i,fc,ec,D(1.2f));txt(d.x+78,y+9,list[i],12,TEXT);if(i==active)ico(d.x+d.w-30,y+7,ix_check,16,rgb(0x8bd0ff));hit(d.x+10,y,d.w-20,30,Choose,i);}else btn(d.x+10,y,d.w-20,30,list[i],Choose,i);}if(list.size()>size_t(choiceRows())){btn(d.x+10,d.y+d.h-36,65,28,"Anterior",ImportPage,-1);btn(d.x+d.w-75,d.y+d.h-36,65,28,"Próximo",ImportPage,1);}}
 void drawModelStore(){R d=dlg(690,600);titleBox(d,"Loja · Modelos 3D");float top=d.y+48,body=d.h-85;int cols=std::max(2,int((d.w-16)/110)),rows=std::max(1,int(body/94)),per=cols*rows;float cw=(d.w-20-(cols-1)*6)/cols;assetPage=std::min(assetPage,std::max(0,(int(catalog.size())-1)/per));for(int i=0;i<per&&assetPage*per+i<int(catalog.size());i++){int k=assetPage*per+i;float x=d.x+10+(i%cols)*(cw+6),y=top+(i/cols)*94;box(x,y,cw,90,FIELD,BORDER,4);std::string name=baseName(catalog[k]);auto t=thumbnail("proton-thumbs/"+name+".jpg");if(t)image(dp(x+cw/2-28,y+4,56,56),"proton-thumbs/"+name+".jpg");else ico(x+cw/2-16,y+16,ix_model,32,aColor);ctr(x+2,y+61,cw-4,25,fit(name,cw-7,10),10,TEXT);hit(x,y,cw,90,AssetModel,k,1);}
 btn(d.x+10,d.y+d.h-32,74,26,"Anterior",ImportPage,-1);ctr(d.x+92,d.y+d.h-32,d.w-184,26,std::to_string(assetPage+1)+"/"+std::to_string(std::max(1,(int(catalog.size())+per-1)/per)),11,MUTED);btn(d.x+d.w-84,d.y+d.h-32,74,26,"Próximo",ImportPage,1);}
 void drawImport(){R d=dlg(580,600);titleBox(d,importModelMode?"Importar assets":"Importar projeto");float x=d.x+10,w=d.w-20;
  btn(x,d.y+48,60,27,"Voltar",ImportUp);btn(x+64,d.y+48,76,27,"Interno",ImportRoot);
  txt(x+145,d.y+56,fit(importFolder,w-148,11),11,TEXT);
  float y=d.y+82;txt(x,y+1,importModelMode?(importApplyMode==1?"PNG / JPG / WEBP":importApplyMode==0?"WAV / OGG / MP3 / M4A":"GLB · texturas · áudio · scripts"):"ZIP / JSON da Proton",11,MUTED);
  if(!importPermission){btn(x+w-144,y-5,144,26,"Permitir acesso",ImportPerm);y+=31;}else y+=20;
  if(importModelMode&&importApplyMode<0&&importFolder!=importRoot){btn(x,y,w,28,"Importar pasta (arquivos compatíveis)",ImportFolderAll,0,true,ix_import);y+=34;}
  int rows=std::max(1,int((d.y+d.h-38-y)/31));importPage=std::min(importPage,std::max(0,(int(imports.size())-1)/rows));
  if(imports.empty()){txt(x+3,y+8,fit(importStatus,w-6,12),12,TEXT);}else for(int j=0;j<rows&&importPage*rows+j<int(imports.size());j++){int k=importPage*rows+j;float yy=y+j*31;box(x,yy,w,28,FIELD,BORDER);ico(x+5,yy+5,importDirs[k]?ix_folder:assetType(imports[k])==2?ix_image:ix_file,17,importDirs[k]?rgb(0xd5bd77):aColor);txt(x+29,yy+8,fit(std::filesystem::path(imports[k]).filename().string(),w-53,12),12,TEXT);if(importDirs[k])ico(x+w-21,yy+7,ix_chevron_right,13,MUTED);hit(x,yy,w,28,ImportItem,k);}
  btn(x,d.y+d.h-32,78,26,"Atualizar",ImportRefresh);ctr(x+84,d.y+d.h-32,std::max(1.f,w-222),26,std::to_string(imports.size())+" itens · "+std::to_string(importPage+1)+"/"+std::to_string(std::max(1,(int(imports.size())+rows-1)/rows)),10,MUTED);btn(d.x+d.w-144,d.y+d.h-32,66,26,"Anterior",ImportPage,-1);btn(d.x+d.w-73,d.y+d.h-32,63,26,"Próximo",ImportPage,1);}
 void drawParentPicker(){R d=dlg(390,600);titleBox(d,"Definir objeto pai");auto list=parentOptions();btn(d.x+12,d.y+48,d.w-24,30,"Sem pai (raiz)",ParentItem,-1);int rows=std::max(1,int((d.h-120)/32));parentPage=std::min(parentPage,std::max(0,(int(list.size())-1)/rows));for(int j=0;j<rows&&parentPage*rows+j<int(list.size());j++){int i=list[parentPage*rows+j];btn(d.x+12,d.y+82+j*32,d.w-24,29,objects[i].name,ParentItem,i,false,objectIcon(objects[i].kind));}btn(d.x+10,d.y+d.h-33,75,27,"Anterior",ParentPage,-1);btn(d.x+d.w-85,d.y+d.h-33,75,27,"Próximo",ParentPage,1);}
 void drawOverlays(){if(!modal&&!importing&&!parentPicker)return;veil();if(importing){drawImport();return;}if(parentPicker){drawParentPicker();return;}if(modal==NewProject){drawNewProject();return;}if(modal==Geometry){drawGeometry();return;}if(modal==ChoiceBox){drawChoice();return;}if(modal==ComponentsBox){drawNazComponents();return;}if(modal==ModelStore){drawModelStore();return;}
  if(modal==TextBox){float w=std::min(420.f,dw()-24),x=(dw()-w)/2;R d={x,8,w,dh()*.45f};titleBox(d,editKind==1?"Renomear objeto":editKind==2?"Pesquisar assets":editKind==3?"Nova pasta":editKind==4?"Renomear projeto":editKind==5?"Novo arquivo .naz":editKind==6?"Buscar no script":editKind==20?"Pesquisar hierarquia":editKind==21?"Pesquisar elemento":"Editar valor");box(x+12,59,w-24,39,FIELD,ACC);txt(x+21,73,fit(editText+"|",w-42,15),15,WHITE);btn(x+w-99,107,88,28,"Salvar",EditCommit,0,true);drawKeyboard(dh()*.50f);return;}
  if(modal==ColorBox){R d=dlg(310,220);titleBox(d,"Color");for(int j=0;j<18;j++){C cols[]={rgb(0xffffff),rgb(0xe1e1e1),rgb(0x909090),rgb(0x333333),rgb(0x111111),rgb(0xff4a4a),rgb(0xffb04a),rgb(0xf3e04c),rgb(0x89cf5d),rgb(0x35b570),rgb(0x41b2c9),rgb(0x408de9),rgb(0x6e5de3),rgb(0xa762c3),rgb(0xf18aca),rgb(0x6d4b31),rgb(0x997a64),rgb(0xd6a985)};float x=d.x+12+(j%6)*((d.w-24)/6),y=d.y+53+(j/6)*43;box(x,y,(d.w-24)/6-4,39,cols[j],BORDER);hit(x,y,(d.w-24)/6-4,39,Choose,j);}return;}
  if(modal==SettingsBox){drawGraphics();return;}
  if(modal==ExportBox){R d=dlg(450,180);titleBox(d,"Exportar projeto Android experimental");txt(d.x+12,d.y+58,"Exportar os arquivos do projeto Proton (.zip)",12,TEXT);btn(d.x+12,d.y+90,d.w-24,32,"Exportar ZIP",Export,1,true,ix_download);txt(d.x+12,d.y+137,"Exportação de APK de jogo ainda não migrada.",11,MUTED);return;}
  if(modal==ConsoleBox){R d=dlg(560,600);titleBox(d,"Console");int n=std::max(1,int((d.h-90)/21));int start=std::max(0,int(logs.size())-n);for(int i=start;i<int(logs.size());i++)txt(d.x+14,d.y+55+(i-start)*21,fit(logs[i],d.w-28,12),12,TEXT);btn(d.x+12,d.y+d.h-34,86,27,"Limpar",ClearConsole);return;}
  if(modal==ProjectContext||modal==ObjectContext){bool pr=modal==ProjectContext;R d=dlg(pr?245:430,pr?177:230);titleBox(d,pr?fit(projectName(contextIndex),d.w-50,15,3):"Organizar objeto");if(pr){btn(d.x+10,d.y+49,d.w-20,32,"Renomear",ProjectRename);btn(d.x+10,d.y+85,d.w-20,32,"Criar backup",ProjectBackup);btn(d.x+10,d.y+121,d.w-20,32,"Deletar",ProjectDelete);}else{float x=d.x+10,y=d.y+49,w=(d.w-26)/2;btn(x,y,w,31,"Renomear",ContextRename);btn(x+w+6,y,w,31,"Duplicar",ContextDuplicate);y+=36;btn(x,y,w,31,"Definir pai",Parent);btn(x+w+6,y,w,31,"Criar grupo pai",NodeGroup);y+=36;btn(x,y,w,31,sel()&&isLocked(*sel())?"Desbloquear":"Bloquear",NodeLock);btn(x+w+6,y,w,31,"Centralizar",NodeFocus);y+=36;btn(x,y,w,31,sel()&&sel()->visible?"Ocultar":"Mostrar",NodeVisibility,selected);btn(x+w+6,y,w,31,"Excluir",ContextDelete);}return;}
  if(modal==DeleteConfirm){R d=dlg(360,178);titleBox(d,home?"Excluir projeto?":"Excluir objeto?");txt(d.x+14,d.y+53,fit(home?projectName(contextIndex):(sel()?sel()->name:"Objeto"),d.w-28,14,3),14,WHITE,3);txt(d.x+14,d.y+78,"Esta ação não pode ser desfeita.",12,TEXT);if(home)txt(d.x+14,d.y+96,"A cena e os assets locais serão removidos.",11,MUTED);btn(d.x+12,d.y+132,(d.w-30)/2,34,"Cancelar",Close);float bx=d.x+d.w/2+3,bw=(d.w-30)/2;box(bx,d.y+132,bw,34,rgb(0x8b3541),rgb(0xda7783),5);ctr(bx,d.y+132,bw,34,"Excluir",12,WHITE,3);hit(bx,d.y+132,bw,34,Confirm);return;}
  if(modal==NotPorted){R d=dlg(375,140);titleBox(d,"Proton Native");txt(d.x+13,d.y+57,"Este recurso ainda não foi migrado para C++.",12,TEXT);btn(d.x+d.w-94,d.y+d.h-39,82,28,"OK",Close);return;}
 }
 void closeOverlay(){importing=parentPicker=false;keyboard=false;modal=None;}
 void duplicateObject(){if(!sel()||playing)return;if(objects.size()>=maxObjs){message("Limite de objetos");return;}checkpoint();Obj copy=*sel();copy.id=nextId++;copy.uid=makeUid();copy.name+=" (cópia)";copy.p.x+=.75f;objects.push_back(copy);selected=int(objects.size())-1;dirty=true;modal=None;message("Objeto duplicado");}
 void deleteObject(int index){if(playing||index<0||index>=int(objects.size()))return;checkpoint();std::string id=objects[index].uid;for(auto&o:objects)if(o.parent==id)o.parent.clear();objects.erase(objects.begin()+index);selected=-1;inspectorOffset=0;dirty=true;message("Objeto excluído");}
 void backHome(){if(!saveNaz(true))return;audio.stopAll();compactView=false;if(playing)play();if(dirty&&!save()){message("Erro ao salvar");return;}unloadProject();home=true;readProjects();homeOffset=0;modal=None;}
 void choose(int i){if(modal==ChoiceBox&&dropdown==228){nazApiInsert(i);return;}if(modal==ChoiceBox&&dropdown==229){modal=None;if(sel()&&!playing&&playerBody(*sel())&&i>=0&&i<4){checkpoint();sel()->raw["playerHudStyle"]=i;dirty=true;}return;}if(modal==ChoiceBox&&(dropdown==226||dropdown==227)){uiChoose(dropdown,i);return;}if(modal==ChoiceBox&&dropdown==225){chooseNazTarget(i);return;}if(modal==ChoiceBox&&dropdown==224){attachScript(i);return;}if(modal==ChoiceBox&&dropdown==210){hierarchyCategory=std::max(-1,std::min(6,i-1));hierarchyOffset=0;rootOpen=geoOpen=uiOpen=true;modal=None;return;}if(modal==ChoiceBox&&dropdown==211){if(i==0)sortHierarchy=false;else if(i==1)sortHierarchy=true;else if(i==2){for(auto&o:objects)collapsedParents.insert(o.uid);}else if(i==3)collapsedParents.clear();else if(i==4){worldRoot["nativeAutoGroups"]=!worldRoot.get("nativeAutoGroups").boolean(true);dirty=true;}hierarchyOffset=0;hierarchyVelocity=0;modal=None;return;}if(modal==ChoiceBox&&dropdown==212){geometryCategory=i-1;geometryOffset=0;modal=Geometry;return;}if(modal==ChoiceBox&&dropdown>=220&&dropdown<=223){uiChoose(dropdown,i);return;}if(modal==ChoiceBox&&dropdown>=215&&dropdown<220){extendedChoose(dropdown,i);return;}if(dropdown==202&&modal==ChoiceBox){if(i>=0&&i<int(skyImages.size())){auto p=skyImages[i];if(!p.empty()&&p.front()=='/'){std::string dest="textures/"+std::filesystem::path(p).filename().string();auto data=pio::read(p,24*1024*1024);if(data.empty()||!pio::safePath(dest)||!pio::write(projectDir(project)+"/assets/"+dest,data)){message("Falha ao copiar imagem");modal=None;return;}p=dest;}worldRoot["environment"]["skyTexture"]=p;dirty=true;}modal=None;return;}if(dropdown>=100&&modal==ChoiceBox){graphChoice(i);return;}if(!sel()||playing){modal=None;return;}auto&o=*sel();checkpoint();if(modal==ColorBox){const unsigned vals[]={0xffffff,0xe1e1e1,0x909090,0x333333,0x111111,0xff4a4a,0xffb04a,0xf3e04c,0x89cf5d,0x35b570,0x41b2c9,0x408de9,0x6e5de3,0xa762c3,0xf18aca,0x6d4b31,0x997a64,0xd6a985};if(i>=0&&i<18){o.tint=rgb(vals[i]);o.tintCustom=true;}dirty=true;modal=None;return;}
  switch(dropdown){case 1:{const char* a[]={"default","water","metal","toon","glass","mirror"};if(i>=0&&i<6)o.raw["surface"]=a[i];break;}case 2:if(i==1){modal=NotPorted;return;}o.raw["renderer"]="normal";break;case 3:o.material=i==0?"basic":"standard";break;case 4:o.layer=std::max(0,std::min(7,i));break;case 5:o.physics=i==0?"none":i==1?"static":"dynamic";o.dynamic=i==2;if(i>0&&o.collision=="none")o.collision="auto";break;case 6:{const char* modes[]={"none","auto","box","sphere","capsule","cylinder","mesh"};if(i>=0&&i<7)o.collision=playerBody(o)&&i>0?"capsule":modes[i];break;}case 7:o.bodyMode=i?"characterbody":"rigidbody";break;case 8:o.animClip=i;break;}dirty=true;modal=None;
 }
 const char* scalarName(int k){const char* a[]={"","intensity","range","mass","cameraFov","cameraNear","cameraFar"};return a[std::min(6,std::max(0,k))];}
 float scalarDefault(int k){const float a[]={0,1,10,1,60,.05f,300};return a[std::min(6,std::max(0,k))];}
 void applyEdit(){std::string val=editText;keyboard=false;modal=None;if(editKind==5){createNaz(val);return;}if(editKind==6){nazQuery=val;nazFindNext();return;}if(editKind==20){hierarchyQuery=editText;hierarchyOffset=0;return;}if(editKind==21){geometryQuery=editText;geometryOffset=0;modal=Geometry;return;}if(extendedEdit())return;if(editKind==280){try{keyTime=clamp(std::stof(editText),0,600);}catch(...){message("Tempo inválido");}return;}if(envEdit()||worldFxEdit()||applyUiEdit())return;if(editKind==2){assetQuery=val;assetsOffset=0;return;}if(editKind==3){if(val.empty()||!pio::safePath(val)||val.find('/')!=std::string::npos){message("Nome inválido");return;}std::string f=currentAssetDir()+"/"+val;std::error_code ec;std::filesystem::create_directories(f,ec);if(ec)message("Erro ao criar pasta");else{refreshAssets();message("Pasta criada");}return;}if(editKind==4){if(!val.empty()){pio::atomic(projectDir(contextIndex)+"/.name",val);readProjects();}return;}if(!sel()||playing)return;auto&o=*sel();if(editKind==1){if(!val.empty()){checkpoint();o.name=val;dirty=true;}return;}try{size_t end=0;float v=std::stof(val,&end);if(end!=val.size()||!std::isfinite(v))throw 0;checkpoint();if(editKind>=100&&editKind<=108){int j=editKind-100;auto before=states(objects);component(values(o,j/3),j%3)=clamp(v,j/3==2?.001f:-10000,10000);parentSync(objects,before);}else if(editKind==110)o.mask=std::max(0,std::min(255,int(v)));else if(editKind==111)o.restitution=clamp(v,0,1);else if(editKind==112)o.animSpeed=clamp(v,0,5);else if(editKind>=120&&editKind<126){int j=editKind-120;component(j<3?o.colSize:o.colOff,j%3)=j<3?clamp(v,.02f,1000):clamp(v,-1000,1000);}else if(editKind>=131&&editKind<=136){int k=editKind-130;v=k==4?clamp(v,20,140):k==5?clamp(v,.01,20):k==6?clamp(v,10,5000):k==3?clamp(v,.05f,100000):clamp(v,0,100000);o.raw[scalarName(k)]=double(v);}else if(editKind>=140&&editKind<=144){int k=editKind-140;o.raw[playerParamKey(k)]=double(playerParamClamp(k,v));}else if(editKind>=137&&editKind<=139){int k=editKind-137;o.raw[k==0?"friction":k==1?"pushForce":"playerSpeed"]=double(clamp(v,k==2?.1f:0,k==0?2:k==1?5000:20));}dirty=true;}catch(...){message("Valor inválido");}}
 void keyInput(int k){std::string&v=modal==NewProject?projectDraft:editText;if(k==13){if(modal==NewProject)keyboard=false;else applyEdit();return;}if(k==8){if(!v.empty()){size_t i=v.size()-1;while(i>0&&(static_cast<unsigned char>(v[i])&0xc0)==0x80)i--;v.resize(i);}}else if(k>=32&&k<127&&v.size()<60){if(editKind>=100&&(editKind<230||(editKind>=250&&editKind<281)||(editKind>=310&&editKind<=316)||(editKind>=400&&editKind<=402)||(editKind>=412&&editKind<=414)||(editKind>=420&&editKind<=421)||(editKind>=430&&editKind<=438))&&modal==TextBox&&((k<'0'||k>'9')&&k!='-'&&k!='.'))return;char c=char(k);if((editKind<100||editKind==410)&&c>='A'&&c<='Z'&&!v.empty()&&v.back()!=' ')c+=32;v+=c;}}
 void dispatch(Hit h){int cmd=h.cmd,arg=h.arg,aux=h.aux;if(cmd==No)return;
  switch(cmd){
   case Close:closeOverlay();return;
   case New:projectDraft="";templateChoice=0;keyboard=false;modal=NewProject;return;
   case Template:templateChoice=(templateChoice+1)%3;return;
   case Create:modal=None;keyboard=false;if(templateChoice==2)createArenaProject(projectDraft);else create(projectDraft.empty()?"Meu universo":projectDraft,templateChoice==1);return;
   case ArenaAim:arenaAimToggle();return;
   case ArenaReload:arenaReload();return;
   case ArenaRetry:arenaRetry();return;
   case ArenaFire:arenaFire();return;
   case Import:beginImport(false);return;
   case Open:load(arg);assetsOpen=false;refreshAssets();return;
   case Back:backHome();return;
   case ComponentMenu:if(sel()&&!playing)modal=ComponentsBox;return;
   case AttachScript:if(sel()&&!playing)scriptPicker();return;
   case AddGeometry:if(!playing){modal=Geometry;geometryOffset=0;geometryCategory=uiEditor?1:-1;geometryQuery.clear();geometryFold=(1<<1)|(1<<2)|(1<<5)|(1<<6)|(1<<7);}return;
   case HierarchySearch:edit(20,hierarchyQuery);return;
   case HierarchyClear:hierarchyQuery.clear();hierarchyCategory=-1;hierarchyOffset=hierarchyVelocity=0;rootOpen=geoOpen=uiOpen=true;return;
   case HierarchyOrganize:if(!playing)organizeHierarchy();return;
   case HierarchyScroll:return;
   case HierarchyFilter:dropdown=210;choicePage=0;modal=ChoiceBox;return;
   case HierarchyFold:hierarchyFold^=1<<arg;return;
   case GeometrySearch:edit(21,geometryQuery);return;
   case GeometryClear:geometryQuery.clear();geometryOffset=0;return;
   case GeometryFilter:dropdown=212;choicePage=0;modal=ChoiceBox;return;
   case GeometryTab:geometryCategory=arg;geometryOffset=0;return;
   case InspectorTab:inspectorTab=arg;inspectorOffset=0;return;
   case NodeVisibility:nodeVisibility(arg);if(modal==ObjectContext)modal=None;return;
   case NodeContext:objectContext(arg);return;
   case NodeLock:nodeLock();return;
   case NodeFocus:focusSelection();return;
   case NodeGroup:groupSelection();return;
   case CompactView:if(!uiEditor||playing){compactView=!compactView;layout();}return;
   case WorkspaceTab:switchWorkspace(arg);return;
   case NazNew:if(scriptEditor){nazCreateLanguage=arg;edit(5,arg?"ScriptJava":"ScriptCpp");}return;
   case NazFile:if(arg>=0&&arg<int(nazFiles.size()))openNaz(nazFiles[arg]);return;
   case NazSave:saveNaz(true);return;
   case NazValidate:validateNaz();return;
   case NazBind:pickNazTarget();return;
   case NazKeyboard:nazKeyboard=!nazKeyboard;nazShowCursor();return;
   case NazKey:nazKey(arg);return;
   case NazTool:nazTool(arg);return;
   case PlayerHudStyle:if(sel()&&playerBody(*sel())&&!playing){dropdown=229;choicePage=0;modal=ChoiceBox;}return;
   case NazLinkEditor:modal=None;setScriptEditor(true);return;
   case NazOpenAttached:if(sel()&&arg>=0&&arg<int(sel()->raw.get("scripts").a.size()))openNaz(sel()->raw.get("scripts").a[arg].str());return;
   case Save:message(playing?"Pare o Play para salvar":save()?"Cena salva":"Erro ao salvar");return;
   case Assets:assetsOpen=!assetsOpen;if(assetsOpen)refreshAssets();return;
   case Unported:modal=NotPorted;return;
   case Play:if(!playing)play();else {paused=false;audio.paused(false);}return;
   case Pause:if(playing){paused=!paused;fpsMotion.jumpBuffer=0;resetGameTouch();audio.paused(paused);}return;
   case Stop:if(playing)play();return;
   case Settings:settingsOffset=0;modal=SettingsBox;return;
   case SettingsTab:settingsTab=std::max(0,std::min(3,arg));settingsOffset=0;return;
   case GraphicsWarm:warmGeometry();return;
   case GraphicsDiskClear:meshDisk.clear();message("Malhas em disco limpas; seus projetos foram mantidos");return;
   case GraphicsStress:stressScene();return;
   case GraphDropdown:dropdown=arg;choicePage=0;modal=ChoiceBox;return;
   case GraphToggle:graphToggle(arg);return;
   case EnvToggle:{const char*k=envBool(arg);worldRoot["environment"][k]=!worldRoot.get("environment").get(k).boolean(envBoolDefault(arg));dirty=true;return;}
   case EnvValue:{auto e=envNumbers(arg);edit(200+arg,num(worldRoot.get("environment").get(e.key).number(e.def)));return;}
   case EnvColor:edit(230+arg,worldRoot.get("environment").get(envColorKey(arg)).str(envColorDefault(arg)).substr(1));return;
   case GraphicsScene:realismScene();return;
   case GraphicsCache:clearModels();message("Cache de modelos limpo");return;
   case SkyImage:skyImages.clear();skyImages.push_back("");{std::error_code ec;for(auto&i:std::filesystem::recursive_directory_iterator(projectDir(project)+"/assets",ec)){if(ec)break;if(!i.is_regular_file()||i.is_symlink())continue;std::string p=i.path().extension().string();std::transform(p.begin(),p.end(),p.begin(),[](unsigned char c){return std::tolower(c);});if(p==".png"||p==".jpg"||p==".jpeg")skyImages.push_back(i.path().lexically_relative(projectDir(project)+"/assets").generic_string());if(skyImages.size()>=100)break;}for(auto&i:std::filesystem::directory_iterator(downloadDir(),ec)){if(ec)break;if(!i.is_regular_file()||i.is_symlink())continue;auto p=i.path().extension().string();std::transform(p.begin(),p.end(),p.begin(),[](unsigned char c){return std::tolower(c);});if(p==".png"||p==".jpg"||p==".jpeg")skyImages.push_back(i.path().string());if(skyImages.size()>=100)break;}}dropdown=202;choicePage=0;modal=ChoiceBox;return;
   case Export:if(arg){modal=None;exportProject();}else modal=ExportBox;return;
   case Undo:restore(false);return;
   case Redo:restore(true);return;
   case Duplicate:case ContextDuplicate:duplicateObject();return;
   case Diagnose:log(perfSummary());log(cacheSummary());message(perfSummary());return;
   case Console:modal=ConsoleBox;return;
   case ResetCam:yaw=40;pitch=25;dist=9;focus={0,0,0};modal=None;return;
   case ToggleGizmo:showGizmo=!showGizmo;return;
   case ToggleSky:worldRoot["environment"]["skyEnabled"]=!worldRoot.get("environment").get("skyEnabled").boolean(true);dirty=true;return;
   case Root:rootOpen=!rootOpen;return;
   case Geo:geoOpen=!geoOpen;return;
   case UIBranch:uiOpen=!uiOpen;return;
   case UiNode:if(!playing){setUiEditor(true);uiSelected=arg;selected=-1;envSelected=false;inspectorOffset=0;inspectorTab=0;}return;
   case UiDelete:deleteUI(arg);return;
   case UiFold:if(arg>=0&&arg<int(worldRoot.get("ui").a.size())){auto id=worldRoot.get("ui").a[arg].get("id").str();if(!foldedPanels.erase(id))foldedPanels.insert(id);}return;
   case UiParent:uiOpenChoice(220);return;
   case UiMoveOrder:moveUIOrder(arg);return;
   case UiDuplicate:duplicateUI();return;
   case UiAction:uiOpenChoice(221+arg);return;
   case UiEdit:editUI(arg);return;
   case UiToggle:if(!playing){int i=aux?arg:uiSelected;auto&v=worldRoot["ui"].a;if(i>=0&&i<int(v.size())){checkpoint();v[i]["visible"]=!v[i].get("visible").boolean(true);dirty=true;}}return;
   case Node:if(!playing&&arg>=0&&arg<int(objects.size())){setUiEditor(false);uiSelected=-1;if(selected!=arg||envSelected){inspectorTab=0;inspectorOffset=0;}selected=arg;envSelected=false;}return;
   case NodeFold:if(arg>=0&&arg<int(objects.size())){auto id=objects[arg].uid;if(!collapsedParents.erase(id))collapsedParents.insert(id);}return;
   case DeleteNode:if(!playing){contextIndex=arg;modal=DeleteConfirm;}return;
   case Environment:if(!playing)setUiEditor(false);uiSelected=-1;envSelected=true;selected=-1;inspectorOffset=0;return;
   case SelectMode:mode=arg;return;
   case EditName:if(modal==NewProject){keyboard=true;return;}if(sel()&&!playing)edit(1,sel()->name);return;
   case Section:sectionFold^=1<<arg;return;
   case ColorPick:if(!playing&&sel())modal=ColorBox;return;
   case Dropdown:if(sel()&&!playing){dropdown=arg;choicePage=0;modal=ChoiceBox;}return;
   case Choose:choose(arg);return;
   case Parent:if(sel()&&!playing){parentPage=0;modal=None;parentPicker=true;}return;
   case AssetFolder:assetFolder=std::max(0,std::min(6,arg));assetSubfolder.clear();assetsOffset=0;refreshAssets();return;
   case AssetUp:assetSubfolder=std::filesystem::path(assetSubfolder).parent_path().generic_string();assetsOffset=0;refreshAssets();return;
   case AssetSearch:edit(2,assetQuery);return;
   case AssetStore:if(!playing){modal=ModelStore;assetPage=0;}return;
   case AssetView:assetList=!assetList;assetsOffset=0;return;
   case AssetImport:if(!playing)beginImport(true);return;
   case Refresh:refreshAssets();return;
   case NewFolder:edit(3,"");return;
   case AssetModel:if(playing)return;if(aux&&arg>=0&&arg<int(catalog.size())){modal=None;addModel(catalog[arg]);refreshAssets();}else if(!aux&&arg>=0&&arg<int(diskFiles.size())){std::string p=currentAssetDir()+"/"+diskFiles[arg];std::error_code ec;if(std::filesystem::is_directory(p,ec)){assetSubfolder+=(assetSubfolder.empty()?"":"/")+diskFiles[arg];assetsOffset=0;refreshAssets();}else if(extOf(p)==".glb")importModelFile(p);else if(isNaz(p))openNaz(std::filesystem::path(p).lexically_relative(nazBase()).generic_string());else message("Arquivo: "+diskFiles[arg]);}return;
   case ImportItem:selectImportItem(arg);return;
   case ImportUp:importUp();return;
   case ImportRoot:importRoot=externalRoot();importFolder=importRoot;scanImports();return;
   case ImportFolderAll:importWholeFolder();return;
   case ImportExtraFile:beginImport(true,extraMode,materialSlot);return;
   case PlayerActivate:modal=None;activatePlayer();return;
   case PhysicsLab:modal=None;physicsLab();return;
   case GrabObject:toggleGrab();return;
   case PlayerJump:requestPlayerJump();return;
   case PlayerSprint:togglePlayerSprint();return;
   case PlayerCrouch:togglePlayerCrouch();return;
   case ImportPerm:storagePermission();return;
   case ImportRefresh:scanImports();return;
   case ImportPage:if(importing)importPage=std::max(0,importPage+arg);else if(modal==ModelStore)assetPage=std::max(0,assetPage+arg);else if(modal==ChoiceBox)choicePage=std::max(0,std::min(std::max(0,(int(choiceItems().size())-1)/choiceRows()),choicePage+arg));return;
   case ParentPage:parentPage=std::max(0,parentPage+arg);return;
   case ParentItem:if(sel()&&!playing){checkpoint();sel()->parent=arg<0?"":objects[arg].uid;sel()->parentRotation=true;dirty=true;}parentPicker=false;return;
   case GeomFold:geometryFold^=1<<arg;return;
   case GeomItem:if(arg>=100&&arg<=102&&!playing){createWorldLabel(arg-100);modal=None;return;}if(arg<0){modal=NotPorted;return;}if(!playing){if(arg>=80&&arg<92){addUI(arg-80);modal=None;return;}if(arg>=30){uiSelected=-1;createWorldFx(arg);modal=None;envSelected=false;inspectorOffset=0;return;}uiSelected=-1;add(arg);if(sel()){sel()->tint=WHITE;sel()->tintCustom=true;}modal=None;envSelected=false;inspectorOffset=0;inspectorTab=0;}return;
   case Key:keyInput(arg);return;
   case EditCommit:applyEdit();return;
   case ClearConsole:logs.clear();return;
   case ContextRename:if(sel())edit(1,sel()->name);return;
   case ContextDelete:contextIndex=selected;modal=DeleteConfirm;return;
   case ProjectRename:edit(4,projectName(contextIndex));return;
   case ProjectOptions:if(home&&arg>0){contextIndex=arg;modal=ProjectContext;}return;
   case ProjectDelete:if(home){if(arg>0)contextIndex=arg;modal=DeleteConfirm;}return;
   case ProjectBackup:{std::string root=projectDir(contextIndex),dest=downloadDir()+"/Proton-Backup-"+std::to_string(contextIndex)+"-"+std::to_string(time(nullptr))+".zip";modal=None;if(pio::zipDirectory(root,dest))message("Backup salvo em Downloads");else{message("Permita acesso aos arquivos");storagePermission();}return;}
   case Confirm:modal=None;if(home){if(contextIndex>0){message(deleteProject(contextIndex)?"Projeto excluído":"Falha ao excluir projeto");contextIndex=-1;}}else deleteObject(contextIndex);return;
  }
  auto*o=sel();if(!o||playing)return;
  switch(cmd){case AudioChoose:extraPicker(0);break;
   case AudioPreview:previewAudio();break;
   case AudioToggle:{checkpoint();const char*k=arg?"soundAutoplay":"soundLoop";o->raw[k]=!o->raw.get(k).boolean(true);dirty=true;break;}
   case AudioValue:if(arg==3){dropdown=217;choicePage=0;modal=ChoiceBox;}else{const char*a[]={"soundVolume","soundInner","soundRange"};edit(400+arg,num(o->raw.get(a[arg]).number(arg==2?10:1)));}break;
   case LabelEdit:edit(410+arg,o->raw.get("worldLabel").get(arg==0?"text":"color").str(arg==0?"Texto":"#ffffff"));break;
   case LabelValue:if(arg==3){checkpoint();auto&j=o->raw["worldLabel"];j["occlude"]=!j.get("occlude").boolean(true);dirty=true;}else edit(412+arg,num(o->raw.get("worldLabel").get(labelKey(arg)).number(1)));break;
   case BehaviorPick:inspectorTab=3;inspectorOffset=0;dropdown=218;choicePage=0;modal=ChoiceBox;break;
   case BehaviorValue:if(arg==2){dropdown=219;choicePage=0;modal=ChoiceBox;}else edit(420+arg,num(o->raw.get("nativeBehavior").get(arg==0?"speed":"amplitude").number(1)));break;
   case TextureChoose:extraPicker(1,arg);break;
   case RemoveScript:removeScript(arg);break;
   case MaterialParam:edit(430+arg,num(o->raw.get(materialKey(arg)).number(materialDefault(arg))));break;
   case MaterialFlag:{checkpoint();const char*k=arg==2?"doubleSided":arg==1?"receiveShadow":"castShadow";o->raw[k]=!o->raw.get(k).boolean(arg!=2);dirty=true;break;}
case WorldFxValue:{auto f=worldFxField(arg);edit(250+arg,num(o->raw.get(f).number(worldFxDefault(arg))));break;}
   case WorldFxToggle:{const char*k=arg?"particlePlay":"particleLoop";checkpoint();o->raw[k]=!o->raw.get(k).boolean(true);dirty=true;break;}
   case CheckActive:checkpoint();o->visible=!o->visible;dirty=true;break;
   case Vec:if(isLocked(*o)){message("Transformação bloqueada");break;}edit(100+arg*3+aux,num(component(values(*o,arg),aux)));break;
   case ResetVec:{if(isLocked(*o))break;checkpoint();auto before=states(objects);values(*o,arg)=arg==2?V3{1,1,1}:V3{};parentSync(objects,before);dirty=true;break;}
   case PhysicsMask:edit(110,std::to_string(o->mask));break;
   case Restitution:edit(111,num(o->restitution));break;
   case ChangeScalar:edit(130+arg,num(o->raw.get(scalarName(arg)).number(scalarDefault(arg))));break;
   case PlayerParam:edit(140+arg,num(playerParamValue(*o,arg)));break;
   case PlayerHudToggle:checkpoint();o->raw["playerHud"]=!o->raw.get("playerHud").boolean(true);dirty=true;break;
   case PhysicsParam:edit(137+arg,num(o->raw.get(arg==0?"friction":arg==1?"pushForce":"playerSpeed").number(arg==0?.45:arg==1?240:3.2)));break;
   case ColliderCustom:checkpoint();o->customCollider=!o->customCollider;dirty=true;break;
   case ColliderValue:edit(120+arg,num(component(arg<3?o->colSize:o->colOff,arg%3)));break;
   case ParentRot:checkpoint();o->parentRotation=!o->parentRotation;dirty=true;break;
   case AnimPlay:checkpoint();o->animPlay=!o->animPlay;dirty=true;break;
   case AnimLoop:checkpoint();o->animLoop=!o->animLoop;dirty=true;break;
   case AnimSpeed:edit(112,num(o->animSpeed));break;
   case KeyBase:defineKeyBase();break;
   case KeyTime:edit(280,num(keyTime));break;
   case KeyRecord:recordKey();break;
   case KeyApply:applyKeyPose(false);break;
   case KeyRestore:applyKeyPose(true);break;
   case KeyDelete:deleteKey();break;
   case KeyLoop:checkpoint();o->raw["keyAnims"]["Poses"]["loop"]=!o->raw.get("keyAnims").get("Poses").get("loop").boolean();dirty=true;break;
   case KeySelect:{auto&keys=o->raw.get("keyAnims").get("Poses").get("keys").a;if(arg>=0&&arg<int(keys.size())){keyTime=keys[arg].get("t").number();applyKeyPose(false);}break;}
   case KeyClip:{checkpoint();auto&clips=o->raw.get("keyAnims").o;auto current=o->raw.get("keyAnimAuto").str();if(clips.empty()){o->raw["keyAnims"]["Giro"]=pj::parse(R"json({"keys":[{"t":0,"r":[0,0,0]},{"t":2,"r":[0,360,0]}],"loop":true,"ease":false,"speed":1})json");o->raw["keyAnimAuto"]="Giro";}else{auto it=clips.find(current);if(it==clips.end()||++it==clips.end())it=clips.begin();o->raw["keyAnimAuto"]=it->first;}dirty=true;break;}
   case KeyPlay:{auto&clips=o->raw.get("keyAnims").o;if(!clips.empty()){checkpoint();o->raw["keyAnimAuto"]=o->raw.get("keyAnimAuto").str().empty()?clips.begin()->first:"";dirty=true;}break;}
  }
 }
 void tap(float x,float y){Hit h=findHit(x,y);if(h.cmd!=No){dispatch(h);return;}if(modal||importing||parentPicker||home||playing)return;if(view.inside(x,y)){if(uiEditor){uiSelected=-1;inspectorOffset=0;return;}int best=-1;float score=D(24)*D(24);for(int i=0;i<int(objects.size());i++){if(objects[i].kind==2||!objects[i].visible)continue;float xx,yy;if(screen(objects[i].p,xx,yy)){float d=(x-xx)*(x-xx)+(y-yy)*(y-yy);if(d<score){score=d;best=i;}}}uiSelected=-1;selected=best;envSelected=false;inspectorOffset=0;}}
 double monotonic(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
 // Android pointer IDs remain stable even when pointer indices are reordered.
 // Each finger owns its control until released, regardless of press order.
 enum class GameRole{Ignore,Joystick,Look,Slider,Button,Jump,Fire,Command};
 struct GameFinger{GameRole role=GameRole::Ignore;int ui=-1;Hit hit{};float x=0,y=0,startX=0,startY=0;bool moved=false;};
 std::map<int,GameFinger> gameFingers;int joystickFinger=-1,lookFinger=-1;bool fpsPreviousCompact=false;
 void resetGameTouch(){arenaRun.held=false;gameFingers.clear();joystickFinger=lookFinger=-1;joystickX=joystickY=0;uiPressed.clear();uiDragging=-1;lookDrag=false;}
 void gameDown(int id,float x,float y){
  if(gameFingers.count(id))return;GameFinger f;f.x=f.startX=x;f.y=f.startY=y;auto h=findHit(x,y);
  if(h.cmd==ArenaFire&&arenaEnabled()){f.role=GameRole::Fire;arenaRun.held=true;arenaFire();}else if(h.cmd==PlayerJump){f.role=GameRole::Jump;requestPlayerJump();}else if(h.cmd!=No){f.role=GameRole::Command;f.hit=h;}
  else if(view.inside(x,y)){int i=pickUI(x,y);f.ui=i;auto type=i>=0?worldRoot.get("ui").a[i].get("type").str():"";
   if(type=="button"){if(worldRoot.get("ui").a[i].get("action").str()=="jump"){f.role=GameRole::Jump;requestPlayerJump();uiPressed.insert(i);}else{f.role=GameRole::Button;uiPressed.insert(i);}}
   else if(!paused&&type=="joystick"&&joystickFinger<0){f.role=GameRole::Joystick;joystickFinger=id;setJoystickAt(i,x,y);}
   else if(!paused&&type=="slider"){f.role=GameRole::Slider;auto r=uiScreen(i);uiRuntime[i]=clamp((x-r.x)/std::max(1.f,r.w),0,1);}
   else if(!paused&&type!="joystick"&&lookFinger<0){f.role=GameRole::Look;lookFinger=id;}
  }gameFingers.emplace(id,f);
 }
 void gameMove(int id,float x,float y){auto it=gameFingers.find(id);if(it==gameFingers.end())return;auto&f=it->second;float dx=x-f.x,dy=y-f.y;f.x=x;f.y=y;if(hypotf(x-f.startX,y-f.startY)>D(8))f.moved=true;
  if(paused)return;
  if(f.role==GameRole::Joystick&&id==joystickFinger){if(f.ui>=0&&uiVisible(f.ui))setJoystickAt(f.ui,x,y);else joystickX=joystickY=0;}
  else if(f.role==GameRole::Look&&id==lookFinger)fpsLook(dx,dy);
  else if(f.role==GameRole::Slider&&f.ui>=0&&uiVisible(f.ui)){auto r=uiScreen(f.ui);uiRuntime[f.ui]=clamp((x-r.x)/std::max(1.f,r.w),0,1);}
 }
 void gameUp(int id,float x,float y){auto it=gameFingers.find(id);if(it==gameFingers.end())return;GameFinger f=it->second;gameFingers.erase(it);if(id==joystickFinger){joystickFinger=-1;joystickX=joystickY=0;}if(id==lookFinger)lookFinger=-1;
  if(f.role==GameRole::Fire){arenaRun.held=false;for(auto&g:gameFingers)if(g.second.role==GameRole::Fire)arenaRun.held=true;}
  if(f.role==GameRole::Jump&&f.ui>=0)uiPressed.erase(f.ui);
  if(f.role==GameRole::Button){uiPressed.erase(f.ui);if(!f.moved&&f.ui>=0&&uiVisible(f.ui)&&uiControlInside(f.ui,x,y))activateUIButton(f.ui);}
  else if(f.role==GameRole::Command&&!f.moved){auto h=findHit(x,y);if(h.cmd==f.hit.cmd&&h.arg==f.hit.arg&&h.aux==f.hit.aux){dispatch(h);if(!playing||paused||modal||importing||parentPicker)resetGameTouch();}}
 }
 bool gameMotion(AInputEvent*e,int raw,int act,size_t n){
  if(act==AMOTION_EVENT_ACTION_CANCEL){fpsMotion.jumpBuffer=0;resetGameTouch();return true;}
  if(!n)return true;
  if(act==AMOTION_EVENT_ACTION_MOVE){for(size_t i=0;i<n;i++)gameMove(AMotionEvent_getPointerId(e,i),AMotionEvent_getX(e,i)/ratio,AMotionEvent_getY(e,i)/ratio);return true;}
  size_t i=(unsigned(raw)>>8)&255;if(i>=n)i=0;
  int id=AMotionEvent_getPointerId(e,i);float x=AMotionEvent_getX(e,i)/ratio,y=AMotionEvent_getY(e,i)/ratio;
  if(act==AMOTION_EVENT_ACTION_DOWN){resetGameTouch();gameDown(id,x,y);}
  else if(act==AMOTION_EVENT_ACTION_POINTER_DOWN)gameDown(id,x,y);
  else if(act==AMOTION_EVENT_ACTION_POINTER_UP||act==AMOTION_EVENT_ACTION_UP){gameUp(id,x,y);if(act==AMOTION_EVENT_ACTION_UP)resetGameTouch();}
  return true;
 }
 bool inputEvent(AInputEvent*e){
  if(AInputEvent_getType(e)==AINPUT_EVENT_TYPE_KEY){int k=AKeyEvent_getKeyCode(e);if(AKeyEvent_getAction(e)!=AKEY_EVENT_ACTION_UP)return false;if(k==AKEYCODE_BACK){if(keyboard){keyboard=false;if(modal==TextBox)closeOverlay();return true;}if(modal||importing||parentPicker){closeOverlay();return true;}if(scriptEditor&&!playing){if(nazKeyboard)nazKeyboard=false;else switchWorkspace(0);return true;}if(uiEditor&&!playing&&!home){setUiEditor(false);return true;}if(compactView&&!home){compactView=false;layout();return true;}if(!home){backHome();return true;}return false;}
#ifdef __ANDROID__
   if(scriptEditor&&!playing&&!modal&&nazKeyboard){int m=AKeyEvent_getMetaState(e);bool shift=(m&AMETA_SHIFT_ON)!=0;if(k>=AKEYCODE_A&&k<=AKEYCODE_Z)nazKey((shift?'A':'a')+k-AKEYCODE_A);else if(k>=AKEYCODE_0&&k<=AKEYCODE_9)nazKey('0'+k-AKEYCODE_0);else if(k==AKEYCODE_DEL)nazKey(8);else if(k==AKEYCODE_FORWARD_DEL)nazKey(1009);else if(k==AKEYCODE_SPACE)nazKey(32);else if(k==AKEYCODE_ENTER)nazKey(13);else if(k==AKEYCODE_TAB)nazKey(9);else if(k==AKEYCODE_DPAD_LEFT)nazKey(1000);else if(k==AKEYCODE_DPAD_RIGHT)nazKey(1001);else if(k==AKEYCODE_DPAD_UP)nazKey(1002);else if(k==AKEYCODE_DPAD_DOWN)nazKey(1003);else if(k==AKEYCODE_MOVE_HOME)nazKey(1004);else if(k==AKEYCODE_MOVE_END)nazKey(1005);else if(k==AKEYCODE_PERIOD)nazKey(shift?'>':'.');else if(k==AKEYCODE_COMMA)nazKey(shift?'<':',');else if(k==AKEYCODE_MINUS)nazKey(shift?'_':'-');else if(k==AKEYCODE_EQUALS)nazKey(shift?'+':'=');else if(k==AKEYCODE_LEFT_BRACKET)nazKey(shift?'{':'[');else if(k==AKEYCODE_RIGHT_BRACKET)nazKey(shift?'}':']');else if(k==AKEYCODE_SEMICOLON)nazKey(shift?':':';');else if(k==AKEYCODE_APOSTROPHE)nazKey(shift?'"':39);else if(k==AKEYCODE_SLASH)nazKey(shift?'?':'/');else if(k==AKEYCODE_BACKSLASH)nazKey(shift?'|':92);return true;}
   if(keyboard){if(k>=AKEYCODE_A&&k<=AKEYCODE_Z)keyInput('A'+k-AKEYCODE_A);else if(k>=AKEYCODE_0&&k<=AKEYCODE_9)keyInput('0'+k-AKEYCODE_0);else if(k==AKEYCODE_DEL)keyInput(8);else if(k==AKEYCODE_SPACE)keyInput(32);else if(k==AKEYCODE_ENTER)keyInput(13);else if(k==AKEYCODE_PERIOD)keyInput('.');else if(k==AKEYCODE_MINUS)keyInput('-');return true;}
#endif
   return false;}
  if(AInputEvent_getType(e)!=AINPUT_EVENT_TYPE_MOTION||ratio<=0)return false;int raw=AMotionEvent_getAction(e),act=raw&AMOTION_EVENT_ACTION_MASK;size_t n=AMotionEvent_getPointerCount(e);if((playing&&!modal&&!importing&&!parentPicker)||!gameFingers.empty())return gameMotion(e,raw,act,n);if(!n)return true;float x=AMotionEvent_getX(e,0)/ratio,y=AMotionEvent_getY(e,0)/ratio;if(scriptEditor&&!playing&&!modal&&!importing&&!parentPicker)return nazMotion(act,x,y);
  if(act==AMOTION_EVENT_ACTION_DOWN){hierarchyVelocity=0;hierarchyLastDrag=monotonic();touchX=lastX=x;touchY=lastY=y;pressTime=monotonic();drag=false;pinch=0;pinching=false;dragGroup=dragAxis=gizmoAxis=-1;dragPanel=0;gestureVertical=false;editStarted=false;uiResize=false;uiDragging=-1;lookDrag=false;Hit h=findHit(x,y);inViewport=!home&&!modal&&!importing&&!parentPicker&&view.inside(x,y)&&h.cmd==No;
   if(modal==Geometry)dragPanel=9;else if(modal==SettingsBox)dragPanel=11;else if(modal||importing||parentPicker){}else if(home)dragPanel=8;else if(dividerLeft.inside(x,y))dragPanel=1;else if(dividerRight.inside(x,y))dragPanel=2;else if(assetsOpen&&!compactView&&dividerBottom.inside(x,y))dragPanel=3;else if(y<D(40)&&x<W/2-D(65))dragPanel=4;else if(y<D(40)&&x>W/2+D(65))dragPanel=5;else if(h.cmd==HierarchyScroll){dragPanel=12;hierarchyJump(y);drag=true;}else if(left.inside(x,y))dragPanel=6;else if(right.inside(x,y))dragPanel=7;else if(assetsOpen&&!compactView&&bottom.inside(x,y))dragPanel=10;
   if(!home&&!modal&&!importing&&!parentPicker&&!playing&&!uiEditor&&sel()){
    if(h.cmd==Vec&&!isLocked(*sel())){dragGroup=h.arg;dragAxis=h.aux;}
    if(inViewport&&showGizmo&&sel()->visible&&!isLocked(*sel()))gizmoAxis=pickGizmo(x,y);
   }}  if(act==AMOTION_EVENT_ACTION_DOWN&&inViewport&&gizmoAxis<0){uiDragging=pickUI(x,y);if(!playing&&uiEditor&&uiSelected>=0&&uiArea().inside(x,y)){R r=uiScreen(uiSelected);if(fabsf(x-r.x-r.w)<=D(10)&&fabsf(y-r.y-r.h)<=D(10)){uiDragging=uiSelected;uiResize=true;}}if(uiDragging>=0){if(!playing){if(uiSelected!=uiDragging){inspectorTab=0;inspectorOffset=0;}uiSelected=uiDragging;selected=-1;envSelected=false;}else moveUI(x,y,0,0);}else if(playing)lookDrag=true;}

  else if(act==AMOTION_EVENT_ACTION_POINTER_DOWN){drag=true;pinch=0;pinching=false;dragGroup=dragAxis=gizmoAxis=-1;}
  else if(act==AMOTION_EVENT_ACTION_MOVE){if(n>=2&&inViewport&&playing){float x2=AMotionEvent_getX(e,1)/ratio,y2=AMotionEvent_getY(e,1)/ratio;if(uiDragging>=0)moveUI(x,y,x-lastX,y-lastY);if(pinching)fpsLook(x2-panX,y2-panY);panX=x2;panY=y2;pinching=true;drag=true;}else if(n>=2&&inViewport&&uiEditor){drag=true;pinching=true;}else if(n>=2&&inViewport){float x2=AMotionEvent_getX(e,1)/ratio,y2=AMotionEvent_getY(e,1)/ratio;float d=hypotf(x-x2,y-y2),cx=(x+x2)/2,cy=(y+y2)/2;if(pinch>1&&d>1){panViewport(cx-panX,cy-panY);dist=clamp(dist*pinch/d,1.2,100);}panX=cx;panY=cy;pinch=d;pinching=true;drag=true;}else{
    float dx=(x-lastX)/U,dy=(y-lastY)/U;if(!drag&&fabsf(x-touchX)+fabsf(y-touchY)>D(4)){drag=true;gestureVertical=fabsf(y-touchY)>fabsf(x-touchX);}
    if(drag){
     if(dragPanel==1){hierarchyWidth=clamp(logical(left).w+dx,100,std::max(100.f,dw()-logical(right).w-174));layout();}
     else if(dragPanel==2){inspectorWidth=clamp(logical(right).w-dx,100,std::max(100.f,dw()-logical(left).w-174));layout();}
     else if(dragPanel==3){assetsHeight=clamp(logical(bottom).h-dy,85,std::max(85.f,dh()-155));layout();}
     else if(dragPanel==4)toolbarLeftOffset=clamp(toolbarLeftOffset-dx,0,toolbarLeftMax);
     else if(dragPanel==5)toolbarOffset=clamp(toolbarOffset-dx,0,toolbarMax);
     else if(dragPanel==6)dragHierarchy(dy);
     else if(dragPanel==12)hierarchyJump(y);
     else if(dragPanel==7){if(dragGroup>=0&&!gestureVertical&&sel()&&!playing){if(!editStarted){checkpoint();editStarted=true;mode=dragGroup;}change(dragGroup,dragAxis,dx*(dragGroup==1?1.1f:dragGroup==2?.018f:.034f));}else inspectorOffset=clamp(inspectorOffset-dy,0,inspectorMax);}
     else if(dragPanel==8)homeOffset=clamp(homeOffset-dy,0,homeMax);
     else if(dragPanel==9)geometryOffset=clamp(geometryOffset-dy,0,geometryMax);
     else if(dragPanel==10)assetsOffset=clamp(assetsOffset-dy,0,assetsMax);
     else if(dragPanel==11)settingsOffset=clamp(settingsOffset-dy,0,settingsMax);
     else if(gizmoAxis>=0&&inViewport&&sel()&&!playing)dragGizmo(x-lastX,y-lastY);
     else if(inViewport&&uiDragging>=0)moveUI(x,y,x-lastX,y-lastY);
     else if(inViewport&&playing&&lookDrag)fpsLook(x-lastX,y-lastY);
     else if(inViewport&&!pinching&&!uiEditor){yaw+=dx*.68f;pitch=clamp(pitch+dy*.54f,-65,85);}
    }}
   lastX=x;lastY=y;}
  else if(act==AMOTION_EVENT_ACTION_UP){if(dragPanel==6&&monotonic()-hierarchyLastDrag>.09)hierarchyVelocity=0;if(dragPanel>=1&&dragPanel<=3&&drag)savePanelPrefs();if(!drag&&fabsf(x-touchX)+fabsf(y-touchY)<D(8)){auto h=findHit(x,y);if(monotonic()-pressTime>.48&&h.cmd==Open){contextIndex=h.arg;modal=ProjectContext;}else if(monotonic()-pressTime>.48&&h.cmd==Node){objectContext(h.arg);}else if(monotonic()-pressTime>.48&&h.cmd==HierarchyFilter){dropdown=211;choicePage=0;modal=ChoiceBox;}else if(uiDragging>=0&&inViewport){if(playing&&uiScreen(uiDragging).inside(x,y))activateUIButton(uiDragging);}else if(gizmoAxis<0)tap(x,y);}drag=false;pinch=0;uiDragging=-1;uiResize=false;joystickX=joystickY=0;uiPressed.clear();dragGroup=dragAxis=gizmoAxis=-1;dragPanel=0;}
  else if(act==AMOTION_EVENT_ACTION_CANCEL){hierarchyVelocity=0;if(dragPanel>=1&&dragPanel<=3)savePanelPrefs();pinch=0;drag=false;uiDragging=-1;uiResize=false;joystickX=joystickY=0;uiPressed.clear();dragGroup=dragAxis=gizmoAxis=-1;dragPanel=0;}return true;
 }
