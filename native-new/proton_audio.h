// Native OpenSL ES players using local file descriptors (WAV/OGG/MP3).
// One engine and output mix; voices owned exclusively by the app thread.
struct NativeAudio{
#ifdef __ANDROID__
 struct Voice{
  SLObjectItf obj=nullptr;SLPlayItf player=nullptr;SLVolumeItf volume=nullptr;SLSeekItf seek=nullptr;int fd=-1;bool loop=false;
  ~Voice(){if(obj)(*obj)->Destroy(obj);if(fd>=0)close(fd);}
 };
 SLObjectItf engineObj=nullptr,mix=nullptr;SLEngineItf engine=nullptr;
 std::map<std::string,std::unique_ptr<Voice>> voices;
 bool init(){if(engine&&mix)return true;if(engineObj){(*engineObj)->Destroy(engineObj);engineObj=nullptr;engine=nullptr;}
  if(slCreateEngine(&engineObj,0,nullptr,0,nullptr,nullptr)!=SL_RESULT_SUCCESS)return false;
  if((*engineObj)->Realize(engineObj,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS||(*engineObj)->GetInterface(engineObj,SL_IID_ENGINE,&engine)!=SL_RESULT_SUCCESS)return false;
  if((*engine)->CreateOutputMix(engine,&mix,0,nullptr,nullptr)!=SL_RESULT_SUCCESS)return false;
  if((*mix)->Realize(mix,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS){(*mix)->Destroy(mix);mix=nullptr;return false;}return true;}
 void stop(const std::string&id){voices.erase(id);}
 void stopAll(){voices.clear();}
 void gain(const std::string&id,float g){auto it=voices.find(id);if(it==voices.end()||!it->second->volume)return;auto v=it->second->volume;SLmillibel mb=g<=.0001f?SL_MILLIBEL_MIN:SLmillibel(clamp(2000.f*log10f(clamp(g,.0001f,1.f)),-9600,0));(*v)->SetVolumeLevel(v,mb);}
 bool start(const std::string&id,const std::string&path,bool loop,float volume){stop(id);if(voices.size()>=8||!init())return false;auto v=std::make_unique<Voice>();v->fd=open(path.c_str(),O_RDONLY|O_CLOEXEC);if(v->fd<0)return false;struct stat st{};if(fstat(v->fd,&st)||st.st_size<4)return false;
  SLDataLocator_AndroidFD loc={SL_DATALOCATOR_ANDROIDFD,v->fd,0,st.st_size};SLDataFormat_MIME fmt={SL_DATAFORMAT_MIME,nullptr,SL_CONTAINERTYPE_UNSPECIFIED};SLDataSource src={&loc,&fmt};
  SLDataLocator_OutputMix out={SL_DATALOCATOR_OUTPUTMIX,mix};SLDataSink sink={&out,nullptr};
  const SLInterfaceID ids[]={SL_IID_VOLUME,SL_IID_SEEK};const SLboolean req[]={SL_BOOLEAN_FALSE,SL_BOOLEAN_FALSE};
  if((*engine)->CreateAudioPlayer(engine,&v->obj,&src,&sink,2,ids,req)!=SL_RESULT_SUCCESS)return false;
  if((*v->obj)->Realize(v->obj,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS||(*v->obj)->GetInterface(v->obj,SL_IID_PLAY,&v->player)!=SL_RESULT_SUCCESS)return false;
  (*v->obj)->GetInterface(v->obj,SL_IID_VOLUME,&v->volume);(*v->obj)->GetInterface(v->obj,SL_IID_SEEK,&v->seek);v->loop=loop;
  if(loop&&v->seek)(*v->seek)->SetLoop(v->seek,SL_BOOLEAN_TRUE,0,SL_TIME_UNKNOWN);
  auto p=v->player;voices[id]=std::move(v);gain(id,volume);if((*p)->SetPlayState(p,SL_PLAYSTATE_PLAYING)!=SL_RESULT_SUCCESS){stop(id);return false;}return true;}
 bool active(const std::string&id){auto it=voices.find(id);if(it==voices.end())return false;auto p=it->second->player;SLuint32 state=0;return p&&(*p)->GetPlayState(p,&state)==SL_RESULT_SUCCESS&&state==SL_PLAYSTATE_PLAYING;}
 void paused(bool b){for(auto&x:voices){auto p=x.second->player;if(p)(*p)->SetPlayState(p,b?SL_PLAYSTATE_PAUSED:SL_PLAYSTATE_PLAYING);}}
 ~NativeAudio(){stopAll();if(mix)(*mix)->Destroy(mix);if(engineObj)(*engineObj)->Destroy(engineObj);}
#else
 bool start(const std::string&,const std::string&,bool,float){return false;}void stop(const std::string&){}void stopAll(){}void gain(const std::string&,float){}bool active(const std::string&){return false;}void paused(bool){}
#endif
};
