// Editor-only organization: original scene IDs, hierarchy and object JSON are
// retained. Category folders are presentation groups, never transform parents.
 std::string hierarchyQuery,geometryQuery;int hierarchyCategory=-1,geometryCategory=-1,hierarchyFold=0;
 bool compactView=false,sortHierarchy=false;std::set<std::string> collapsedUI;
 std::string folded(std::string s)const{for(char&c:s)if((unsigned char)c<128)c=char(std::tolower((unsigned char)c));return s;}
 bool matchText(const std::string&s,const std::string&q)const{return q.empty()||folded(s).find(folded(q))!=std::string::npos;}
 int category(const Obj&o){if(o.raw.get("worldLabel").t==J::Obj)return 4;if(o.kind==6)return 0;if(o.kind==7||o.kind>=8&&o.kind<=10)return 2;if(o.kind==12||o.kind==13)return 3;if(o.kind==14)return 5;return 1;}
 const char* categoryLabel(int i){const char*a[]={"Grupos / pivôs","Geometria","Câmeras / luzes","Áudio","UI 3D","Efeitos"};return a[std::max(0,std::min(5,i))];}
 int categoryIcon(int i){const int a[]={ix_folder,ix_cube,ix_bulb,ix_audio,ix_text,ix_sparkle};return a[std::max(0,std::min(5,i))];}
 bool isRootNode(const Obj&o){if(o.parent.empty()||o.parent==o.uid)return true;return std::none_of(objects.begin(),objects.end(),[&](const Obj&p){return p.uid==o.parent;});}
 bool objMatch(int idx)const{if(idx<0||idx>=int(objects.size()))return false;auto&o=objects[idx];return matchText(o.name+" "+o.type,hierarchyQuery);}
 bool subtreeMatches(int idx,std::set<int>&visited,int depth=0)const{if(depth>64||!visited.insert(idx).second)return false;if(objMatch(idx))return true;auto&id=objects[idx].uid;for(int k=0;k<int(objects.size());k++)if(objects[k].parent==id&&subtreeMatches(k,visited,depth+1))return true;return false;}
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
 void hierarchyGroups(float&y,float x,float w){std::set<int> visited;std::vector<int> roots;
 // The normal view is a genuine parent/child tree, in original scene order.
 // Filtered views are a flat list so descendants of a different type cannot disappear.
 for(int i=0;i<int(objects.size());i++)if(hierarchyCategory>=0?(category(objects[i])==hierarchyCategory&&objMatch(i)):parentIndex(i)<0)roots.push_back(i);
 if(sortHierarchy)std::stable_sort(roots.begin(),roots.end(),[&](int a,int b){return folded(objects[a].name)<folded(objects[b].name);});
 float start=y;
 for(int i:roots)drawObjectBranch(i,0,y,x,w,visited);
 if(hierarchyCategory<0){ // orphaned/cyclic imported chains must remain visible.
  for(int i=0;i<int(objects.size());i++){if(visited.count(i))continue;std::set<int> walk;int k=i;while(k>=0&&walk.insert(k).second)k=parentIndex(k);if(k>=0)drawObjectBranch(k,0,y,x,w,visited);}
 }
 if(y==start){txt(x+5,y+6,objects.empty()?"Nenhum objeto":"Nenhum resultado",11,MUTED);y+=26;if(!objects.empty()&&(hierarchyCategory>=0||!hierarchyQuery.empty())){btn(x+4,y,w-8,26,"Mostrar todos",HierarchyClear);y+=30;}}
 }
 void fixHierarchyScroll(float start,float end,float top,float bottom){hierarchyMax=std::max(0.f,end+hierarchyOffset-bottom+2);hierarchyOffset=clamp(hierarchyOffset,0,hierarchyMax);if(revealHierarchyRow&&hierarchySelectedY>=0){float row=hierarchySelectedY;if(row<top+2)hierarchyOffset=clamp(hierarchyOffset+row-top-2,0,hierarchyMax);else if(row+26>bottom)hierarchyOffset=clamp(hierarchyOffset+(row+26-bottom),0,hierarchyMax);revealHierarchyRow=false;}}
 void inspectorTabs(R p){float x=p.x+6,y=p.y+44,w=p.w-12;const char* labs[]={"Geral","Visual",uiItem()?"Layout":"Física","Ações"};int cols=w>=190?4:2;float cw=(w-(cols-1)*3)/cols;for(int i=0;i<4;i++){float xx=x+(i%cols)*(cw+3),yy=y+(i/cols)*26;btn(xx,yy,cw,24,labs[i],InspectorTab,i,inspectorTab==i);}}
 float tabsHeight(R p){return(p.w-12>=190?26.f:52.f);}
 void geometryToolbar(R d){float x=d.x+10,w=d.w-20,y=d.y+49;box(x,y,w-67,28,FIELD,BORDER);ico(x+7,y+8,ix_search,13,MUTED);txt(x+25,y+9,fit(geometryQuery.empty()?"Pesquisar elemento":geometryQuery,w-103,11),11,geometryQuery.empty()?MUTED:TEXT);hit(x,y,w-67,28,GeometrySearch);btn(x+w-63,y,63,28,geometryQuery.empty()?"Filtros":"Limpar",geometryQuery.empty()?GeometryFilter:GeometryClear);y+=33;const char* labels[]={"Tudo","3D","UI","Luzes","FX","Áudio"};float cw=(w-15)/6;for(int i=0;i<6;i++)btn(x+i*(cw+3),y,cw,25,labels[i],GeometryTab,i-1,geometryCategory==i-1);}
 int geomFilter(int kind){if(kind>=80&&kind<92||kind>=100&&kind<=102)return 1;if(kind>=8&&kind<=10||kind==7)return 2;if(kind==12||kind==13)return 4;if(kind>=60&&kind<=75)return 3;return 0;}
