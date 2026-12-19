// Native shared-storage browser. Uses the package name and storage root
// supplied by Android, rather than a copied test package or hardcoded folder.
 std::string importRoot,importFolder,assetSubfolder,importStatus;
 std::vector<bool> importDirs;
 bool importPermission=true;int importApplyMode=-1,importApplySlot=0;
 std::string externalRoot(){
#ifdef __ANDROID__
  JNIEnv*e=a->env;if(e&&e->PushLocalFrame(16)==0){std::string path;jclass env=e->FindClass("android/os/Environment");if(env){auto get=e->GetStaticMethodID(env,"getExternalStorageDirectory","()Ljava/io/File;");jobject f=get?e->CallStaticObjectMethod(env,get):nullptr;if(f&&!e->ExceptionCheck()){auto cl=e->GetObjectClass(f);auto absolute=e->GetMethodID(cl,"getAbsolutePath","()Ljava/lang/String;");auto val=absolute?(jstring)e->CallObjectMethod(f,absolute):nullptr;if(val&&!e->ExceptionCheck()){const char*t=e->GetStringUTFChars(val,nullptr);if(t){path=t;e->ReleaseStringUTFChars(val,t);}}}}if(e->ExceptionCheck())e->ExceptionClear();e->PopLocalFrame(nullptr);if(!path.empty())return path;}
  return "/storage/emulated/0";
#else
  return dir+"/shared";
#endif
 }
 std::string downloadDir(){return externalRoot()+"/Download";}
 bool hasStoragePermission(){
#ifdef __ANDROID__
  JNIEnv*e=a->env;if(!e||e->PushLocalFrame(8)<0)return false;auto env=e->FindClass("android/os/Environment");auto check=env?e->GetStaticMethodID(env,"isExternalStorageManager","()Z"):nullptr;bool yes=check&&e->CallStaticBooleanMethod(env,check);if(e->ExceptionCheck()){e->ExceptionClear();yes=false;}e->PopLocalFrame(nullptr);return yes;
#else
  return true;
#endif
 }
 void storagePermission(){
  if(hasStoragePermission()){if(importing)scanImports();message("Acesso já permitido · navegue pelas pastas");return;}
#ifdef __ANDROID__
  JNIEnv*e=a->env;if(!e||e->PushLocalFrame(24)<0)return;
  auto act=e->GetObjectClass(a->clazz),uri=e->FindClass("android/net/Uri"),it=e->FindClass("android/content/Intent");
  if(act&&uri&&it){auto package=e->GetMethodID(act,"getPackageName","()Ljava/lang/String;");auto pkg=package?(jstring)e->CallObjectMethod(a->clazz,package):nullptr;std::string address="package:";if(pkg&&!e->ExceptionCheck()){const char*t=e->GetStringUTFChars(pkg,nullptr);if(t){address+=t;e->ReleaseStringUTFChars(pkg,t);}}
   auto parse=e->GetStaticMethodID(uri,"parse","(Ljava/lang/String;)Landroid/net/Uri;"),ctor=e->GetMethodID(it,"<init>","(Ljava/lang/String;Landroid/net/Uri;)V"),start=e->GetMethodID(act,"startActivity","(Landroid/content/Intent;)V");
   if(parse&&ctor&&start&&address.size()>8&&!e->ExceptionCheck()){jobject u=e->CallStaticObjectMethod(uri,parse,e->NewStringUTF(address.c_str()));jobject intent=e->NewObject(it,ctor,e->NewStringUTF("android.settings.MANAGE_APP_ALL_FILES_ACCESS_PERMISSION"),u);if(intent)e->CallVoidMethod(a->clazz,start,intent);}
  }
  bool failed=e->ExceptionCheck();if(failed)e->ExceptionClear();e->PopLocalFrame(nullptr);if(failed)message("Abra Configurações > Acesso a todos os arquivos");
#endif
 }
 static std::string extOf(const std::string&p){auto x=std::filesystem::path(p).extension().string();std::transform(x.begin(),x.end(),x.begin(),[](unsigned char c){return char(std::tolower(c));});return x;}
 int assetType(const std::string&p){auto ext=extOf(p);if(ext==".glb")return 1;if(ext==".png"||ext==".jpg"||ext==".jpeg"||ext==".webp")return 2;if(ext==".py"||ext==".lua"||ext==".txt")return 3;if(ext==".wav"||ext==".ogg"||ext==".mp3"||ext==".m4a")return 4;return 0;}
 bool allowedImport(const std::string&file){if(!importModelMode){auto x=extOf(file);return x==".zip"||x==".json";}int t=assetType(file);return importApplyMode==0?t==4:importApplyMode==1?t==2:t>0;}
 bool withinImportRoot(const std::string&path){if(path.empty()||importRoot.empty())return false;auto p=std::filesystem::path(path).lexically_normal().string(),r=std::filesystem::path(importRoot).lexically_normal().string();return p==r||(p.size()>r.size()&&p.compare(0,r.size(),r)==0&&p[r.size()]=='/');}
 void beginImport(bool model,int apply=-1,int slot=0){importing=true;importModelMode=model;importApplyMode=apply;importApplySlot=slot;modal=0;importRoot=externalRoot();importFolder=downloadDir();std::error_code ec;if(!std::filesystem::is_directory(importFolder,ec))importFolder=importRoot;scanImports();}
 void importUp(){if(importFolder!=importRoot&&withinImportRoot(importFolder)){importFolder=std::filesystem::path(importFolder).parent_path().string();scanImports();}}
 void scanImports(){
  imports.clear();importDirs.clear();importStatus.clear();importPage=0;importPermission=hasStoragePermission();if(importRoot.empty())importRoot=externalRoot();if(!withinImportRoot(importFolder))importFolder=importRoot;
  std::error_code ec;std::vector<std::pair<bool,std::string>> items;
  for(std::filesystem::directory_iterator i(importFolder,ec),end;!ec&&i!=end;i.increment(ec)){auto path=i->path().string();auto name=i->path().filename().string();if(name.empty()||name[0]=='.'||name=="Android")continue;std::error_code st;auto status=i->symlink_status(st);if(st||std::filesystem::is_symlink(status))continue;bool folder=std::filesystem::is_directory(status);if(folder||(std::filesystem::is_regular_file(status)&&allowedImport(path)))items.emplace_back(folder,path);if(items.size()>=4096){importStatus="Limite de 4096 itens nesta pasta";break;}}
  if(ec)importStatus=importPermission?"Pasta não acessível: "+ec.message():"Conceda acesso a todos os arquivos e volte";
  std::sort(items.begin(),items.end(),[](auto&x,auto&y){if(x.first!=y.first)return x.first>y.first;return x.second<y.second;});for(auto&x:items){importDirs.push_back(x.first);imports.push_back(std::move(x.second));}
  if(importStatus.empty()&&items.empty())importStatus="Nenhum arquivo compatível nesta pasta";
 }
 std::string assetBase()const{return dir+"/project-"+std::to_string(project)+"/assets";}
 std::string currentAssetDir(){return assetBase()+(assetFolder?"/"+std::string(folderTitle(assetFolder)):"")+(assetSubfolder.empty()?"":"/"+assetSubfolder);}
 // Copy atomically using a small bounded buffer; never overwrite a project file.
 std::string copyAsset(const std::string&file,const std::string&sub="",uint64_t*total=nullptr){
  if(project<=0||playing)return "";int type=assetType(file);if(!type)return "";std::error_code ec;auto name=std::filesystem::path(file).filename().string();std::string rel=std::string(folderTitle(type))+"/"+(sub.empty()?"":sub+"/")+name;if(!pio::safePath(rel))return "";
  int in=::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC);if(in<0)return "";struct stat st{};if(fstat(in,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<=0||uint64_t(st.st_size)>uint64_t(type==1?64:type==2?24:32)*1024*1024||(total&&*total+uint64_t(st.st_size)>256ull*1024*1024)){::close(in);return "";}
  auto space=std::filesystem::space(assetBase(),ec);if(ec||space.available<uint64_t(st.st_size)+256ull*1024*1024){::close(in);return "";}
  auto root=std::filesystem::path(assetBase())/rel;std::filesystem::create_directories(root.parent_path(),ec);if(ec){::close(in);return "";}
  std::string stem=root.stem().string(),ext=root.extension().string();auto dest=root;for(int i=1;std::filesystem::exists(dest,ec)&&i<=999;i++)dest=root.parent_path()/(stem+"-"+std::to_string(i)+ext);if(ec||std::filesystem::exists(dest)){::close(in);return "";}
  std::string tmp=(dest.parent_path()/".proton-import-XXXXXX").string();std::vector<char> path(tmp.begin(),tmp.end());path.push_back(0);int out=mkstemp(path.data());if(out<0){::close(in);return "";}
  bool ok=true;uint64_t done=0;std::vector<unsigned char> buffer(128*1024);while(done<uint64_t(st.st_size)){ssize_t n=::read(in,buffer.data(),std::min<uint64_t>(buffer.size(),uint64_t(st.st_size)-done));if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}size_t off=0;while(off<size_t(n)){ssize_t w=::write(out,buffer.data()+off,size_t(n)-off);if(w<0&&errno==EINTR)continue;if(w<=0){ok=false;break;}off+=size_t(w);}if(!ok)break;done+=size_t(n);}
  ::close(in);if(::close(out)!=0)ok=false;if(!ok||::rename(path.data(),dest.c_str())!=0){::unlink(path.data());return "";}if(total)*total+=done;return dest.lexically_relative(assetBase()).generic_string();
 }
 void importWholeFolder(){
  if(!importModelMode||importApplyMode>=0||!withinImportRoot(importFolder)||importFolder==importRoot)return;
  int ok=0,fail=0,visited=0;uint64_t bytes=0;std::error_code ec;auto base=std::filesystem::path(importFolder);auto top=base.filename().string();bool limited=false;
  for(std::filesystem::recursive_directory_iterator i(base,std::filesystem::directory_options::skip_permission_denied,ec),end;!ec&&i!=end;i.increment(ec)){
   if(++visited>4096||ok+fail>=256||bytes>=256ull*1024*1024){limited=true;break;}
   std::error_code st;auto status=i->symlink_status(st);auto name=i->path().filename().string();if(st||std::filesystem::is_symlink(status)||name.empty()||name[0]=='.'||name=="Android"||i.depth()>8){i.disable_recursion_pending();continue;}
   if(!std::filesystem::is_regular_file(status)||!allowedImport(i->path().string()))continue;
   std::string sub=top;auto parent=i->path().parent_path().lexically_relative(base).generic_string();if(parent!="."&&!parent.empty())sub+="/"+parent;
   if(copyAsset(i->path().string(),sub,&bytes).empty())fail++;else ok++;
  }
  importing=false;assetSubfolder.clear();if(!assetFolder)assetFolder=1;refreshAssets();message(std::to_string(ok)+" copiados · "+std::to_string(fail)+" falhas"+(limited||ec?" · lote limitado":""));
 }
 void selectImportItem(int i){
  if(i<0||i>=int(imports.size()))return;auto path=imports[i];if(importDirs[i]){if(withinImportRoot(path)){importFolder=path;scanImports();}return;}
  if(!importModelMode){importProject(path);refreshAssets();return;}
  int t=assetType(path);if(t==1&&importApplyMode<0){importModelFile(path);if(!importing){assetFolder=1;assetSubfolder="Importados";refreshAssets();}return;}
  auto rel=copyAsset(path);if(rel.empty()){message("Falha ao copiar: tamanho, espaço ou acesso");return;}
  if(importApplyMode>=0&&sel()){checkpoint();auto&o=*sel();if(importApplyMode==0)o.raw["soundPath"]=rel;else{o.raw["maps"][mapKey(importApplySlot)]=rel;if(importApplySlot==0)o.raw["nativeAlbedo"]=rel;}dirty=true;}
  importing=false;assetFolder=t;assetSubfolder.clear();refreshAssets();message(filenameOnly(rel)+" importado");
 }
