// Editor hierarchy: preserve original scene IDs and custom parent links.
 // Automatic groups are actual empty transform parents for loose leaves.
 std::string hierarchyQuery,geometryQuery;int hierarchyCategory=-1,geometryCategory=-1,hierarchyFold=0;
 bool compactView=false,sortHierarchy=false;std::set<std::string> collapsedUI;
 std::string folded(std::string s)const{for(char&c:s)if((unsigned char)c<128)c=char(std::tolower((unsigned char)c));return s;}
 bool matchText(const std::string&s,const std::string&q)const{return q.empty()||folded(s).find(folded(q))!=std::string::npos;}
 int category(const Obj&o){if(o.raw.get("worldLabel").t==J::Obj)return 4;if(o.kind==6)return 0;if(o.kind==7||o.kind>=8&&o.kind<=10)return 2;if(o.kind==12||o.kind==13)return 3;if(o.kind==14)return 5;return 1;}
 const char* categoryLabel(int i){const char*a[]={"Grupos / pivôs","Geometria","Câmeras / luzes","Áudio","UI 3D","Efeitos"};return a[std::max(0,std::min(5,i))];}
 int categoryIcon(int i){const int a[]={ix_folder,ix_cube,ix_bulb,ix_audio,ix_text,ix_sparkle};return a[std::max(0,std::min(5,i))];}
 bool objMatch(int idx)const{if(idx<0||idx>=int(objects.size()))return false;auto&o=objects[idx];return matchText(o.name+" "+o.type,hierarchyQuery);}
 struct HierarchyRow{int idx,depth;bool children;};
 std::vector<HierarchyRow> hierarchyRows;
 int hierarchyRowsDrawn=0;float hierarchyTop=0,hierarchyBottom=0,hierarchyVelocity=0;double hierarchyLastDrag=0;
 bool hierarchyRowVisible(float y,float h=26)const{return y+h>hierarchyTop&&y<hierarchyBottom;}
 // One parent-index pass plus one traversal; imported cyclic references are
 // detached only in the display graph, never edited. No repeated full scans.
 void buildHierarchyRows(){
  int n=int(objects.size());hierarchyRows.clear();hierarchyRows.reserve(n);
  std::unordered_map<std::string,int> ids;ids.reserve(n*2+1);for(int i=0;i<n;i++)ids.emplace(objects[i].uid,i);
  std::vector<int> parent(n,-1);for(int i=0;i<n;i++){auto f=ids.find(objects[i].parent);if(f!=ids.end()&&f->second!=i)parent[i]=f->second;}
  std::vector<unsigned char> mark(n);std::vector<int> path;for(int i=0;i<n;i++)if(!mark[i]){int j=i;path.clear();while(j>=0&&!mark[j]){mark[j]=1;path.push_back(j);j=parent[j];}if(j>=0&&mark[j]==1)parent[j]=-1;for(int k:path)mark[k]=2;}
  std::vector<std::vector<int>> children(n);std::vector<int> roots;roots.reserve(n);
  for(int i=0;i<n;i++)if(parent[i]>=0)children[parent[i]].push_back(i);else roots.push_back(i);
  std::vector<std::string> names;if(sortHierarchy){names.reserve(n);for(auto&o:objects)names.push_back(folded(o.name));auto cmp=[&](int a,int b){return names[a]<names[b];};std::stable_sort(roots.begin(),roots.end(),cmp);for(auto&v:children)if(v.size()>1)std::stable_sort(v.begin(),v.end(),cmp);}
  if(hierarchyCategory>=0){std::vector<int> flat;for(int i=0;i<n;i++)if(category(objects[i])==hierarchyCategory&&objMatch(i))flat.push_back(i);if(sortHierarchy)std::stable_sort(flat.begin(),flat.end(),[&](int a,int b){return names[a]<names[b];});for(int i:flat)hierarchyRows.push_back({i,0,false});return;}
  std::vector<unsigned char> matched(n,hierarchyQuery.empty()?1:0);if(!hierarchyQuery.empty()){std::vector<int> walk=roots;for(size_t i=0;i<walk.size();i++)for(int c:children[walk[i]])walk.push_back(c);for(auto i=walk.rbegin();i!=walk.rend();++i){int j=*i;matched[j]=matched[j]||objMatch(j);if(matched[j]&&parent[j]>=0)matched[parent[j]]=1;}}
  std::vector<std::pair<int,int>> stack;for(auto i=roots.rbegin();i!=roots.rend();i++)stack.emplace_back(*i,0);
  while(!stack.empty()){auto [i,depth]=stack.back();stack.pop_back();if(!matched[i])continue;bool child=!children[i].empty();hierarchyRows.push_back({i,depth,child});if(child&&(!collapsedParents.count(objects[i].uid)||!hierarchyQuery.empty()))for(auto j=children[i].rbegin();j!=children[i].rend();++j)stack.emplace_back(*j,depth+1);}
 }
 int autoBucket(const Obj&o)const{if(o.kind==6||playerBody(o)||o.bodyMode=="characterbody")return -1;if(o.raw.get("worldLabel").t==J::Obj)return 4;if(o.raw.get("nativeTerrain").boolean(false))return 6;if(o.kind==11)return 1;if(o.kind==7||o.kind>=8&&o.kind<=10)return 2;if(o.kind==12||o.kind==13)return 3;if(o.kind==14)return 5;if(o.kind<=5||o.kind==15)return 0;return -1;}
 int existingAutoGroup(int bucket)const{for(int i=0;i<int(objects.size());i++)if(objects[i].kind==6&&objects[i].raw.get("nativeAutoGroup").integer(-1)==bucket&&objects[i].parent.empty())return i;return -1;}
 int organizeLoose(bool force=false,bool history=true,int reserve=0){
  if(playing||home||(!force&&!worldRoot.get("nativeAutoGroups").boolean(true)))return 0;
  static const char* names[]={"Primitivos","Modelos","Luzes e câmeras","Áudio","UI 3D","Efeitos","Terrenos"};
  std::set<std::string> parents;for(auto&o:objects)if(!o.parent.empty())parents.insert(o.parent);
  std::array<std::vector<int>,7> buckets;int loose=0;for(int i=0;i<int(objects.size());i++){auto&o=objects[i];int b=autoBucket(o);if(b>=0&&o.parent.empty()&&!parents.count(o.uid)){buckets[b].push_back(i);loose++;}}
  if(!force&&loose<24&&std::none_of(objects.begin(),objects.end(),[](const Obj&o){return o.raw.get("nativeAutoGroup").integer(-1)>=0;}))return 0;
  int changed=0;bool saved=false;
  for(int b=0;b<7;b++){auto&v=buckets[b];if(v.empty())continue;int g=existingAutoGroup(b);if(g<0&&(v.size()<2||objects.size()+size_t(reserve)>=maxObjs))continue;
   if(history&&!saved){checkpoint();saved=true;}
   if(g<0){Obj o;o.id=nextId++;o.uid=makeUid();o.kind=6;o.type="empty";o.name=std::string("Grupo · ")+names[b];o.raw["editorGroup"]=true;o.raw["nativeAutoGroup"]=b;o.p={};for(int i:v)o.p=o.p+objects[i].p;o.p=o.p*(1.f/v.size());objects.push_back(std::move(o));g=int(objects.size())-1;collapsedParents.insert(objects[g].uid);}
   std::string id=objects[g].uid;for(int i:v){objects[i].parent=id;objects[i].parentRotation=true;changed++;}
  }if(changed){dirty=true;lastHierarchySelection.clear();}return changed;
 }
 void organizeHierarchy(){int n=organizeLoose(true,true);message(n?std::to_string(n)+" objetos organizados em grupos":"Nenhum objeto solto para agrupar");}
 void autoParentNew(Obj&o){if(!worldRoot.get("nativeAutoGroups").boolean(true))return;int b=autoBucket(o);if(b<0)return;int g=existingAutoGroup(b);if(g>=0){o.parent=objects[g].uid;o.parentRotation=true;}}
 void dragHierarchy(float dy){float d=-dy*1.75f;hierarchyOffset=clamp(hierarchyOffset+d,0,hierarchyMax);double t=monotonic(),dt=t-hierarchyLastDrag;hierarchyLastDrag=t;if(dt>.001&&dt<.12)hierarchyVelocity=clamp(float(d/dt),-2400,2400);else hierarchyVelocity=0;}
 void tickHierarchyScroll(float dt){if(dragPanel==6||dragPanel==12||fabsf(hierarchyVelocity)<8||dt<=0)return;float old=hierarchyOffset;hierarchyOffset=clamp(hierarchyOffset+hierarchyVelocity*dt,0,hierarchyMax);hierarchyVelocity*=expf(-8*dt);if(hierarchyOffset==old||hierarchyOffset<=0||hierarchyOffset>=hierarchyMax)hierarchyVelocity=0;}
 void hierarchyJump(float worldY){float h=std::max(1.f,hierarchyBottom-hierarchyTop),thumb=std::max(22.f,h*h/(h+hierarchyMax));float pos=clamp((worldY/U-hierarchyTop-thumb*.5f)/std::max(1.f,h-thumb),0,1);hierarchyOffset=pos*hierarchyMax;hierarchyVelocity=0;}
 bool isLocked(const Obj&o)const{return o.raw.get("editorLocked").boolean(false);}
 void focusSelection(){if(!sel())return;focus=sel()->p;auto b=bounds(*sel());float size=std::max({fabsf(b.h.x),fabsf(b.h.y),fabsf(b.h.z),.5f});dist=clamp(size*4.0f,2.0f,100.f);modal=None;message("Objeto centralizado");}
 void groupSelection(){if(playing||!sel()||objects.size()>=maxObjs)return;int idx=selected;std::string parent=objects[idx].parent;V3 pos=objects[idx].p;add(6);auto&group=objects.back();group.name="Grupo · "+objects[idx].name;group.raw["editorGroup"]=true;group.p=pos;group.parent=parent;objects[idx].parent=group.uid;objects[idx].parentRotation=true;selected=int(objects.size())-1;dirty=true;modal=None;inspectorTab=0;}
 void objectContext(int i){if(playing||i<0||i>=int(objects.size()))return;selected=contextIndex=i;uiSelected=-1;envSelected=false;modal=ObjectContext;}
 void nodeVisibility(int i){if(playing||i<0||i>=int(objects.size()))return;checkpoint();objects[i].visible=!objects[i].visible;dirty=true;}
 void nodeLock(){if(!sel()||playing)return;checkpoint();sel()->raw["editorLocked"]=!isLocked(*sel());dirty=true;modal=None;message(isLocked(*sel())?"Transformação bloqueada":"Transformação liberada");}
 // Same parentId / id tree as the original HierarchyPanel. Optional filters
 // never manufacture transform parents and never conceal an empty result.
 std::string lastHierarchySelection;bool revealHierarchyRow=false;float hierarchySelectedY=-1;
 int parentIndex(int i)const{if(i<0||i>=int(objects.size()))return -1;auto id=objects[i].parent;if(id.empty()||id==objects[i].uid)return -1;for(int k=0;k<int(objects.size());k++)if(objects[k].uid==id)return k;return -1;}
 void updateHierarchySelection(){std::string key=envSelected?"environment":uiItem()?"ui:"+uiItem()->get("id").str():sel()?sel()->uid:"";if(key==lastHierarchySelection)return;lastHierarchySelection=key;if(key.empty())return;revealHierarchyRow=true;
 if(envSelected){hierarchyCategory=-1;hierarchyQuery.clear();rootOpen=true;return;}
 if(uiItem()){if(hierarchyCategory>=0&&hierarchyCategory!=6)hierarchyCategory=-1;if(!matchText(uiItem()->get("name").str()+" "+uiItem()->get("type").str(),hierarchyQuery))hierarchyQuery.clear();uiOpen=true;auto&v=worldRoot.get("ui").a;std::set<int> seen;int i=uiSelected;while(i>=0&&i<int(v.size())&&seen.insert(i).second){foldedPanels.erase(v[i].get("id").str());i=uiIndex(v[i].get("parent").str());}return;}
 rootOpen=geoOpen=true;if(hierarchyCategory>=0&&hierarchyCategory!=category(*sel()))hierarchyCategory=-1;if(!objMatch(selected))hierarchyQuery.clear();std::set<int>seen;int i=selected;while(i>=0&&seen.insert(i).second){collapsedParents.erase(objects[i].uid);i=parentIndex(i);}}
 const char* activeHierarchyLabel(){return hierarchyCategory==6?"UI Interface":hierarchyCategory>=0?categoryLabel(hierarchyCategory):"Todos";}
 float hierarchyHeaderHeight(){return hierarchyCategory>=0||!hierarchyQuery.empty()?91:63;}
 void hierarchyControls(R p){float x=p.x+6,w=p.w-12;box(x,p.y+34,w-34,25,FIELD,BORDER,3);ico(x+5,p.y+40,ix_search,13,MUTED);txt(x+22,p.y+41,fit(hierarchyQuery.empty()?"Pesquisar":hierarchyQuery,w-60,11),11,hierarchyQuery.empty()?MUTED:TEXT);hit(x,p.y+34,w-34,25,HierarchySearch);ibtn(x+w-30,p.y+34,30,25,ix_layers,HierarchyFilter,0,hierarchyCategory!=-1);if(hierarchyCategory>=0||!hierarchyQuery.empty()){box(x,p.y+63,w,23,FIELD,BORDER);txt(x+6,p.y+69,fit(std::string(activeHierarchyLabel())+(hierarchyQuery.empty()?"":" · busca"),w-49,10.5),10.5,TEXT);btn(x+w-43,p.y+63,43,23,"Limpar",HierarchyClear);}}
 void hierarchyGroups(float&y,float x,float w){
  buildHierarchyRows();hierarchyRowsDrawn=0;
  if(hierarchyRows.empty()){if(hierarchyRowVisible(y))txt(x+5,y+6,objects.empty()?"Nenhum objeto":"Nenhum resultado",11,MUTED);y+=26;if(!objects.empty()&&(hierarchyCategory>=0||!hierarchyQuery.empty())){if(hierarchyRowVisible(y))btn(x+4,y,w-8,26,"Mostrar todos",HierarchyClear);y+=30;}return;}
  float start=y;int first=std::max(0,int(floorf((hierarchyTop-start)/26))),last=std::min(int(hierarchyRows.size()),int(ceilf((hierarchyBottom-start)/26)));
  for(int i=0;i<int(hierarchyRows.size());i++)if(hierarchyRows[i].idx==selected&&!envSelected){hierarchySelectedY=start+26*i;break;}
  for(int i=first;i<last;i++){auto&r=hierarchyRows[i];drawObjectRow(r.idx,r.depth,start+26*i,x,w,r.children);hierarchyRowsDrawn++;}
  y+=26*hierarchyRows.size();
 }
 void fixHierarchyScroll(float start,float end,float top,float bottom){hierarchyMax=std::max(0.f,end+hierarchyOffset-bottom+2);hierarchyOffset=clamp(hierarchyOffset,0,hierarchyMax);if(revealHierarchyRow&&hierarchySelectedY>=0){float row=hierarchySelectedY;if(row<top+2)hierarchyOffset=clamp(hierarchyOffset+row-top-2,0,hierarchyMax);else if(row+26>bottom)hierarchyOffset=clamp(hierarchyOffset+(row+26-bottom),0,hierarchyMax);revealHierarchyRow=false;}}
 void inspectorTabs(R p){float x=p.x+6,y=p.y+44,w=p.w-12;const char* labs[]={"Geral","Visual",uiItem()?"Layout":"Física","Ações"};int cols=w>=190?4:2;float cw=(w-(cols-1)*3)/cols;for(int i=0;i<4;i++){float xx=x+(i%cols)*(cw+3),yy=y+(i/cols)*26;btn(xx,yy,cw,24,labs[i],InspectorTab,i,inspectorTab==i);}}
 float tabsHeight(R p){return(p.w-12>=190?26.f:52.f);}
 void geometryToolbar(R d){float x=d.x+10,w=d.w-20,y=d.y+49;box(x,y,w-67,28,FIELD,BORDER);ico(x+7,y+8,ix_search,13,MUTED);txt(x+25,y+9,fit(geometryQuery.empty()?"Pesquisar elemento":geometryQuery,w-103,11),11,geometryQuery.empty()?MUTED:TEXT);hit(x,y,w-67,28,GeometrySearch);btn(x+w-63,y,63,28,geometryQuery.empty()?"Filtros":"Limpar",geometryQuery.empty()?GeometryFilter:GeometryClear);y+=33;const char* labels[]={"Tudo","3D","UI","Luzes","FX","Áudio"};float cw=(w-15)/6;for(int i=0;i<6;i++)btn(x+i*(cw+3),y,cw,25,labels[i],GeometryTab,i-1,geometryCategory==i-1);}
 int geomFilter(int kind){if(kind>=80&&kind<92||kind>=100&&kind<=102)return 1;if(kind>=8&&kind<=10||kind==7)return 2;if(kind==12||kind==13)return 4;if(kind>=60&&kind<=75)return 3;return 0;}
