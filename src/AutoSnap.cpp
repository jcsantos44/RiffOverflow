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
constexpr char product[]="Auto Snap";
constexpr wchar_t heading[]=L"AUTO SNAP    /    Transientes por frequencia";
constexpr Param spec[]={
{"Snap",L"Ataque",L"","dB",0,10,.65},
{"Damp",L"Secar cauda",L"","dB",0,18,.65},
{"Sense",L"Sensibilidade",L"","%",0,100,.65},
{"Floor",L"Piso por banda",L"","dB",-90,-30,.4},
{"Window",L"Janela de ataque",L"","ms",6,55,.36},
{"Memory",L"Memoria da cauda",L"","ms",40,320,.42},
{"Mix",L"Mistura",L"","%",0,100,1},
{"Output",L"Saida",L"","dB",-15,0,.46}};
constexpr int N=8,MAX=8192;
double db(double x){return std::pow(10.,x/20);}
double clip(double x){return std::clamp(x,0.,1.);}
using Z=std::complex<float>;
struct Shaper{
 AEffect fx{}; Host host=nullptr;
 struct Rect{short top,left,bottom,right;} rect{0,0,510,744};
 HWND combo=nullptr;float opening[N]{}; HWND panel=nullptr,slider[N]{},value[N]{};
 std::atomic<float> p[N];
 double sr=48000;
 int pos=0,len=2048,hop=128,rev[MAX]{};
 Z ring[MAX]{},result[MAX]{},a[MAX]{},tw[MAX/2]{};
 float win[MAX]{};
 double level[MAX/2+1]{},ref[MAX/2+1]{},move[MAX/2+1]{};
 Shaper(){for(int i=0;i<N;i++)p[i]=float(spec[i].def);}
 void reset(){
  pos=0;len=sr>96000?8192:sr>48000?4096:sr>=32000?2048:1024;
  hop=len/16;fx.initialDelay=len;
  for(int i=0;i<len;i++){
   ring[i]=result[i]=Z{};win[i]=float(.5-.5*std::cos(2*PI*i/len));
   rev[i]=(rev[i>>1]>>1)|((i&1)*(len/2));
   if(i<len/2)tw[i]=std::polar(1.f,float(-2*PI*i/len));
   if(i<=len/2)ref[i]=move[i]=0;
  }
 }
 void fft(bool inv){
  for(int i=0;i<len;i++)if(i<rev[i])std::swap(a[i],a[rev[i]]);
  for(int b=2;b<=len;b*=2)for(int j=0;j<len;j+=b)for(int k=0;k<b/2;k++){
   Z w=tw[k*(len/b)],y=a[j+k+b/2]*(inv?std::conj(w):w),x=a[j+k];
   a[j+k]=x+y;a[j+k+b/2]=x-y;
  }
 }
 void frame(const double* v){
  // L and R packed into one complex FFT. Shared spectral gains preserve stereo.
  const int mask=len-1,h=len/2;
  for(int j=0;j<len;j++)a[j]=ring[(pos+j)&mask]*win[j];
  fft(false);
  double floor=db(v[3]),threshold=.36-.0032*v[2],ms=1000.*hop/sr;
  const double rise=-std::expm1(-ms/v[4]),fall=-std::expm1(-ms/v[5]);
  for(int k=0;k<=h;k++){
   level[k]=std::sqrt(double(std::norm(a[k]))+std::norm(a[(-k)&mask]))*2./len;
  }
  for(int k=0;k<=h;k++){
   double x=level[k],r=ref[k];
   double flux=(x-r)/(x+r+floor);
   // Suppress quiet bins and leakage from much stronger neighbors.
   double neighbor=std::max(level[std::max(0,k-1)],level[std::min(h,k+1)]);
   double focus=clip(4*x/(neighbor+floor))*clip((std::max(x,r)-floor)/(3*floor));
   double boost=clip((flux-threshold)/.5),cut=clip((-flux-threshold)/.5);
   double target=focus*(v[0]*boost-v[1]*cut);
   ref[k]+= (x>r?rise:fall)*(x-r);
   if(ref[k]<1e-14)ref[k]=0;
   move[k]+=.65*(target-move[k]);
   if(std::abs(move[k])<1e-10)move[k]=0;
  }
  for(int k=0;k<=h;k++){
   double m=.7*move[k]+.15*(move[std::max(0,k-1)]+move[std::min(h,k+1)]);
   float gain=float(db(m)-1);
   a[k]*=gain;if(k>0&&k<h)a[len-k]*=gain;
  }
  fft(true);
  // Residual only. 16 overlapping Hann windows sum to 6 after squaring.
  for(int j=0;j<len;j++)result[(pos+j)&mask]+=a[j]*(win[j]/(6.f*len));
 }
};
Shaper* state(AEffect* e){return static_cast<Shaper*>(e->object);}
float get(AEffect* e,int i){return unsigned(i)<N?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float v){if(unsigned(i)<N&&std::isfinite(v))state(e)->p[i]=std::clamp(v,0.f,1.f);}
double val(AEffect* e,int i){return spec[i].lo+(spec[i].hi-spec[i].lo)*get(e,i);}
void process(AEffect* e,float** in,float** out,int n){
 if(!in||!out||!in[0]||!in[1]||!out[0]||!out[1])return;
 auto& s=*state(e);double v[N];for(int i=0;i<N;i++)v[i]=val(e,i);
 float mix=float(v[6]*.01),trim=float(db(v[7]));
 for(int j=0;j<n;j++){
  int i=s.pos;
  Z y=(s.ring[i]+s.result[i]*mix)*trim;
  s.result[i]=Z{};s.ring[i]=Z(in[0][j],in[1][j]);
  out[0][j]=std::clamp(y.real(),-.95f,.95f);
  out[1][j]=std::clamp(y.imag(),-.95f,.95f);
  s.pos=(i+1)&(s.len-1);if(s.pos%s.hop==0)s.frame(v);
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
 {L"Natural",{.3,.27,.4,.42,.22,.23,.82,.46}},
 {L"Bateria seca",{.73,.85,.62,.45,.25,.55,1,.46}},
 {L"Ataque forte",{.92,.3,.62,.38,.48,.35,1,.36}},
 {L"Encurtar sem realce",{0,.85,.68,.42,.25,.66,1,.46}},
 {L"Rapido e preciso",{.61,.6,.76,.35,.12,.18,.96,.46}},
};
constexpr const wchar_t* guide[]={
 L"Realca apenas as frequencias que sobem de repente.",
 L"Reduz cada faixa enquanto a energia dela cai.",
 L"Mais sensibilidade detecta variacoes menores.",
 L"Suba para ignorar ruido e eventos muito fracos.",
 L"Mais tempo prolonga o realce de cada ataque.",
 L"Mais tempo mantem o corte enquanto o som decai.",
 L"Em 0%, passa o original com o mesmo atraso.",
 L"Volume fixo. Reduza se houver saturacao."};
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
 case 49:return 700;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=N;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x41534E37;e.version=700;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;s->reset();return &e;
}
