// Exact editor snapshots kept in the app's private disk cache; not Android swap.
struct HistoryFile {
 std::string path;size_t size=0;
 ~HistoryFile(){if(!path.empty())unlink(path.c_str());}
};
inline J snapshotObject(const Obj&o){
 J j=J::object();
 j["raw"]=o.raw;
#define H(k) j[#k]=o.k
 H(id);H(kind);H(color);H(uid);H(name);H(type);H(parent);H(modelPath);H(physics);H(collision);H(material);H(bodyMode);
 H(tintCustom);H(visible);H(dynamic);H(customCollider);H(parentRotation);H(animPlay);H(animLoop);H(animClip);H(layer);H(mask);
#undef H
 for(auto v:{std::pair<const char*,V3>{"p",o.p},{"rot",o.rot},{"s",o.s},{"vel",o.vel},{"half",o.half},{"center",o.center},{"colSize",o.colSize},{"colOff",o.colOff}}){J a=J::array();for(float f:{v.second.x,v.second.y,v.second.z})a.a.emplace_back(double(f));j[v.first]=std::move(a);}
 J tint=J::array();for(float f:{o.tint.r,o.tint.g,o.tint.b,o.tint.a})tint.a.emplace_back(double(f));j["tint"]=std::move(tint);
 j["restitution"]=double(o.restitution);j["animSpeed"]=double(o.animSpeed);j["animTime"]=double(o.animTime);
 return j;
}
inline Obj restoreSnapshotObject(const J&j){
 Obj o;
#define HI(k) o.k=j.get(#k).integer(o.k)
#define HS(k) o.k=j.get(#k).str(o.k)
#define HB(k) o.k=j.get(#k).boolean(o.k)
#define HF(k) o.k=float(j.get(#k).number(o.k))
 HI(id);HI(kind);HI(color);HI(animClip);HI(layer);HI(mask);
 HS(uid);HS(name);HS(type);HS(parent);HS(modelPath);HS(physics);HS(collision);HS(material);HS(bodyMode);
 HB(tintCustom);HB(visible);HB(dynamic);HB(customCollider);HB(parentRotation);HB(animPlay);HB(animLoop);
 HF(restitution);HF(animSpeed);HF(animTime);
#undef HI
#undef HS
#undef HB
#undef HF
 for(auto v:{std::pair<const char*,V3*>{"p",&o.p},{"rot",&o.rot},{"s",&o.s},{"vel",&o.vel},{"half",&o.half},{"center",&o.center},{"colSize",&o.colSize},{"colOff",&o.colOff}}){const auto&a=j.get(v.first);if(a.a.size()!=3)throw std::runtime_error("Snapshot inválido");*v.second={float(a.at(0).number()),float(a.at(1).number()),float(a.at(2).number())};}
 auto&t=j.get("tint");if(t.a.size()!=4||o.kind<0||o.kind>16||o.color<0||o.color>5)throw std::runtime_error("Snapshot inválido");
 o.tint={float(t.at(0).number()),float(t.at(1).number()),float(t.at(2).number()),float(t.at(3).number())};o.raw=j.get("raw");return o;
}
struct Snapshot{
 std::vector<Obj> data;int nextId=1,selected=-1;J ui,environment;int uiIndex=-1;bool nativeFPS=false;std::shared_ptr<HistoryFile> disk;
 size_t bytes()const{return disk?disk->size:0;}
 bool archive(const std::string&folder,size_t budget){
  if(disk||budget==0)return false;
  try{J j=J::object(),arr=J::array();for(const auto&o:data)arr.a.push_back(snapshotObject(o));j["objects"]=std::move(arr);j["ui"]=ui;j["environment"]=environment;
   auto s=pj::dump(j);if(s.empty()||s.size()>std::min(budget,size_t(16*1024*1024)))return false;
   // Validate serialization before dropping the only RAM copy.
   auto verified=pj::parse(s);if(verified.get("objects").a.size()!=data.size())return false;
   std::error_code ec;std::filesystem::create_directories(folder,ec);if(ec)return false;
   auto file=std::make_shared<HistoryFile>();std::string pattern=folder+"/snap-XXXXXX";std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);int fd=mkstemp(name.data());if(fd<0)return false;file->path=name.data();
   size_t offset=0;while(offset<s.size()){ssize_t n=write(fd,s.data()+offset,s.size()-offset);if(n<0&&errno==EINTR)continue;if(n<=0)break;offset+=size_t(n);}int result=close(fd);if(offset!=s.size()||result!=0)return false;
   file->size=s.size();disk=std::move(file);std::vector<Obj>().swap(data);ui=J();environment=J();return true;
  }catch(...){return false;}
 }
 bool hydrate(){
  if(!disk)return true;
  try{pio::MappedFile map(disk->path,16*1024*1024);if(map.view.size()!=disk->size)return false;auto j=pj::parse(std::string(reinterpret_cast<const char*>(map.view.data()),map.view.size()));
   auto&arr=j.get("objects");if(arr.t!=J::Arr||arr.a.size()>maxObjs)return false;std::vector<Obj> decoded;decoded.reserve(arr.a.size());for(auto&v:arr.a)decoded.push_back(restoreSnapshotObject(v));
   data=std::move(decoded);ui=j.get("ui");environment=j.get("environment");disk.reset();return true;
  }catch(...){return false;}
 }
};
