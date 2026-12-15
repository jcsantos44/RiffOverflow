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
constexpr char product[]="Ember Harmonic Lab";
constexpr int N=17,OS=8,D=48,L=D*OS+1;
constexpr Param spec[]={
{"Drive",L"Drive",L"Empurra o sinal para a parte curva da onda.","dB",0,42,.5},
{"Even",L"Pares",L"For\u00e7a geral dos est\u00e1gios H2, H4 e H6.","%",0,200,.55},
{"Odd",L"\u00cdmpares",L"For\u00e7a geral dos est\u00e1gios H3, H5 e H7.","%",0,125,.5},
{"Phase",L"Polaridade dos pares",L"Inverte a assimetria. No centro, os pares somem.","%",-100,100,1},
{"H2",L"H2    /    Corpo",L"Curvatura assim\u00e9trica com \u00eanfase na oitava.","%",0,100,.78},
{"H3",L"H3    /    Compress\u00e3o",L"Arredonda os dois picos e adiciona densidade.","%",0,100,.72},
{"H4",L"H4    /    Cor",L"Segunda curva par. Pode cancelar parte de H2.","%",0,100,.12},
{"H5",L"H5    /    Gr\u00e3o",L"Real\u00e7a a textura das m\u00e9dias intensidades.","%",0,100,.09},
{"H6",L"H6    /    Vidro",L"Adiciona contornos pares mais complexos.","%",0,100,.045},
{"H7",L"H7    /    Fio",L"Mais aresta. Pode soar agressivo em acordes.","%",0,100,.02},
{"Sag",L"Sag",L"Golpes fortes reduzem o drive por alguns instantes.","dB",0,15,.2},
{"LowCut",L"Graves limpos",L"Deixa os graves passarem com menos distor\u00e7\u00e3o.","Hz",0,550,.10},
{"Tone",L"Teto de brilho",L"Suaviza s\u00f3 o sinal gerado acima deste ponto.","Hz",1200,20000,.48},
{"Mix",L"Mistura",L"Combina original e efeito alinhados no tempo.","%",0,100,.8},
{"Output",L"Sa\u00edda",L"Ganho comum. N\u00e3o muda ao escolher um preset.","dB",-24,6,.8},
{"Listen",L"Ouvir",L"","",0,4,0},
{"Lift",L"Compensa\u00e7\u00e3o",L"Recupera o n\u00edvel dos est\u00e1gios com drive alto.","%",0,100,.31}};
constexpr const wchar_t* modes[]={L"Processado",L"Original",L"Delta",L"S\u00f3 pares",L"S\u00f3 \u00edmpares"};
constexpr const wchar_t* notes[]={
 L"Compara\u00e7\u00e3o com o mesmo atraso e ganho final. A prote\u00e7\u00e3o de pico atua em todos os modos.",
 L"Sinal original alinhado. O controle de sa\u00edda continua ativo.",
 L"Diferen\u00e7a antes da prote\u00e7\u00e3o de pico. Segue a mistura e inclui a compress\u00e3o.",
 L"Somente a contribui\u00e7\u00e3o assim\u00e9trica. Em acordes voc\u00ea tamb\u00e9m ouvir\u00e1 intermodula\u00e7\u00e3o.",
 L"Somente a contribui\u00e7\u00e3o sim\u00e9trica. Inclui a parcela da fundamental retirada pela compress\u00e3o."};
struct Preset{const wchar_t* name; double value[N];};
constexpr Preset bank[]={
 {L"Triodo   /   pares",{.48,.66,0,1,.85,0,.06,0,.02,0,.1,.12,.39,.9,.8,0,.25}},
 {L"Push-pull   /   \u00edmpares",{.58,0,.74,1,0,.84,0,.14,0,.04,.28,.06,.48,.86,.8,0,.46}},
 {L"Veludo   /   voz",{.39,.54,.42,1,.83,.67,.06,.04,0,0,.35,.33,.21,.72,.8,0,.27}},
 {L"Ferro   /   baixo",{.54,.72,.51,1,.94,.73,.16,.08,.02,.01,.29,0,.13,.84,.8,0,.27}},
 {L"Brasa   /   guitarra",{.62,.52,.72,.04,.71,.78,.24,.26,.09,.13,.35,.42,.39,.85,.8,0,.44}},
 {L"Overdrive   /   esteroides",{.79,.87,.79,1,.98,.93,.36,.27,.19,.15,.4,.15,.35,.95,.8,0,.69}},
 {L"Reator   /   fuzz",{.92,1,.92,0,1,.89,.58,.57,.33,.4,.2,.1,.29,.97,.8,0,.89}},
 {L"Zero   /   laborat\u00f3rio",{.45,.5,.8,1,0,0,0,0,0,0,0,0,1,1,.8,0,0}}
};
constexpr int choices=1+sizeof(bank)/sizeof(bank[0]);
double db(double d){return exp(d*.1151292546497);}
struct Frame{
 double in[D+1]{},delta[L+OS]{},lp=0,dc=0,top=0;
};
struct Shaper{
 AEffect fx{};Host host=nullptr;
 struct Rect{short top,left,bottom,right;}rect{0,0,734,880};
 HWND panel=nullptr,combo=nullptr,listen=nullptr,desc=nullptr,chart=nullptr,slider[N]{},value[N]{};
 std::atomic<float> p[N];float opening[N]{};
 double sr=48000,kernel[L]{},current[N]{},mode[5]{},lim=1,env=0;
 Frame ch[2]{};bool first=true;
 Shaper(){
  for(int i=0;i<N;i++)p[i]=float(spec[i].def);
  // Matched, linear-phase interpolation and decimation. Each FIR delays 24 base samples.
  double sum=0;
  for(int j=0;j<L;j++){
   double x=PI*(j-L/2)*.91/OS,t=2*PI*j/(L-1);
   kernel[j]=(x==0?1:sin(x)/x)*(.42-.5*cos(t)+.08*cos(2*t));sum+=kernel[j];
  }
  for(auto& k:kernel)k/=sum;
 }
 void reset(){fx.initialDelay=D;first=true;env=0;lim=1;ch[0]=ch[1]=Frame{};}
};
Shaper* state(AEffect* e){return static_cast<Shaper*>(e->object);}
float get(AEffect* e,int i){return unsigned(i)<N?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float f){if(unsigned(i)<N&&std::isfinite(f))state(e)->p[i]=std::clamp(f,0.f,1.f);}
double val(AEffect* e,int i){double x=spec[i].lo+get(e,i)*(spec[i].hi-spec[i].lo);return i==15?round(x):x;}
void process(AEffect* e,float** in,float** out,int n){
 if(!in||!out||!in[0]||!in[1]||!out[0]||!out[1])return;
 auto& s=*state(e);
 double goal[N];for(int i=0;i<N;i++)goal[i]=val(e,i);
 int route=int(goal[15]);double *v=s.current;
 if(s.first){std::copy_n(goal,N,v);for(int k=0;k<5;k++)s.mode[k]=k==route;s.first=false;}
 double smooth=-expm1(-1./(.009*s.sr)),dc=-expm1(-2*PI*12/s.sr);
 double up=-expm1(-1./(.009*s.sr)),down=-expm1(-1./(.14*s.sr));
 double rel=-expm1(-1./(.085*s.sr));
 unsigned csr=_mm_getcsr();_mm_setcsr(csr|0x8040);
 for(int i=0;i<n;i++){
  for(int j=0;j<N;j++)v[j]+=smooth*(goal[j]-v[j]);
  for(int k=0;k<5;k++)s.mode[k]+=smooth*((k==route)-s.mode[k]);
  double pair[2]={in[0][i],in[1][i]};
  for(auto& x:pair)if(!std::isfinite(x))x=0;
  double p=(pair[0]*pair[0]+pair[1]*pair[1])*.5;
  s.env+=(p>s.env?up:down)*(p-s.env);
  double drive=db(v[0]-v[10]*s.env/(s.env+.024));
  double scale=pow(std::max(1.,drive),.004*v[16])/drive;
  double hp=-expm1(-2*PI*std::max(.1,v[11])/(s.sr*OS)),lp=-expm1(-2*PI*v[12]/s.sr);
  double even=.0001*v[1]*v[3]*(s.mode[0]+s.mode[2]+s.mode[3]);
  double odd=.01*v[2]*(s.mode[0]+s.mode[2]+s.mode[4]);
  double trim=db(v[14]),peak=0;
  for(int j=0;j<2;j++){
   auto& c=s.ch[j];double x=pair[j];
   memmove(c.in+1,c.in,D*sizeof(double));
   memmove(c.delta+OS,c.delta,L*sizeof(double));
   c.in[0]=x;
   double dry=c.in[D];
   for(int ph=0;ph<OS;ph++){
    double z=0;
    for(int k=ph;k<L;k+=OS)z+=s.kernel[k]*c.in[k/OS];
    z*=OS;
    c.lp+=hp*(z-c.lp);
    double t=drive*(z-c.lp*std::min(1.,v[11])),u=t/sqrt(1+t*t),q=u*u;
    // Chebyshev-derived bases, with constant and small-signal linear terms removed.
    double a=.007*v[4]*q+.004*v[6]*(8*q*(q-1))+.003*v[8]*q*(32*q*q-48*q+18);
    double b=.002*v[7]*u*q*(16*q-20)+.0014*v[9]*u*q*(64*q*q-112*q+56);
    c.delta[OS-1-ph]=even*scale*a+odd*((u*scale-t/drive)*.01*v[5]+b*scale);
   }
   double y=0;
   for(int k=0;k<L;k++)y+=s.kernel[k]*c.delta[k+OS-1];
   c.dc+=dc*(y-c.dc);y-=c.dc;
   c.top+=lp*(y-c.top);
   pair[j]=trim*((s.mode[0]+s.mode[1])*dry+v[13]*.01*c.top);
   peak=std::max(peak,std::abs(pair[j]));
  }
  s.lim=std::min(s.lim+rel*(1.-s.lim),.94/std::max(peak,1.e-12));
  for(int j=0;j<2;j++)out[j][i]=float(pair[j]*s.lim);
 }
 _mm_setcsr(csr);
}

void closePanel(Shaper* s){if(s->panel)DestroyWindow(s->panel);}
void change(Shaper* s,int i,float f){
 set(&s->fx,i,f);
 if(s->host)s->host(&s->fx,0,i,0,nullptr,get(&s->fx,i));
}
double preset(int j,int i){return j?bank[j-1].value[i]:spec[i].def;}
void refresh(Shaper* s){
 int choice=choices+1;
 for(int j=0;j<choices;j++){
  bool ok=true;for(int i=0;i<N;i++)if(i!=14&&i!=15&&abs(preset(j,i)-get(&s->fx,i))>.0001)ok=false;
  if(ok){choice=j;break;}
 }
 SendMessageW(s->combo,CB_SETCURSEL,choice,0);
 int mode=int(val(&s->fx,15));
 SendMessageW(s->listen,CB_SETCURSEL,mode,0);SetWindowTextW(s->desc,notes[mode]);
 for(int i=0;i<N;i++)if(i!=15){
  SendMessageW(s->slider[i],TBM_SETPOS,TRUE,long(get(&s->fx,i)*1000+.5f));
  wchar_t str[48];swprintf_s(str,L"%.1f %hs",val(&s->fx,i),spec[i].unit);SetWindowTextW(s->value[i],str);
 }
 InvalidateRect(s->chart,nullptr,FALSE);
}
void apply(Shaper* s,int j){
 if(j>=0&&j<=choices){
  for(int i=0;i<N;i++)if(j==choices||i!=14)
   change(s,i,j==choices?s->opening[i]:float(preset(j,i)));
 }
 refresh(s);
}
// Render a private reference sine through an independent instance. No output device.
void draw(HWND w,Shaper* s){
 PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);auto h=CreateCompatibleDC(dc);
 auto bm=CreateCompatibleBitmap(dc,848,164);auto prev=SelectObject(h,bm);
 SelectObject(h,GetStockObject(DEFAULT_GUI_FONT));SetBkMode(h,TRANSPARENT);
 auto box=[&](int x,int y,int xx,int yy,COLORREF col){RECT r{x,y,xx,yy};SetDCBrushColor(h,col);FillRect(h,&r,(HBRUSH)GetStockObject(DC_BRUSH));};
 auto text=[&](int x,int y,const wchar_t* v,COLORREF c){SetTextColor(h,c);TextOutW(h,x,y,v,int(wcslen(v)));};
 const auto ink=RGB(20,24,35),dim=RGB(158,171,199),hi=RGB(246,240,216),amber=RGB(255,166,75),mint=RGB(95,221,210);
 box(0,0,848,164,ink);
 Shaper sim;sim.fx.object=&sim;sim.reset();for(int i=0;i<N;i++)sim.p[i]=get(&s->fx,i);
 sim.p[15]=0;
 constexpr int K=48*80;
 float input[K],a[K],b[K];float* ins[2]={input,input},*outs[2]={a,b};
 for(int i=0;i<K;i++)input[i]=float(db(-18)*sin(2*PI*i/48));
 process(&sim.fx,ins,outs,K);
 text(12,8,L"SA\u00cdDA   /   1 kHz     \u221218 dBFS",hi);
 text(269,8,L"HARM\u00d4NICOS   /   dB relativos a H1",hi);
 text(599,8,L"PARES",amber);text(657,8,L"\u00cdMPARES",mint);
 box(12,79,245,80,RGB(70,82,104));
 double mx=1.e-6;for(int i=K-48;i<K;i++)mx=std::max(mx,abs(double(a[i])));
 for(int j=0;j<2;j++){
  auto pen=CreatePen(PS_SOLID,j?2:1,j?amber:dim);auto old=SelectObject(h,pen);
  for(int i=0;i<=230;i++){
   double p=48.*i/230;int k=int(p);double u=p-k;
   double y=j?((1-u)*a[K-96+k]+u*a[K-95+k])/mx:sin(2*PI*p/48);
   if(!i)MoveToEx(h,12,79-int(44*y),nullptr);else LineTo(h,12+i,79-int(44*y));
  }
  SelectObject(h,old);DeleteObject(pen);
 }
 double fundamental=0,total=0;
 for(int k=1;k<=12;k++){
  double r=0,t=0;
  for(int i=0;i<48;i++){double ph=2*PI*i*k/48;r+=a[K-48+i]*cos(ph);t+=a[K-48+i]*sin(ph);}
  double power=r*r+t*t;
  if(k==1){fundamental=power;continue;}
  total+=power;double gain=10*log10((power+1e-22)/(fundamental+1e-22));
  int x=269+(k-2)*52;
  int height=int(75*std::clamp((gain+75)/75.,0.,1.));
  box(x,45,x+39,120,RGB(39,46,62));box(x,120-height,x+39,120,k%2?mint:amber);
  wchar_t z[50];swprintf_s(z,L"H%d",k);text(x+7,122,z,hi);
  if(gain<=-90||fundamental<1e-15)wcscpy_s(z,L"<-90");else swprintf_s(z,L"%.1f",gain);
  text(x+3,27,z,dim);
 }
 wchar_t info[128];swprintf_s(info,L"H2-H12   %.1f%%",100*sqrt(total/(fundamental+1e-20)));
 text(743,8,info,hi);text(12,142,L"Forma normalizada",dim);
 text(269,142,L"Teste virtual em Processado, 48 kHz. A curva e o espectro variam com o sinal.",dim);
 BitBlt(dc,0,0,848,164,h,0,0,SRCCOPY);SelectObject(h,prev);DeleteObject(bm);DeleteDC(h);EndPaint(w,&ps);
}
LRESULT CALLBACK chartProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 if(msg==WM_PAINT){draw(w,(Shaper*)data);return 0;}
 if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,chartProc,id);
 return DefSubclassProc(w,msg,wp,lp);
}
LRESULT CALLBACK panelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 auto s=(Shaper*)data;
 if(msg==WM_NCDESTROY){RemoveWindowSubclass(w,panelProc,id);s->panel=nullptr;}
 if(msg==WM_HSCROLL&&lp){
  int i=GetDlgCtrlID((HWND)lp)-200;
  if(i>=0&&i<N&&i!=15){change(s,i,float(SendMessageW((HWND)lp,TBM_GETPOS,0,0))*.001f);refresh(s);}
  return 0;
 }
 if(msg==WM_COMMAND){
  int cmd=LOWORD(wp);
  if(HIWORD(wp)==CBN_SELCHANGE){
   int j=int(SendMessageW((HWND)lp,CB_GETCURSEL,0,0));
   if(cmd==104)apply(s,j);
   if(cmd==105&&j>=0&&j<5){change(s,15,float(j)*.25f);refresh(s);}
  }else if(HIWORD(wp)==BN_CLICKED){
   if(cmd==101)apply(s,0);
   if(cmd==102||cmd==103){float v=cmd==102?.25f:.5f;change(s,15,get(&s->fx,15)==v?0.f:v);refresh(s);}
  }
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
 HWND w=s->panel=child(parent,L"STATIC",L"",0,0,880,734,WS_CLIPCHILDREN);
 if(!w||!SetWindowSubclass(w,panelProc,1,reinterpret_cast<DWORD_PTR>(s))){closePanel(s);return false;}
 child(w,L"STATIC",L"EMBER    /    HARMONIC LAB      8\u00d7",16,15,208,22,0);
 s->combo=child(w,L"COMBOBOX",L"",225,10,228,320,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,104);
 child(w,L"BUTTON",L"Default",461,9,76,26,WS_TABSTOP,101);
 child(w,L"BUTTON",L"A / B",546,9,58,26,WS_TABSTOP,102);
 child(w,L"BUTTON",L"Delta",611,9,61,26,WS_TABSTOP,103);
 s->listen=child(w,L"COMBOBOX",L"",680,10,184,210,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,105);
 for(auto label:modes)SendMessageW(s->listen,CB_ADDSTRING,0,(LPARAM)label);
 auto add=[&](const wchar_t* label){SendMessageW(s->combo,CB_ADDSTRING,0,(LPARAM)label);};
 add(L"Default   /   V\u00e1lvula quente");
 for(auto& p:bank)add(p.name);
 add(L"Ao abrir - recuperar ajustes");add(L"Personalizado");
 s->chart=child(w,L"STATIC",L"",16,45,848,164,0,120);
 SetWindowSubclass(s->chart,chartProc,1,(DWORD_PTR)s);
 s->desc=child(w,L"STATIC",L"",16,216,848,20,0);
 child(w,L"STATIC",L"01    /    EXCITA\u00c7\u00c3O E ORDEM",16,243,406,22,0);
 child(w,L"STATIC",L"02    /    TEXTURA E SA\u00cdDA",454,243,406,22,0);
 for(int i=0;i<N;i++)s->opening[i]=get(&s->fx,i);
 int order[]={0,1,2,3,4,5,6,7,8,9,10,11,12,16,13,14};
 for(int n=0;n<16;n++){
  int i=order[n],x=16+438*(n/8),y=269+(n%8)*56;
  child(w,L"STATIC",spec[i].title,x,y+2,134,20,0);
  child(w,L"STATIC",spec[i].hint,x,y+25,407,22,0);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",x+133,y,193,24,TBS_NOTICKS|WS_TABSTOP,200+i);
  s->value[i]=child(w,L"STATIC",L"",x+327,y+2,80,21,SS_RIGHT);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  SendMessageW(s->slider[i],TBM_SETPAGESIZE,0,25);
 }
 refresh(s);return true;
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
 case 49:return 100;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=N;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x454D4231;e.version=100;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;s->reset();return &e;
}
