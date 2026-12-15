#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
struct AEffect;
using Host = intptr_t (__cdecl*)(AEffect*,int32_t,int32_t,intptr_t,void*,float);
using Process = void (__cdecl*)(AEffect*,float**,float**,int32_t);
using Set = void (__cdecl*)(AEffect*,int32_t,float);
using Get = float (__cdecl*)(AEffect*,int32_t);
struct AEffect {
    int32_t magic; Host dispatcher; Process process; Set setParameter; Get getParameter;
    int32_t numPrograms,numParams,numInputs,numOutputs,flags;
    void* resvd1; void* resvd2; int32_t initialDelay,realQualities,offQualities;
    float ioRatio; void* object; void* user; int32_t uniqueID,version;
    Process processReplacing; void* processDoubleReplacing; char future[56];
};
namespace {
struct Shaper {
 AEffect fx{};
 Host host=nullptr;
 struct Rect{short top,left,bottom,right;} rect{0,0,190,480};
 HWND panel=nullptr,slider[3]{},value[3]{};
 std::atomic<float> p[3]{{.5f},{.375f},{1.f}};
 double sr=48000,fast=0,slow=0,gain=1;
 void reset(){fast=slow=0;gain=1;}
};
Shaper* state(AEffect* e){return static_cast<Shaper*>(e->object);}
float get(AEffect* e,int i){return unsigned(i)<3?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float v){if(unsigned(i)<3&&std::isfinite(v))state(e)->p[i]=std::clamp(v,0.f,1.f);}
void process(AEffect* e,float** in,float** out,int n){
 auto& s=*state(e);
 auto coef=[&](double ms){return 1-std::exp(-1000/(ms*s.sr));};
 const double fa=coef(.45),fr=coef(18),sa=coef(21),sr=coef(110),ga=coef(.22),gr=coef(6);
 const double attack=3*get(e,0),tail=2*get(e,1),mix=get(e,2);
 for(int j=0;j<n;j++){
  float l=in[0][j],r=in[1][j];
  double x=std::max(std::abs(l),std::abs(r));
  s.fast+=(x-s.fast)*(x>s.fast?fa:fr);
  s.slow+=(x-s.slow)*(x>s.slow?sa:sr);
  if(s.slow<1e-15&&s.fast<1e-15){s.reset();}
  // Stereo-linked envelope difference. Dead band avoids modulation on steady tones.
  double d=(s.fast-s.slow)/(s.fast+s.slow+.0003);
  double db=attack*std::clamp((d-.12)/.65,0.,1.)-tail*std::clamp((-d-.12)/.55,0.,1.);
  double target=std::exp(db*mix*.11512925465);
  s.gain+=(target-s.gain)*(target>s.gain?ga:gr);
  out[0][j]=float(l*s.gain);out[1][j]=float(r*s.gain);
 }
}
void closePanel(Shaper* s){
 if(s->panel)DestroyWindow(s->panel);
}
void refresh(Shaper* s,int i){
 float p=get(&s->fx,i);
 SendMessageW(s->slider[i],TBM_SETPOS,TRUE,long(p*1000+.5f));
 wchar_t str[32];
 if(i==2)swprintf_s(str,L"%.1f %%",100.*p);
 else swprintf_s(str,L"%+.2f dB",p*(i==0?3.:-2.));
 SetWindowTextW(s->value[i],str);
}
LRESULT CALLBACK panelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 auto* s=reinterpret_cast<Shaper*>(data);
 if(msg==WM_NCDESTROY){
  RemoveWindowSubclass(w,panelProc,id);s->panel=nullptr;
 }
 if(msg==WM_HSCROLL&&lp){
  for(int i=0;i<3;i++)if(s->slider[i]==reinterpret_cast<HWND>(lp)){
   float p=float(SendMessageW(s->slider[i],TBM_GETPOS,0,0))*.001f;
   set(&s->fx,i,p);refresh(s,i);
   if(s->host)s->host(&s->fx,0,i,0,nullptr,get(&s->fx,i));
   return 0;
  }
 }
 return DefSubclassProc(w,msg,wp,lp);
}
bool openPanel(Shaper* s,HWND parent){
 if(!IsWindow(parent))return false;
 closePanel(s);
 INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES};InitCommonControlsEx(&ic);
 auto child=[](HWND par,LPCWSTR cls,LPCWSTR txt,int x,int y,int width,int height,DWORD flags){
  HWND h=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|flags,x,y,width,height,par,nullptr,GetModuleHandleW(nullptr),nullptr);
  SendMessageW(h,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);return h;
 };
 HWND w=s->panel=child(parent,L"STATIC",L"",0,0,480,190,WS_CLIPCHILDREN);
 if(!w||!SetWindowSubclass(w,panelProc,1,reinterpret_cast<DWORD_PTR>(s))){closePanel(s);return false;}
 child(w,L"STATIC",L"ROOM TRANSIENT     /     Stereo linked",16,14,440,21,0);
 const wchar_t* names[]={L"Attack",L"Tail cut",L"Mix"};
 for(int i=0;i<3;i++){
  int y=44+i*45;
  child(w,L"STATIC",names[i],16,y+6,80,22,0);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",96,y,270,32,TBS_NOTICKS|WS_TABSTOP);
  s->value[i]=child(w,L"STATIC",L"",370,y+6,94,22,SS_RIGHT);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  refresh(s,i);
 }
 return true;
}
intptr_t dispatch(AEffect* e,int op,int i,intptr_t,void* ptr,float opt){
 const char* names[]={"Attack","TailCut","Mix"};
 switch(op){
 case 13:if(!ptr)return 0;*static_cast<Shaper::Rect**>(ptr)=&state(e)->rect;return 1;
 case 14:return openPanel(state(e),static_cast<HWND>(ptr));
 case 15:closePanel(state(e));return 1;
 case 1:closePanel(state(e));delete state(e);return 1;
 case 10:if(opt>=8000&&opt<=768000)state(e)->sr=opt;state(e)->reset();return 1;
 case 12:state(e)->reset();return 1;
 case 6:case 7:case 8:if(ptr&&unsigned(i)<3){
  if(op==7)snprintf((char*)ptr,8,"%.2f",get(e,i)*(i==0?3.:i==1?2.:100.));
  else strncpy_s((char*)ptr,8,op==8?names[i]:(i==2?"%":"dB"),_TRUNCATE);
 }return 1;
 case 0:case 11:case 19:return 1;
 case 35:return 1;
 case 45:case 47:case 48:if(ptr)strncpy_s((char*)ptr,32,"Room Transient",_TRUNCATE);return 1;
 case 49:return 100;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();
 if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=3;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x52545331;e.version=100;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;return &e;
}
