// Dedicated script workspace and runtime bindings. All script text lives under
// the current project's assets/scripts; never execute an imported legacy file.
 bool nazLastKeyboard=false;bool scriptEditor=false,nazKeyboard=false,nazSymbols=false,nazShift=false,nazDirty=false;
 std::string nazPath,nazLang="cpp",nazText,nazStatus;std::vector<std::string> nazFiles;std::vector<size_t> nazLines{0};
 struct NazEditState{std::string text;size_t cursor;};std::vector<NazEditState> nazUndo,nazRedo;std::string nazQuery;size_t nazMatch=std::string::npos;
 size_t nazCursor=0;int nazTop=0,nazCol=0,nazVisible=1,nazListTop=0,nazCreateLanguage=0;
 R nazCodeRect{},nazListRect{};float nazScrollY=0,nazScrollX=0;int nazDrag=0;bool nazMoved=false;
 struct NazBinding{int index;std::string uid,path;std::shared_ptr<naz::Program> program;std::vector<double> vars;bool enabled=true;};
 std::vector<NazBinding> nazBindings;std::vector<int> nazTargets;size_t nazRoundRobin=0;
 bool isNaz(const std::string&name){return extOf(name)==".naz";}
 std::string nazBase(){return projectDir(project)+"/assets/";}
 bool validNazPath(const std::string&p){return project>0&&pio::safePath(p)&&p.rfind("scripts/",0)==0&&isNaz(p);}
 bool saveNaz(bool notice=false){
  if(!nazDirty||nazPath.empty())return true;
  if(!validNazPath(nazPath)||nazText.size()>naz::maxSource||!pio::atomic(nazBase()+nazPath,pj::dump(naz::document(nazLang,nazText)))){nazStatus="Erro ao salvar .naz";if(notice)message(nazStatus);return false;}
  nazDirty=false;nazStatus="Salvo";if(notice)message(filenameOnly(nazPath)+" salvo");return true;
 }
 void listNaz(){nazFiles.clear();if(project<=0)return;std::error_code ec;auto root=std::filesystem::path(nazBase()+"scripts");std::filesystem::create_directories(root,ec);ec.clear();
  for(auto i=std::filesystem::recursive_directory_iterator(root,ec);!ec&&i!=std::filesystem::recursive_directory_iterator();i.increment(ec)){if(i->is_symlink(ec)){if(i->is_directory(ec))i.disable_recursion_pending();continue;}if(i->is_regular_file(ec)&&isNaz(i->path().string())){auto q=i->path().lexically_relative(nazBase()).generic_string();if(validNazPath(q))nazFiles.push_back(q);}if(nazFiles.size()>=256)break;}
  std::sort(nazFiles.begin(),nazFiles.end());nazListTop=std::max(0,std::min(nazListTop,int(nazFiles.size())-1));
 }
 void nazReindex(){nazLines.clear();nazLines.push_back(0);for(size_t i=0;i<nazText.size();i++)if(nazText[i]=='\n')nazLines.push_back(i+1);nazCursor=std::min(nazCursor,nazText.size());}
 size_t nazEnd(int line){return line+1<int(nazLines.size())?nazLines[line+1]-1:nazText.size();}
 int nazLine(){return int(std::upper_bound(nazLines.begin(),nazLines.end(),nazCursor)-nazLines.begin())-1;}
 void nazShowCursor(){int line=std::max(0,nazLine());if(line<nazTop)nazTop=line;if(line>=nazTop+nazVisible)nazTop=line-nazVisible+1;int col=int(nazCursor-nazLines[line]);if(col<nazCol)nazCol=col;int n=std::max(8,int((nazCodeRect.w/U-58)/7.0f));if(col>nazCol+n)nazCol=col-n;}
 void resetNaz(){nazUndo.clear();nazRedo.clear();nazQuery.clear();nazMatch=std::string::npos;scriptEditor=nazKeyboard=nazDirty=false;nazPath.clear();nazText.clear();nazStatus.clear();nazFiles.clear();nazCursor=0;nazTop=nazCol=nazListTop=0;nazReindex();nazBindings.clear();}
 void setScriptEditor(bool on){if(playing)return;if(!on){if(!saveNaz(true))return;scriptEditor=false;nazKeyboard=false;layout();return;}uiEditor=false;uiSelected=-1;compactView=false;scriptEditor=true;nazKeyboard=false;listNaz();layout();}
 bool openNaz(const std::string&p){if(!validNazPath(p)||!saveNaz(true))return false;std::string lang,source,error;if(!naz::readDocument(nazBase()+p,lang,source,error)){message(error);return false;}setScriptEditor(true);nazUndo.clear();nazRedo.clear();nazQuery.clear();nazMatch=std::string::npos;nazPath=p;nazLang=lang;nazText=std::move(source);nazStatus="Salvo";nazDirty=false;nazCursor=0;nazCol=nazTop=0;nazReindex();return true;}
 void createNaz(std::string name){
  if(!saveNaz(true))return;if(name.size()>=4&&folded(name.substr(name.size()-4))==".naz")name.resize(name.size()-4);
  if(name.empty()||name.size()>48||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")!=std::string::npos){message("Use nome simples, sem barras ou símbolos");return;}
  std::string p="scripts/"+name+".naz";if(std::filesystem::exists(nazBase()+p)){message("Já existe um arquivo com esse nome");return;}
  auto lang=nazCreateLanguage?"java":"cpp";if(!pio::atomic(nazBase()+p,pj::dump(naz::document(lang,naz::starter(nazCreateLanguage))))){message("Não foi possível criar .naz");return;}listNaz();openNaz(p);refreshAssets();message("Arquivo .naz criado");
 }
 void nazPushHistory(std::vector<NazEditState>&v){if(v.size()>=24)v.erase(v.begin());v.push_back({nazText,nazCursor});}
 void nazCheckpoint(){nazPushHistory(nazUndo);nazRedo.clear();}
 void nazHistory(bool redo){auto&from=redo?nazRedo:nazUndo;auto&to=redo?nazUndo:nazRedo;if(from.empty())return;nazPushHistory(to);auto state=std::move(from.back());from.pop_back();nazText=std::move(state.text);nazCursor=state.cursor;nazChanged();nazStatus=redo?"Refeito":"Desfeito";}
 void nazFindNext(){if(nazQuery.empty()||nazPath.empty()){nazMatch=std::string::npos;return;}auto hay=folded(nazText),needle=folded(nazQuery);size_t at=hay.find(needle,nazMatch==std::string::npos?nazCursor:nazMatch+1);if(at==std::string::npos)at=hay.find(needle);nazMatch=at;if(at==std::string::npos){nazStatus="Não encontrado";return;}nazCursor=at;nazShowCursor();nazStatus="Encontrado: "+nazQuery;}
 std::vector<std::string> nazApiChoices(){return {"Movimento · translate","Rotação · rotate","Avançar · moveForward","Olhar para o player · lookAt","Cor RGB · setColor","Distância ao player · distanceToPlayer","Player no chão · isGrounded","Controle · inputX / inputY","Velocidade · setVelocity","Força · addForce","Visibilidade · setVisible","Console · log"};}
 void nazApiInsert(int i){modal=None;const char*api[]={"translate(0, 0, -2 * dt);","rotate(0, 45 * dt, 0);","moveForward(2 * dt);","if (hasPlayer()) { lookAt(playerX(), playerY(), playerZ()); }","setColor(0.2, 0.8, 1.0);","if (hasPlayer() && distanceToPlayer() < 4) { setColor(1, 0.2, 0.1); }","if (isGrounded()) { setColor(0.2, 1, 0.4); }","translate(inputX() * dt, 0, inputY() * dt);","setVelocity(0, 3, 0);","addForce(0, 20, 0);","setVisible(true);","log(time());"};if(i>=0&&i<int(sizeof(api)/sizeof(api[0])))nazInsert(api[i]);}
 void nazTool(int arg){if(nazPath.empty())return;if(arg==0||arg==1)nazHistory(arg==1);else if(arg==2){nazMatch=std::string::npos;edit(6,nazQuery);}else if(arg==3)nazFindNext();else if(arg==4){dropdown=228;choicePage=0;modal=ChoiceBox;}else if(arg==5){int l=nazLine();auto a=nazLines[l],b=nazEnd(l);std::string s="\n"+nazText.substr(a,b-a);if(nazText.size()+s.size()<=naz::maxSource){nazCursor=b;nazInsert(s);}}else if(arg==6){int l=nazLine();size_t a=nazLines[l],b=nazEnd(l);if(b<nazText.size())b++;else if(a>0)a--;if(b>a){nazCheckpoint();nazText.erase(a,b-a);nazCursor=a;nazChanged();}}}
 void nazChanged(){nazMatch=std::string::npos;nazDirty=true;nazStatus="Alterado";nazReindex();nazShowCursor();}
 void nazInsert(const std::string&s){if(nazPath.empty()||nazText.size()+s.size()>naz::maxSource)return;nazCheckpoint();nazText.insert(nazCursor,s);nazCursor+=s.size();nazChanged();}
 void nazKey(int k){
  if(nazPath.empty())return;if(k==8){if(nazCursor){size_t prev=nazCursor-1;while(prev>0&&(static_cast<unsigned char>(nazText[prev])&0xc0)==0x80)prev--;nazCheckpoint();nazText.erase(prev,nazCursor-prev);nazCursor=prev;nazChanged();}}
  else if(k==13){int line=nazLine();size_t at=nazLines[line];std::string indent;while(at<nazCursor&&(nazText[at]==' '||nazText[at]=='\t'))indent+=nazText[at++];if(nazCursor&&nazText[nazCursor-1]=='{')indent+="    ";nazInsert("\n"+indent);}
  else if(k==9)nazInsert("    ");else if(k>=32&&k<127)nazInsert(std::string(1,char(k)));
  else if(k==1000){if(nazCursor){nazCursor--;while(nazCursor>0&&(static_cast<unsigned char>(nazText[nazCursor])&0xc0)==0x80)nazCursor--;}}
  else if(k==1001){if(nazCursor<nazText.size()){nazCursor++;while(nazCursor<nazText.size()&&(static_cast<unsigned char>(nazText[nazCursor])&0xc0)==0x80)nazCursor++;}}
  else if(k==1002||k==1003){int l=nazLine(),j=std::max(0,std::min(int(nazLines.size())-1,l+(k==1002?-1:1)));nazCursor=std::min(nazEnd(j),nazLines[j]+nazCursor-nazLines[l]);}
  else if(k==1004){nazCursor=nazLines[nazLine()];}
  else if(k==1005){nazCursor=nazEnd(nazLine());}
  else if(k==1006)nazSymbols=!nazSymbols;
  else if(k==1007)nazShift=!nazShift;
  else if(k==1008)nazKeyboard=false;
  else if(k==1009){if(nazCursor<nazText.size()){size_t end=nazCursor+1;while(end<nazText.size()&&(static_cast<unsigned char>(nazText[end])&0xc0)==0x80)end++;nazCheckpoint();nazText.erase(nazCursor,end-nazCursor);nazChanged();}}
  nazShowCursor();
 }
 bool validateNaz(){if(nazPath.empty())return false;try{auto p=naz::Compiler(nazText).compile();nazStatus="Validado · "+std::to_string(p.init.size()+p.start.size()+p.update.size()+p.stop.size())+" instruções";message(nazStatus);return true;}catch(const std::exception&e){nazStatus=e.what();if(nazStatus.rfind("Linha ",0)==0){try{int l=std::stoi(nazStatus.substr(6))-1;if(l>=0&&l<int(nazLines.size())){nazCursor=nazLines[l];nazShowCursor();}}catch(...){}}log(filenameOnly(nazPath)+": "+nazStatus);return false;}}
 void pickNazTarget(){if(nazPath.empty()||!saveNaz(true))return;nazTargets.clear();for(int i=0;i<int(objects.size());i++)nazTargets.push_back(i);dropdown=225;choicePage=0;modal=ChoiceBox;}
 std::vector<std::string> nazTargetChoices(){std::vector<std::string> v;for(int i:nazTargets)if(i>=0&&i<int(objects.size()))v.push_back(objects[i].name);if(v.empty())v.push_back("Nenhum objeto");return v;}
 bool bindNaz(int i,const std::string&p){if(i<0||i>=int(objects.size())||!validNazPath(p)||playing)return false;auto&o=objects[i];for(auto&v:o.raw.get("scripts").a)if(v.str()==p){message("Script já anexado");return true;}checkpoint();if(o.raw.get("scripts").t!=J::Arr)o.raw["scripts"]=J::array();o.raw["scripts"].a.push_back(J(p));dirty=true;selected=i;inspectorTab=3;message("Vinculado: "+o.name);return true;}
 void chooseNazTarget(int i){modal=None;if(i>=0&&i<int(nazTargets.size()))bindNaz(nazTargets[i],nazPath);}
 void nazInspector(float x,float&y,float w,Obj&o){btn(x,y,w,29,"+ Adicionar script",NazLinkEditor);y+=34;auto&v=o.raw.get("scripts").a;for(int i=0;i<int(v.size())&&i<128;i++){box(x,y,w,26,FIELD,BORDER);ico(x+5,y+6,ix_file,14,aColor);txt(x+23,y+7,fit(filenameOnly(v[i].str()),w-53,11),11);if(isNaz(v[i].str()))hit(x,y,w-28,26,NazOpenAttached,i);ico(x+w-22,y+6,ix_trash,14,MUTED);hit(x+w-26,y,26,26,RemoveScript,i);y+=30;}smallNote(x,y,w,"Toque num .naz para editar. Scripts legados são preservados.");}
 void drawNazComponents(){R d=dlg(365,232);titleBox(d,"Adicionar componente");btn(d.x+12,d.y+49,d.w-24,34,"Comportamento nativo",BehaviorPick,0,true);btn(d.x+12,d.y+88,d.w-24,34,"Editor de scripts NAZ",NazLinkEditor);btn(d.x+12,d.y+127,d.w-24,34,"Anexar script legado",AttachScript);txt(d.x+12,d.y+177,"Java / C++ NAZ executam no Play.",11,MUTED);}
 void switchWorkspace(int arg){if(playing)return;if(arg==2){setScriptEditor(true);return;}if(scriptEditor){setScriptEditor(false);if(scriptEditor)return;}setUiEditor(arg==1);}
 void drawWorkspaceTabs(R v){
  float y=v.y-28,w=v.w;beginClip(dp(v.x,y,w,28));rect(v.x,y,w,28,HEADER);float tab=std::min(84.f,std::max(30.f,(w-32)/3));
  const char* names[]={"Cena 3D","UI 2D","Scripts"};int active=scriptEditor?2:uiEditor?1:0;for(int i=0;i<3;i++){float x=v.x+2+i*tab;box(x,y+2,tab-3,24,i==active?SEL:surfaceColor,BORDER);ctr(x,y+2,tab-3,24,names[i],11,TEXT,1);hit(x,y+2,tab-3,24,WorkspaceTab,i);}
  if(active==0&&w>3*tab+30)btn(v.x+w-28,y+2,27,24,compactView?"−":"+",CompactView);if(active==1&&w>3*tab+88)txt(v.x+3*tab+8,y+8,"960 × 540",10,MUTED);endClip();
 }
 void drawNazKeyboard(float y){
  float w=dw(),h=dh()-y;rect(0,y,w,h,rgb(0x21272e));
  std::vector<std::string> rows=nazSymbols?std::vector<std::string>{"1234567890","{}[]();,.=+-","*/%<>!&|:_\"'"}:std::vector<std::string>{"1234567890","qwertyuiop","asdfghjkl","zxcvbnm"};float rh=(h-27)/rows.size();
  for(int i=0;i<int(rows.size());i++){float cw=std::min(58.f,(w-10)/rows[i].size()),x=(w-cw*rows[i].size())*.5f;for(int j=0;j<int(rows[i].size());j++){char k=rows[i][j];if(nazShift&&!nazSymbols&&k>='a'&&k<='z')k-=32;btn(x+j*cw+1,y+i*rh+1,cw-2,rh-2,std::string(1,k),NazKey,k);}}
  const char* labels[]={"Shift","123 / ABC","Tab","<",">","Up","Down","Espaço","Back","Enter","OK"};int keys[]={1007,1006,9,1000,1001,1002,1003,32,8,13,1008};float widths[]={.065f,.13f,.075f,.064f,.064f,.064f,.064f,.19f,.09f,.105f,.089f};float x=1;
  for(int i=0;i<11;i++){float cw=(w-2)*widths[i];btn(x,y+h-26,cw-2,24,labels[i],NazKey,keys[i],i==0&&nazShift);x+=cw;}
 }
 void drawNazCodeLine(int line,float x,float y,float w){
  size_t start=nazLines[line],end=nazEnd(line);size_t at=std::min(end,start+size_t(nazCol)),maxLen=std::min(end,at+size_t(std::max(12,int(w/4)+12)));
  std::string s=nazText.substr(at,maxLen-at);std::string part;float xx=x;bool comment=false,quote=false;size_t j=0;auto print=[&](const std::string&v,C color){if(v.empty())return;txt(xx,y,v,12,color);xx+=tw(v,12);};
  while(j<s.size()&&xx<x+w+8){if(s.compare(j,2,"//")==0){print(s.substr(j),rgb(0x77a994));break;}char z=s[j];if(z=='"'){size_t e=j+1;while(e<s.size()&&s[e]!='"')e++;if(e<s.size())e++;print(s.substr(j,e-j),rgb(0xe1b483));j=e;continue;}
   if(isalpha((unsigned char)z)||z=='_'){size_t e=j+1;while(e<s.size()&&(isalnum((unsigned char)s[e])||s[e]=='_'))e++;auto word=s.substr(j,e-j);bool key=word=="public"||word=="private"||word=="class"||word=="void"||word=="float"||word=="int"||word=="double"||word=="boolean"||word=="bool"||word=="return"||word=="if"||word=="else"||word=="for"||word=="while"||word=="true"||word=="false";print(word,key?rgb(0xc9a2ed):naz::spec(word)?rgb(0x80cfe4):TEXT);j=e;continue;}
   if(isdigit((unsigned char)z)){size_t e=j+1;while(e<s.size()&&(isdigit((unsigned char)s[e])||s[e]=='.'||s[e]=='f'))e++;print(s.substr(j,e-j),rgb(0x99d59c));j=e;continue;}
   std::string v=z=='\t'?"    ":std::string(1,z);print(v,TEXT);j++;
  }
  if(line==nazLine()&&nazCursor>=at&&nazCursor<=maxLen){float cx=x+tw(nazText.substr(at,nazCursor-at),12);rect(cx,y-1,1.4f,15,rgb(0x89b8ff));}
 }
 void drawScriptWorkspace(){
  float w=dw(),h=dh(),top=76,side=clamp(w*.225f,105,183),editorX=side+1;
  drawWorkspaceTabs(logical(view));rect(0,top,side,h-top,rgb(0x151d2b));rect(side,top,1,h-top,rgb(0x354459));
  txt(8,top+7,"ARQUIVOS NAZ",11,rgb(0x9cb6d5),1);btn(7,top+26,(side-18)*.5f,26,"+ C++",NazNew,0);btn(11+(side-18)*.5f,top+26,(side-18)*.5f,26,"+ Java",NazNew,1);
  float kb=nazKeyboard&&!nazPath.empty()?std::min(128.f,h*.36f):0,footer=h-kb-24;
  nazListRect=dp(0,top+58,side,std::max(1.f,footer-top-58));beginClip(nazListRect);float yy=top+59;
  for(int i=nazListTop;i<int(nazFiles.size())&&yy+25<=footer;i++,yy+=28){if(nazFiles[i]==nazPath)rect(3,yy,side-6,26,SEL);ico(8,yy+5,ix_file,14,aColor);txt(25,yy+7,fit(filenameOnly(nazFiles[i]),side-31,11),11);hit(2,yy,side-4,26,NazFile,i);}
  if(nazFiles.empty())txt(8,yy+9,"Nenhum .naz",11,MUTED);endClip();
  rect(editorX,top,w-editorX,footer-top,rgb(0x101824));rect(editorX,top,w-editorX,34,rgb(0x202c3d));
  if(nazPath.empty()){ctr(editorX+12,top+54,w-editorX-24,45,"Crie ou selecione um arquivo .naz",14,TEXT,1);ctr(editorX+10,top+105,w-editorX-20,33,"Java / C++ · sintaxe NAZ",12,MUTED);return;}
  float controls=std::min(65.f,(w-editorX-12)/5),cx=w-4-controls*4;btn(cx,top+4,controls-3,26,"Salvar",NazSave);btn(cx+controls,top+4,controls-3,26,"Validar",NazValidate);btn(cx+controls*2,top+4,controls-3,26,"Vincular",NazBind);btn(cx+controls*3,top+4,controls-3,26,nazKeyboard?"Teclas −":"Teclas",NazKeyboard);
  txt(editorX+8,top+7,fit(filenameOnly(nazPath)+(nazDirty?" *":""),std::max(1.f,cx-editorX-11),11),11,TEXT,1);
  txt(editorX+8,top+21,nazLang=="java"?"Java · NAZ":"C++ · NAZ",9,rgb(0x80cfe4));
  float toolY=top+35,toolW=(w-editorX-12)/7;rect(editorX,toolY,w-editorX,30,rgb(0x172333));const char* tools[]={"Desfazer","Refazer","Buscar","Próximo","API +","Duplicar","Apagar linha"};for(int k=0;k<7;k++){float x=editorX+5+k*toolW;box(x,toolY+3,toolW-3,23,k==4?rgb(0x214c6b):rgb(0x26364a),rgb(0x384c64));ctr(x,toolY+3,toolW-3,23,fit(tools[k],toolW-7,10),10,((k==0&&nazUndo.empty())||(k==1&&nazRedo.empty()))?MUTED:TEXT);hit(x,toolY+3,toolW-3,23,NazTool,k);}
 float codeTop=top+66,gutter=42,lineH=19; nazCodeRect=dp(editorX,codeTop,w-editorX,std::max(1.f,footer-codeTop));nazVisible=std::max(1,int((footer-codeTop)/lineH));nazTop=std::max(0,std::min(nazTop,std::max(0,int(nazLines.size())-nazVisible)));if(nazLastKeyboard!=nazKeyboard){nazLastKeyboard=nazKeyboard;nazShowCursor();}
  beginClip(nazCodeRect);rect(editorX,codeTop,gutter,footer-codeTop,rgb(0x162132));for(int line=nazTop;line<int(nazLines.size())&&line<nazTop+nazVisible+1;line++){float y=codeTop+(line-nazTop)*lineH;if(line==nazLine())rect(editorX+gutter,y,w-editorX-gutter,lineH,rgb(0x21364d));if(nazMatch!=std::string::npos&&nazMatch>=nazLines[line]&&nazMatch<nazEnd(line)){size_t at=std::min(nazEnd(line),nazLines[line]+size_t(nazCol)),begin=std::max(at,nazMatch),end=std::min(nazEnd(line),nazMatch+nazQuery.size());if(end>begin){float xx=editorX+gutter+5+tw(nazText.substr(at,begin-at),12);rect(xx,y+1,tw(nazText.substr(begin,end-begin),12),lineH-2,rgb(0x695222));}}ctr(editorX+1,y,gutter-5,lineH,std::to_string(line+1),10,MUTED);drawNazCodeLine(line,editorX+gutter+5,y+3,w-editorX-gutter-10);}
  endClip();rect(editorX,footer,w-editorX,24,HEADER);C state=nazStatus.rfind("Linha ",0)==0?rgb(0xf3a48a):rgb(0x9fc5b3);txt(editorX+7,footer+6,fit(nazStatus+"  ·  Ln "+std::to_string(nazLine()+1)+"  Col "+std::to_string(nazCursor-nazLines[nazLine()]+1),w-editorX-14,10),10,state);
  if(kb>0)drawNazKeyboard(h-kb);
 }
 void nazTapCode(float x,float y){if(nazPath.empty())return;R r=logical(nazCodeRect);int l=std::max(0,std::min(int(nazLines.size())-1,nazTop+int((y/U-r.y)/19)));size_t at=std::min(nazEnd(l),nazLines[l]+size_t(nazCol));float pos=std::max(0.f,x/U-r.x-47);size_t end=nazEnd(l);nazCursor=at;float width=0;while(nazCursor<end&&nazCursor-at<256){float next=tw(nazText.substr(nazCursor,1),12);if(width+next*.5f>pos)break;width+=next;nazCursor++;}nazKeyboard=true;nazShowCursor();}
 bool nazMotion(int act,float x,float y){
  if(act==AMOTION_EVENT_ACTION_DOWN){touchX=lastX=x;touchY=lastY=y;nazMoved=false;nazScrollX=nazScrollY=0;nazDrag=nazCodeRect.inside(x,y)?1:nazListRect.inside(x,y)?2:y<D(40)?(x<W/2?4:5):0;return true;}
  if(act==AMOTION_EVENT_ACTION_MOVE){float dx=(x-lastX)/U,dy=(y-lastY)/U;if(fabsf(x-touchX)+fabsf(y-touchY)>D(5))nazMoved=true;if(nazMoved){nazScrollY-=dy;nazScrollX-=dx;if(nazDrag==1){int by=int(nazScrollY/19),bx=int(nazScrollX/7);nazTop=std::max(0,std::min(nazTop+by,std::max(0,int(nazLines.size())-nazVisible)));nazCol=std::max(0,std::min(nazCol+bx,32768));nazScrollY-=by*19;nazScrollX-=bx*7;}if(nazDrag==2){int by=int(nazScrollY/28);nazListTop=std::max(0,std::min(nazListTop+by,std::max(0,int(nazFiles.size())-1)));nazScrollY-=28*by;}if(nazDrag==4)toolbarLeftOffset=clamp(toolbarLeftOffset-dx,0,toolbarLeftMax);if(nazDrag==5)toolbarOffset=clamp(toolbarOffset-dx,0,toolbarMax);}lastX=x;lastY=y;return true;}
  if(act==AMOTION_EVENT_ACTION_UP){if(!nazMoved){auto h=findHit(x,y);if(h.cmd!=No)dispatch(h);else if(nazDrag==1)nazTapCode(x,y);}nazDrag=0;return true;}if(act==AMOTION_EVENT_ACTION_CANCEL)nazDrag=0;return true;
 }
 // Compile once per unique asset at Play, separate variables per component.
 void startNaz(){
  nazBindings.clear();nazRoundRobin=0;std::map<std::string,std::shared_ptr<naz::Program>> programs;
  for(int i=0;i<int(objects.size());i++)for(auto&script:objects[i].raw.get("scripts").a){auto p=script.str();if(!validNazPath(p))continue;if(nazBindings.size()>=128){log("NAZ: limite de 128 componentes");break;}auto it=programs.find(p);
   if(it==programs.end()){std::string lang,source,error;std::shared_ptr<naz::Program> program;if(naz::readDocument(nazBase()+p,lang,source,error)){try{program=std::make_shared<naz::Program>(naz::Compiler(source).compile());}catch(const std::exception&e){error=e.what();}}if(!program)log(filenameOnly(p)+": "+error);it=programs.emplace(p,program).first;}
   if(it->second){auto q=it->second;nazBindings.push_back({i,objects[i].uid,p,q,std::vector<double>(q->variables),true});}
  }
  runNaz(0,0);if(!nazBindings.empty())log("NAZ: "+std::to_string(nazBindings.size())+" componente(s)");
 }
 void runNaz(float dt,int stage=1){
  if(nazBindings.empty())return;auto base=states(objects);int player=fpsBodyIndex();V3 playerPos=player>=0?objects[player].p:V3{};int budget=stage==1?65536:128*3200+1600;size_t count=nazBindings.size(),at=stage==1?nazRoundRobin:0;
  for(size_t j=0;j<count&&budget>1600;j++){auto&b=nazBindings[(at+j)%count];nazRoundRobin=(at+j+1)%count;if(!b.enabled||b.index<0||b.index>=int(objects.size())||objects[b.index].uid!=b.uid)continue;auto&o=objects[b.index];auto old=TransformState{o.p,o.rot,o.s};auto oldVel=o.vel;bool oldVisible=o.visible,oldTintCustom=o.tintCustom;auto oldTint=o.tint;std::vector<std::string> logs;std::string error;naz::Context c{o,dt,playTime,joystickX,joystickY,&logs};c.hasPlayer=player>=0;c.playerPos=playerPos;c.grounded=fpsMotion.grounded;c.sprinting=fpsMotion.sprinting;c.crouched=fpsMotion.crouched;
   bool ok=stage==0?naz::execute(*b.program,b.program->init,b.vars,c,budget,error)&&naz::execute(*b.program,b.program->start,b.vars,c,budget,error):naz::execute(*b.program,stage==2?b.program->stop:b.program->update,b.vars,c,budget,error);
   if(!ok){o.p=old.p;o.rot=old.r;o.s=old.s;o.vel=oldVel;o.visible=oldVisible;o.tint=oldTint;o.tintCustom=oldTintCustom;b.enabled=false;log(filenameOnly(b.path)+" · "+o.name+": "+error);}else for(auto&s:logs)log(filenameOnly(b.path)+": "+s);
  }parentSync(objects,base);
 }
 void stopNaz(){runNaz(0,2);nazBindings.clear();}
