// ANativeActivity continues to use C++/EGL. These JNI calls only configure
// the Android-owned Window. No app Java class, dex, view or WebView.
static void immersiveWindow(ANativeActivity*a){
#ifdef __ANDROID__
 if(!a||!a->env||!a->clazz)return;JNIEnv*e=a->env;
 if(e->PushLocalFrame(24)<0){if(e->ExceptionCheck())e->ExceptionClear();return;}
 auto clear=[&](){if(e->ExceptionCheck()){e->ExceptionClear();return false;}return true;};
 jclass ac=e->GetObjectClass(a->clazz);
 jmethodID getWindow=ac?e->GetMethodID(ac,"getWindow","()Landroid/view/Window;"):nullptr;clear();
 jobject window=getWindow?e->CallObjectMethod(a->clazz,getWindow):nullptr;clear();
 if(window){
  jclass wc=e->GetObjectClass(window);
  jmethodID add=wc?e->GetMethodID(wc,"addFlags","(I)V"):nullptr;clear();if(add)e->CallVoidMethod(window,add,jint(0x00000480));clear();
  jmethodID fit=wc?e->GetMethodID(wc,"setDecorFitsSystemWindows","(Z)V"):nullptr;clear();if(fit)e->CallVoidMethod(window,fit,JNI_FALSE);clear();
  jmethodID getDecor=wc?e->GetMethodID(wc,"getDecorView","()Landroid/view/View;"):nullptr;clear();
  jobject decor=getDecor?e->CallObjectMethod(window,getDecor):nullptr;clear();
  if(decor){
   jclass vc=e->GetObjectClass(decor);
   jmethodID legacy=vc?e->GetMethodID(vc,"setSystemUiVisibility","(I)V"):nullptr;clear();
   // LAYOUT_STABLE | LAYOUT_HIDE_NAVIGATION | LAYOUT_FULLSCREEN |
   // HIDE_NAVIGATION | FULLSCREEN | IMMERSIVE_STICKY.
   if(legacy)e->CallVoidMethod(decor,legacy,jint(0x1706));clear();
  }
  // Fill the screen on devices with a short-edge camera cutout.
  jmethodID getAttrs=wc?e->GetMethodID(wc,"getAttributes","()Landroid/view/WindowManager$LayoutParams;"):nullptr;clear();
  jobject attrs=getAttrs?e->CallObjectMethod(window,getAttrs):nullptr;clear();
  if(attrs){jclass lc=e->GetObjectClass(attrs);jfieldID cut=lc?e->GetFieldID(lc,"layoutInDisplayCutoutMode","I"):nullptr;clear();
   if(cut&&e->GetIntField(attrs,cut)!=1){e->SetIntField(attrs,cut,1);jmethodID set=wc?e->GetMethodID(wc,"setAttributes","(Landroid/view/WindowManager$LayoutParams;)V"):nullptr;clear();if(set)e->CallVoidMethod(window,set,attrs);clear();}
  }
  jmethodID getController=wc?e->GetMethodID(wc,"getInsetsController","()Landroid/view/WindowInsetsController;"):nullptr;clear();
  jobject controller=getController?e->CallObjectMethod(window,getController):nullptr;clear();
  if(controller){jclass cc=e->GetObjectClass(controller);
   jmethodID behavior=cc?e->GetMethodID(cc,"setSystemBarsBehavior","(I)V"):nullptr;clear();if(behavior)e->CallVoidMethod(controller,behavior,jint(2));clear();
   jmethodID hide=cc?e->GetMethodID(cc,"hide","(I)V"):nullptr;clear();
   jclass tc=e->FindClass("android/view/WindowInsets$Type");clear();
   jmethodID bars=tc?e->GetStaticMethodID(tc,"systemBars","()I"):nullptr;clear();jint mask=bars?e->CallStaticIntMethod(tc,bars):jint(3);clear();
   if(hide)e->CallVoidMethod(controller,hide,mask);clear();
  }
 }
 e->PopLocalFrame(nullptr);
#else
 (void)a;
#endif
}
