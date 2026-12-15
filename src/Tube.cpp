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
#include <complex>
#include <immintrin.h>
#include "oversampling.h"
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
constexpr double PI=3.141592653589793;
struct Param{const char* key;const wchar_t* title;const wchar_t* hint;const char* unit;double lo,hi,def;};
constexpr char product[]="Tube Harmonics";
constexpr wchar_t heading[]=L"03    TUBE    /    Saturacao criativa 4x";
constexpr Param spec[]={
{"Drive",L"Drive",L"Excitacao com compensacao de ganho","dB",0,36,.6},
{"Even",L"Pares",L"Assimetria e segundo harmonico","%",0,100,.72},
{"Odd",L"Impares",L"Curvatura e terceiro harmonico","%",0,100,.80},
{"Bias",L"Polaridade",L"Inverte os pares abaixo de zero","%",-100,100,1},
{"Weight",L"Peso",L"Graves antes da saturacao em 185 Hz","dB",-8,8,.6},
{"Air",L"Brilho",L"Agudos depois da saturacao em 3 kHz","dB",-9,6,.6},
{"Mix",L"Mistura",L"Original com atraso compensado","%",0,100,.94},
{"Output",L"Saida",L"Nivel final com protecao de pico","dB",-15,3,.77}};
constexpr int N=8, Max=9217;
double db(double x){return std::pow(10.,x/20);}
double clip(double x){return std::clamp(x,0.,1.);}
double protect(double x){
 if(std::abs(x)<.78)return x;
 return std::copysign(.78+.17*std::tanh((std::abs(x)-.78)/.17),x);
}
struct Channel{double low=0,top=0,dc=0,in[33]{},os[132]{};};
struct Shaper{
 AEffect fx{}; Host host=nullptr;
 struct Rect{short top,left,bottom,right;} rect{0,0,510,744}; HWND combo=nullptr; float opening[N]{};
 HWND panel=nullptr,slider[N]{},value[N]{};
 std::atomic<float> p[N];std::atomic<float> peak{0};
 double sr=48000,fast=0,slow=0,gain=1;Channel ch[2]{};
 int pos=0,len=0;
 Shaper(){for(int i=0;i<N;i++)p[i]=float(spec[i].def);}
 void reset(){
  fast=slow=0;gain=1;pos=0;ch[0]=ch[1]=Channel{};
  fx.initialDelay=32;
 }
};
Shaper* state(AEffect* e){return static_cast<Shaper*>(e->object);}
float get(AEffect* e,int i){return unsigned(i)<N?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float v){if(unsigned(i)<N&&std::isfinite(v))state(e)->p[i]=std::clamp(v,0.f,1.f);}
double val(AEffect* e,int i){return spec[i].lo+(spec[i].hi-spec[i].lo)*get(e,i);}
void process(AEffect* e,float** in,float** out,int n){
 if(!in||!out||!in[0]||!in[1]||!out[0]||!out[1])return;
 auto& s=*state(e);double v[N];for(int i=0;i<N;i++)v[i]=val(e,i);
 double mix=v[6]*.01,trim=db(v[7]);
 double drive=db(v[0]),even=.55*v[1]*.01*v[3]*.01,odd=v[2]*.01;
 double lo=-std::expm1(-2*PI*185/s.sr),hi=-std::expm1(-2*PI*3000/s.sr),dc=-std::expm1(-2*PI*9/s.sr);
 double bass=db(v[4])-1,air=db(v[5])-1,makeup=1+odd*(std::sqrt(1+.006*drive*drive)-1);
 for(int j=0;j<n;j++){
  for(int i=0;i<2;i++){
   double dry=in[i][j],wet;
   auto& c=s.ch[i];
   std::memmove(c.in+1,c.in,32*sizeof(double));c.in[0]=dry;
   dry=c.in[32];std::memmove(c.os+4,c.os,128*sizeof(double));
   for(int phase=0;phase<4;phase++){
    double u=0;for(int k=phase;k<129;k+=4)u+=osfir[k]*c.in[k/4];
    u*=4;
    // Low shelf at the oversampled rate.
    c.low+=lo*.25*(u-c.low);u+=bass*c.low;
    double a=std::tanh(drive*u);
    c.os[3-phase]=makeup*((1-odd)*u+(odd*a+even*a*a)/drive);
   }
   wet=0;for(int k=0;k<129;k++)wet+=osfir[k]*c.os[k+3];
   c.dc+=dc*(wet-c.dc);wet-=c.dc;c.top+=hi*(wet-c.top);wet+=air*(wet-c.top);
   out[i][j]=float(protect((dry+mix*(wet-dry))*trim));
  }
 }
}
void closePanel(Shaper* s){if(s->panel)DestroyWindow(s->panel);}
void refresh(Shaper* s,int i){
 float v=get(&s->fx,i);
 SendMessageW(s->slider[i],TBM_SETPOS,TRUE,long(v*1000+.5f));
 wchar_t str[48];swprintf_s(str,L"%.2f %hs",val(&s->fx,i),spec[i].unit);
 SetWindowTextW(s->value[i],str);
}
void change(Shaper* s,int i,float f){
 set(&s->fx,i,f);refresh(s,i);
 if(s->host)s->host(&s->fx,0,i,0,nullptr,get(&s->fx,i));
}
struct Preset{const wchar_t* name; double value[N];};
constexpr Preset bank[]={
 {L"Calor suave",{0.35,0.55,0.32,0.9,0.57,0.55,0.63,0.77}},
 {L"V\u00e1lvula quente",{0.62,0.95,0.45,1,0.68,0.38,0.88,0.72}},
 {L"\u00cdmpares e textura",{0.68,0.05,0.99,0.5,0.47,0.72,0.94,0.68}},
 {L"Fuzz pesado",{0.88,0.65,1,0.16,0.68,0.44,1,0.6}},
 {L"Voz aveludada",{0.51,0.81,0.36,0.9,0.43,0.35,0.78,0.78}},
};
constexpr const wchar_t* guide[]={L"Aumente para comprimir e distorcer mais as notas.",L"Acrescenta harm\u00f4nicos pares e uma cor mais quente.",L"Mais harm\u00f4nicos \u00edmpares d\u00e3o aspereza ao som.",L"Em 0%, corta os pares. Abaixo de 0%, inverte o sinal deles.",L"Graves mais fortes saturam mais cedo.",L"Clareia ou suaviza os agudos depois da distor\u00e7\u00e3o.",L"Reduza para recuperar o som limpo original.",L"Compensa o volume sem alterar a satura\u00e7\u00e3o."};
constexpr int choices=sizeof(bank)/sizeof(bank[0])+1;
double presetValue(int index,int i){return index==0?spec[i].def:bank[index-1].value[i];}
void showPreset(Shaper* s){
 int chosen=choices+1;
 for(int j=0;j<choices;j++){
  bool same=true;
  for(int i=0;i<N;i++)if(std::abs(get(&s->fx,i)-presetValue(j,i))>.00005)same=false;
  if(same){chosen=j;break;}
 }
 SendMessageW(s->combo,CB_SETCURSEL,chosen,0);
}
void applyPreset(Shaper* s,int j){
 if(j>=0&&j<=choices){
  for(int i=0;i<N;i++)change(s,i,j==choices?s->opening[i]:float(presetValue(j,i)));
 }
 showPreset(s);
}
LRESULT CALLBACK panelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 auto* s=reinterpret_cast<Shaper*>(data);
 if(msg==WM_NCDESTROY){RemoveWindowSubclass(w,panelProc,id);s->panel=nullptr;}
 if(msg==WM_HSCROLL&&lp){
  for(int i=0;i<N;i++)if(s->slider[i]==reinterpret_cast<HWND>(lp)){
   change(s,i,float(SendMessageW(s->slider[i],TBM_GETPOS,0,0))*.001f);showPreset(s);return 0;
  }
 }
 if(msg==WM_COMMAND&&LOWORD(wp)==104&&HIWORD(wp)==CBN_SELCHANGE){
  applyPreset(s,int(SendMessageW(s->combo,CB_GETCURSEL,0,0)));return 0;
 }
 if(msg==WM_COMMAND&&HIWORD(wp)==BN_CLICKED){
  int cmd=LOWORD(wp);
  if(cmd==101)applyPreset(s,0);
  if(cmd==102)change(s,6,0);
  if(cmd==103)change(s,6,1);
  showPreset(s);
  return 0;
 }
 return DefSubclassProc(w,msg,wp,lp);
}
bool openPanel(Shaper* s,HWND parent){
 if(!IsWindow(parent))return false;
 closePanel(s);
 INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES};InitCommonControlsEx(&ic);
 auto child=[](HWND par,LPCWSTR cls,LPCWSTR txt,int x,int y,int width,int height,DWORD flags,int id=0){
  HWND h=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|flags,x,y,width,height,par,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
  SendMessageW(h,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);return h;
 };
 HWND w=s->panel=child(parent,L"STATIC",L"",0,0,744,510,WS_CLIPCHILDREN);
 if(!w||!SetWindowSubclass(w,panelProc,1,reinterpret_cast<DWORD_PTR>(s))){closePanel(s);return false;}
 child(w,L"STATIC",heading,16,15,350,23,0);
 child(w,L"STATIC",L"Preset",396,15,55,23,0);
 s->combo=child(w,L"COMBOBOX",L"",450,9,276,265,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,104);
 auto add=[&](const wchar_t* label){SendMessageW(s->combo,CB_ADDSTRING,0,(LPARAM)label);};
 add(L"Default");
 for(const auto& preset:bank)add(preset.name);
 add(L"Ao abrir - recuperar ajustes");
 add(L"Personalizado");
 for(int i=0;i<N;i++)s->opening[i]=get(&s->fx,i);
 showPreset(s);
 for(int i=0;i<N;i++){
  int y=43+i*49;
  child(w,L"STATIC",spec[i].title,16,y,190,18,0);
  child(w,L"STATIC",guide[i],16,y+18,390,22,0);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",411,y+3,217,30,TBS_NOTICKS|WS_TABSTOP,200+i);
  s->value[i]=child(w,L"STATIC",L"",631,y+7,95,21,SS_RIGHT);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  SendMessageW(s->slider[i],TBM_SETPAGESIZE,0,25);
  refresh(s,i);
 }
 child(w,L"BUTTON",L"Default",16,449,167,32,WS_TABSTOP,101);
 child(w,L"BUTTON",L"Mix 0%  /  original",380,449,165,32,WS_TABSTOP,102);
 child(w,L"BUTTON",L"Mix 100%  /  efeito",559,449,167,32,WS_TABSTOP,103);
 return true;
}
intptr_t dispatch(AEffect* e,int op,int i,intptr_t,void* ptr,float opt){
 switch(op){
 case 13:if(!ptr)return 0;*static_cast<Shaper::Rect**>(ptr)=&state(e)->rect;return 1;
 case 14:return openPanel(state(e),static_cast<HWND>(ptr));
 case 15:closePanel(state(e));return 1;
 case 1:closePanel(state(e));delete state(e);return 1;
 case 10:if(opt>=8000&&opt<=192000)state(e)->sr=opt;state(e)->reset();return 1;
 case 12:state(e)->reset();return 1;
 case 6:case 7:case 8:if(ptr&&unsigned(i)<N){
  if(op==7)snprintf((char*)ptr,8,"%.2f",val(e,i));
  else strncpy_s((char*)ptr,8,op==8?spec[i].key:spec[i].unit,_TRUNCATE);
 }return 1;
 case 0:case 11:case 19:case 35:return 1;
 case 45:case 47:case 48:if(ptr)strncpy_s((char*)ptr,32,product,_TRUNCATE);return 1;
 case 49:return 400;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=N;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x52534430+3;e.version=500;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;s->reset();return &e;
}
