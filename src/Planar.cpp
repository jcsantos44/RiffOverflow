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

#include "meters.h"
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

constexpr char product[]="Auto Snap Planar";
constexpr int N=17,MAX=8192,B=88;
using Z=std::complex<float>;
constexpr Param spec[]={
{"Impact",L"Impacto",L"Mais peso no primeiro golpe, sobretudo abaixo de 200 Hz.","dB",0,9,.47},
{"Snap",L"Estalo",L"Destaca o clique inicial da caixa e dos pratos.","dB",0,9,.39},
{"Tight",L"Cauda",L"Encurta apenas a energia que cai depois de um ataque.","dB",0,15,.38},
{"Protect",L"Proteger voz",L"Preserva notas estaveis, vibrato e o centro da voz.","%",0,100,.91},
{"Split",L"Separacao",L"Exige mais evidencia de percussao antes de agir.","%",0,100,.82},
{"Sharp",L"Foco",L"Maior = menos efeito sobre frequencias vizinhas.","%",0,100,.68},
{"Texture",L"Palhetada",L"Realca detalhes curtos de cordas entre 1,4 e 6 kHz.","dB",0,6,.42},
{"Sense",L"Sensibilidade",L"Aumente para incluir ataques menores. Reduza se chiar.","%",0,100,.54},
{"Bass",L"Graves",L"Janela de decaimento do grave. Maior = corte mais longo.","ms",45,300,.38},
{"High",L"Agudos",L"Janela de decaimento dos pratos e da palhetada.","ms",12,140,.25},
{"Ring",L"Ressonancias",L"Atenua picos estreitos que persistem depois do golpe.","dB",0,6,.13},
{"Room",L"Peso da sala",L"Prioriza 73 e 132 Hz no corte. Deixe em zero no fone.","%",0,100,0},
{"Floor",L"Piso",L"Suba para ignorar ruido e detalhes muito fracos.","dB",-90,-35,.42},
{"Quality",L"Resolucao",L"1, 2 ou 3 janelas simultaneas. Mais janelas usam mais CPU.","",1,3,1},
{"Mix",L"Mistura",L"Combina o original alinhado e o efeito. Delta segue o Mix.","%",0,100,.8},
{"Output",L"Saida",L"Mesmo ganho de comparacao em todos os modos.","dB",-15,0,.70},
{"Listen",L"Monitor",L"","",0,5,0}};
constexpr const wchar_t* modes[]={L"Planar",L"Original",L"Delta",L"Transientes suaves",L"Tonal",L"Auto Snap anterior"};
constexpr const wchar_t* desc[]={L"Processamento adaptativo. Ou\u00e7a primeiro com o preset Default.",L"Entrada com o mesmo atraso e volume de sa\u00edda.",L"S\u00f3 o que mudou. Voz cont\u00ednua aqui indica processamento excessivo.",L"Parte estimada como ataque, antes dos ganhos.",L"Restante do sinal, incluindo sons sustentados e ru\u00eddo.",L"Algoritmo anterior e seus ajustes salvos. Apenas Sa\u00edda atua aqui."};
constexpr int count=7;
const wchar_t* presets[]={L"Default  /  escuta longa",L"Vocal protegido",L"Guitarra e palheta",L"Rock e bateria",L"Grave firme",L"Detalhe suave",L"Percuss\u00e3o seca"};
constexpr double bank[count-1][16]={
 {.32,.25,.22,1,.96,.77,.18,.44,.32,.17,.04,0,.51,1,.69,.70},
 {.43,.48,.25,.90,.76,.72,.9,.63,.31,.20,.10,0,.37,1,.88,.70},
 {.71,.56,.50,.86,.76,.66,.60,.6,.4,.29,.17,0,.41,1,.87,.70},
 {.81,.21,.51,.95,.84,.76,.16,.54,.59,.05,.24,0,.46,1,.86,.70},
 {.26,.29,.17,.97,.88,.64,.35,.47,.25,.15,.05,0,.42,1,.65,.70},
 {.69,.62,.79,.82,.74,.68,.35,.63,.56,.5,.25,0,.39,1,.92,.70}};
double clip(double x){return std::clamp(x,0.,1.);}
double db(double x){return std::exp(.11512925465*x);}
double bell(double f,double center,double width){double x=log2(std::max(f,1.)/center)/width;return exp(-.5*x*x);}
struct Meter{volatile LONG seq;DWORD stamp,rate,mode;float input[B],gain[B],lim;};
constexpr auto mapname=L"Global\\StackOverdrive_Planar_1";
struct Link{
 HANDLE map=nullptr; Meter* data=nullptr;
 void close(){if(data)UnmapViewOfFile(data);if(map)CloseHandle(map);data=nullptr;map=nullptr;}
 ~Link(){close();}
 void open(bool writer){
  if(data)return;
  static const auto channel=meterName(mapname);
  if(writer){
   PSECURITY_DESCRIPTOR sd=nullptr;
   if(!meterSecurity(&sd))return;
   SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
   map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(Meter),channel.c_str());LocalFree(sd);
  }else map=OpenFileMappingW(FILE_MAP_READ,FALSE,channel.c_str());
  if(map)data=(Meter*)MapViewOfFile(map,writer?FILE_MAP_WRITE:FILE_MAP_READ,0,0,sizeof(Meter));
  if(!data)close();
 }
};
struct Bin{
 float hist[9]{},mag=0,ref=0,life=0,mask=0,move=0,proposal=0,trans=0,prev=0;
 Z prevL{},prevR{},rotL{},rotR{};
 float f,voice,texture,room,c1,c2;
 int index;
};
struct View{float amp[B]{},gain[B]{};};
struct Engine{
 int len=0,hop=0,rev[MAX]{},slot=0,id=0;
 Z a[MAX]{},tw[MAX/2]{};float win[MAX]{};Bin b[MAX/2+1]{};
 void init(int n,int j,double rate){
  len=n;id=j;hop=len/(j==0?16:8);slot=0;
  for(int i=0;i<n;i++){
   win[i]=float(.5-.5*cos(2*PI*i/n));
   rev[i]=(rev[i>>1]>>1)|((i&1)*(n/2));
   if(i<n/2)tw[i]=std::polar(1.f,float(-2*PI*i/n));
   if(i<=n/2){
    Bin& q=b[i];q=Bin{};double f=i*rate/n;q.f=float(f);
    q.voice=float(clip((f-120)/230)*clip((5100-f)/2400));
    q.texture=float(bell(f,3100,.76));
    q.room=float(.7*bell(f,73,.26)+bell(f,132,.18)+.23*bell(f,630,.25));
    q.c1=float(clip((f-235)/310));q.c2=float(clip((f-2000)/2000));
    q.index=int(clip(log(std::max(20.,f)/20)/log(1000.))*(B-1));
   }
  }
 }
 void fft(bool inv){
  for(int i=0;i<len;i++)if(i<rev[i])std::swap(a[i],a[rev[i]]);
  for(int span=2;span<=len;span*=2)for(int j=0;j<len;j+=span)for(int k=0;k<span/2;k++){
   Z w=tw[k*(len/span)],y=a[j+k+span/2]*(inv?std::conj(w):w),x=a[j+k];
   a[j+k]=x+y;a[j+k+span/2]=x-y;
  }
 }

 static float median(float* data,int n){
  float m[9];for(int i=0;i<n;i++){int j=i;while(j>0&&m[j-1]>data[i]){m[j]=m[j-1];j--;}m[j]=data[i];}
  return m[n/2];
 }
 // Evaluate deviation from the phase increment predicted by the two previous frames.
 static double predict(Z z,Z& last,Z& rotation){
  Z p=z*std::conj(last);double r=abs(p);
  double d=r>1e-14&&std::norm(rotation)>.1?clip(.5-.5*(p*std::conj(rotation)).real()/r):.5;
  rotation=r>1e-14?p/float(r):Z{};last=z;return d;
 }
 void run(Z* input,Z* sum,int pos,int delay,double rate,double* v,int mode,int quality,View& graph){
  int h=len/2,mask=delay-1;
  for(int j=0;j<len;j++)a[j]=input[(pos+delay-len+j)&mask]*win[j];
  fft(false);
  for(int i=0;i<=h;i++)b[i].mag=float(sqrt(double(norm(a[i]))+norm(a[(len-i)%len]))*2/len);
  const double ms=1000.*hop/rate,noise=db(v[12]),sense=.33-.0028*v[7],split=.01*v[4],protect=.01*v[3];
  for(int i=0;i<=h;i++){
   Bin& z=b[i];double x=z.mag;
   double adj=std::max(b[std::max(i-1,0)].mag,b[std::min(i+1,h)].mag);
   if(mode==5){
    double ref=z.ref,flux=(x-ref)/(x+ref+db(-64.8)),gate=clip(4*x/(adj+db(-64.8)))*clip((std::max(x,ref)-db(-64.8))/(3*db(-64.8)));
    double change=gate*(10*clip((flux-.1424)/.5)-7.002*clip((-flux-.1424)/.5));
    z.ref+=float((1-exp(-ms/(x>ref?55:224.8)))*(x-ref));
    z.move+=float(.65*(change-z.move));continue;
   }
   if(x<1e-12&&z.ref<1e-12&&z.life<1e-7&&abs(z.move)<1e-8){z.hist[slot]=0;z.proposal=z.trans=0;continue;}
   float across[7];for(int k=-3;k<=3;k++)across[k+3]=b[std::clamp(i+k,0,h)].mag;
   double horizontal=median(z.hist,9),vertical=median(across,7);
   z.hist[slot]=z.mag;
   Z l=(a[i]+std::conj(a[(len-i)%len]))*.5f,r=a[i]-l;
   double phase=(predict(l,z.prevL,z.rotL)*norm(l)+predict(r,z.prevR,z.rotR)*norm(r))/(norm(l)+norm(r)+1e-12);
   double mid=norm(l+Z(0,-1)*r)/(2*(norm(l)+norm(r))+1e-12);
   double tonal=clip(horizontal/(x+noise))*clip((horizontal+.3*x)/(vertical+.4*x+noise))*(1-.65*phase);
   double perc=(vertical*vertical)/(vertical*vertical+horizontal*horizontal+noise*noise);
   double flux=(x-z.ref)/(x+z.ref+noise);
   double grow=clip((x-horizontal)/(x+horizontal+noise));
   double onset=clip((flux-sense)/.51)*(.38+.62*grow);
   double gate=clip((x-noise)/(3*noise))*clip(3*x/(adj+noise));
   double confidence=clip(.33+.34*perc+.32*grow+.24*phase);
   double vocal=protect*z.voice*(.35+.65*mid);
   double guard=clip(1-protect*tonal)*clip(1-.67*vocal*(1-.5*phase));
   double tr=gate*onset*(1-split+split*confidence)*guard;
   tr=clip(1.45*tr);z.trans=float(tr);z.prev=float(clip(1.45*tonal)*clip(1.5*horizontal/(vertical+noise)-.6));
   double decay=v[8]*(1-z.c1)+v[9]*z.c1;
   z.life=float(std::max(tr,z.life*exp(-ms/(1.55*decay))));
   double tail=clip((-flux-.055)/.46)*clip(1.55*z.life)*gate*clip(1-protect*tonal*.43)*(1-.6*vocal);
   double resonance=clip((x-vertical*1.8)/(x+noise))*clip((-flux+.03)/.28)*z.life*gate;
   double rise=v[0]*(1-z.c1)+v[1]*z.c1+v[6]*z.texture*(.60+.65*confidence);
   double target=rise*tr*(1+.32*z.texture)-(v[2]*tail+v[10]*resonance)*(1+v[11]*.01*z.room);
   z.proposal=float(std::clamp(target,-12.,10.));
   z.ref+=float((1-exp(-ms/(x>z.ref?(id==0?27:id==1?14:7):decay)))*(x-z.ref));
   if(z.ref<1e-14)z.ref=0;if(z.life<1e-12)z.life=0;
  }
  slot=(slot+1)%9;
  // Solo branch only. Pool coherent onsets in overlapping log-frequency neighborhoods.
  // Keep the dry, HE and delta paths identical to v8.
  if(mode==3||mode==4){
   for(int i=0;i<=h;i++){
    Bin& z=b[i];
    if(quality!=1&&((id==0&&i>0&&b[i-1].c1>=1)||(id==1&&i<h&&b[i+1].c1<=0)||(id==1&&quality==3&&i>0&&b[i-1].c2>=1)||(id==2&&i<h&&b[i+1].c2<=0)))continue;
    int radius=std::clamp(int(2+i*.135),2,18);
    double num=0,den=0,total=0,local=0;
    for(int k=std::max(0,i-radius);k<=std::min(h,i+radius);k++){
     const double w=1.-double(abs(i-k))/(radius+1);
     double power=b[k].mag;
     double salience=power/(power+noise*2.);
     num+=w*salience*b[k].trans;
     den+=w*salience;
     local+=w*b[k].trans;
     total+=w;
    }
    double patch=num/(den+.00001);
    double density=local/total;
    // Smooth suppression of narrow isolated flashes. Keep true note onsets.
    double confidence=clip((density-.04)/.235);
    confidence=confidence*confidence*(3.-2.*confidence);
    double sustained=clip(z.prev);
    double onset=(.18*z.trans+.82*patch)*(.105+.895*confidence)*(1.-.86*sustained);
    double release=id==0?19.:id==1?12.:9.;
    release*=1.-.65*sustained;
    double tau=onset>z.mask?(id==0?2.2:1.25):release;
    z.mask+=float((-expm1(-ms/tau))*(onset-z.mask));
    if(z.mask<1e-9)z.mask=0;
   }
  }

  for(int i=0;i<=h;i++){
   Bin& z=b[i];Bin& left=b[std::max(0,i-1)];Bin& right=b[std::min(h,i+1)];
   double w=quality==1||mode==5?1:id==0?1-z.c1:id==1?z.c1*(quality==3?1-z.c2:1):z.c2;
   if(!w){a[i]=0;if(i>0&&i<h)a[len-i]=0;continue;}
   double spread=.04+.22*(1-v[5]*.01);
   double m;
   if(mode==5)m=.7*z.move+.15*(left.move+right.move);
   else{
    double goal=z.proposal*(1-2*spread)+spread*(left.proposal+right.proposal);
    z.move+=float((1-exp(-ms/(goal>z.move?.85:6.)))*(goal-z.move));
    if(abs(z.move)<1e-8)z.move=0;
    m=z.move;
   }
   double part=.60*z.mask+.20*(left.mask+right.mask);
   double residual=(mode==3||mode==4)?part:(db(m)-1)*(mode==5?1:v[14]*.01);
   float delta=float(w*residual);
   a[i]*=delta;if(i>0&&i<h)a[len-i]*=delta;
   int k=z.index;
   if(w>=.4&&z.mag>graph.amp[k]){
    graph.amp[k]=z.mag;graph.gain[k]=float(mode==1?0:20*log10(std::max(.001,1+(db(m)-1)*(mode==5?1:v[14]*.01))));
   }
  }
  fft(true);
  float sc=float(hop/(.375*len*len));
  for(int j=0;j<len;j++)sum[(pos+delay-len+j)&mask]+=a[j]*(win[j]*sc);
 }
};
struct Shaper{
 AEffect fx{};Host host=nullptr;struct Rect{short top,left,bottom,right;} rect{0,0,665,844};
 HWND panel=nullptr,combo=nullptr,listen=nullptr,descBox=nullptr,chart=nullptr,slider[N]{},value[N]{};
 std::atomic<float> p[N];float opening[N]{};int page=0;
 double sr=48000;int len=2048,pos=0,clock=0,lastMode=-1,lastQuality=0;
 Engine engines[3];Z ring[MAX]{},result[MAX]{};
 double limiter=1;View graph{};Link publisher,reader;Meter display{};
 Shaper(){
  for(int i=0;i<N;i++)p[i]=float(spec[i].def);
  DWORD session=1;ProcessIdToSessionId(GetCurrentProcessId(),&session);
  if(session==0)publisher.open(true);
 }
 void reset(){
  pos=clock=0;limiter=1;len=sr>96000?8192:sr>48000?4096:sr>=32000?2048:1024;
  fx.initialDelay=len;
  std::fill_n(ring,len,Z{});std::fill_n(result,len,Z{});
  for(int j=0;j<3;j++)engines[j].init(len>>(j==0?0:j+1),j,sr);
  graph=View{};
 }
 void share(int mode){
  Meter* q=publisher.data;
  if(q){
   InterlockedIncrement(&q->seq);q->stamp=GetTickCount();q->rate=DWORD(sr);q->mode=mode;
   q->lim=float(-20*log10(std::max(1e-9,limiter)));
   memcpy(q->input,graph.amp,sizeof(q->input));memcpy(q->gain,graph.gain,sizeof(q->gain));
   InterlockedIncrement(&q->seq);
  }
  graph=View{};
 }
};
Shaper* state(AEffect* e){return static_cast<Shaper*>(e->object);}
float get(AEffect* e,int i){return unsigned(i)<N?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float v){if(unsigned(i)<N&&std::isfinite(v))state(e)->p[i]=std::clamp(v,0.f,1.f);}
double val(AEffect* e,int i){double x=spec[i].lo+(spec[i].hi-spec[i].lo)*get(e,i);return i==13||i==16?round(x):x;}
void process(AEffect* e,float** in,float** out,int n){
 if(!in||!out||!in[0]||!in[1]||!out[0]||!out[1])return;
 auto& s=*state(e);double v[N];for(int i=0;i<N;i++)v[i]=val(e,i);
 int mode=int(v[16]),quality=mode==5?1:int(v[13]);
 if(s.lastMode!=mode||s.lastQuality!=quality){
  std::fill_n(s.result,s.len,Z{});s.lastMode=mode;s.lastQuality=quality;
 }
 float trim=float(db(v[15]));double release=-expm1(-1/(s.sr*.06));
 for(int j=0;j<n;j++){
  int i=s.pos;Z dry=s.ring[i],d=s.result[i];
  Z y=(mode==1?dry:mode==2||mode==3?d:mode==4?dry-d:dry+d)*trim;
  s.ring[i]=Z(in[0][j],in[1][j]);s.result[i]=Z{};
  double amp=std::max(abs(y.real()),abs(y.imag()));
  s.limiter=std::min(s.limiter+release*(1-s.limiter),.94/std::max(1e-9,amp));
  out[0][j]=float(y.real()*s.limiter);out[1][j]=float(y.imag()*s.limiter);
  s.pos=(i+1)&(s.len-1);
  for(int z=0;z<quality;z++){
   auto& eng=s.engines[z];if(s.pos%eng.hop==0)eng.run(s.ring,s.result,s.pos,s.len,s.sr,v,mode,quality,s.graph);
  }
  if(++s.clock>=s.sr/30){s.clock=0;s.share(mode);}
 }
}
void closePanel(Shaper* s){if(s->panel)DestroyWindow(s->panel);}
void change(Shaper* s,int i,float f){
 set(&s->fx,i,f);if(s->host)s->host(&s->fx,0,i,0,nullptr,get(&s->fx,i));
}
double presetValue(int j,int i){return j==0?spec[i].def:bank[j-1][i];}
void update(Shaper* s){
 int chosen=count+1;
 for(int j=0;j<count;j++){
  bool same=true;for(int i=0;i<16;i++)if(abs(get(&s->fx,i)-presetValue(j,i))>.0001)same=false;
  if(same){chosen=j;break;}
 }
 SendMessageW(s->combo,CB_SETCURSEL,chosen,0);
 int mode=int(val(&s->fx,16));
 SendMessageW(s->listen,CB_SETCURSEL,mode,0);SetWindowTextW(s->descBox,desc[mode]);
 for(int i=0;i<16;i++){
  bool active=(i/8==s->page);
  for(int base:{200,300,400,500})ShowWindow(GetDlgItem(s->panel,base+i),active?SW_SHOWNA:SW_HIDE);
  if(!active)continue;
  SendMessageW(s->slider[i],TBM_SETPOS,TRUE,long(get(&s->fx,i)*1000+.5f));
  wchar_t buf[48];swprintf_s(buf,L"%.1f %hs",val(&s->fx,i),spec[i].unit);
  SetWindowTextW(s->value[i],buf);
 }
}
void apply(Shaper* s,int j){
 if(j>=0&&j<=count){
  for(int i=0;i<16;i++)change(s,i,j==count?s->opening[i]:float(presetValue(j,i)));
  change(s,16,j==count?s->opening[16]:0);
 }
 update(s);
}
void paint(HWND w,Shaper* s){
 PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);
 RECT r;GetClientRect(w,&r);int width=r.right,height=r.bottom;
 HDC h=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,width,height);
 auto old=SelectObject(h,bmp);SelectObject(h,GetStockObject(DEFAULT_GUI_FONT));SetBkMode(h,TRANSPARENT);
 auto box=[&](int x,int y,int xx,int yy,COLORREF col){
  RECT rect{x,y,xx,yy};SetDCBrushColor(h,col);FillRect(h,&rect,(HBRUSH)GetStockObject(DC_BRUSH));};
 auto txt=[&](int x,int y,const wchar_t* t,COLORREF col){SetTextColor(h,col);TextOutW(h,x,y,t,int(wcslen(t)));};
 const auto pale=RGB(205,222,240),mint=RGB(75,229,187),amber=RGB(255,159,106),dim=RGB(124,156,183);
 box(0,0,width,height,RGB(14,27,44));
 auto& m=s->display;
 bool live=m.stamp&&GetTickCount()-m.stamp<650;
 txt(14,7,live?L"AO VIVO":L"SEM SINAL DO APO",live?mint:amber);
 txt(178,7,L"Espectro",dim);txt(263,7,L"+ Ataque",mint);txt(352,7,L"- Corte",amber);
 if(live){
  wchar_t t[112];swprintf_s(t,L"%lu Hz    %s    Limite %.1f dB",m.rate,modes[std::min(5ul,m.mode)],m.lim);txt(488,7,t,pale);
 }
 int left=41,span=width-left-12;
 for(int j=-1;j<=1;j++){
  int y=83-j*45;box(left,y,width-10,y+1,RGB(54,78,101));
  txt(6,y-7,j==0?L"0 dB":j>0?L"+9":L"-9",dim);
 }
 for(int i=0;i<B&&live;i++){
  int x=left+i*span/B,xx=left+(i+1)*span/B-1;
  int size=int(clip(1+20*log10(std::max(1e-8,double(m.input[i])))/84)*92);
  box(x,135-size,xx,135,RGB(47,76,105));
  int g=int(std::clamp(m.gain[i],-10.f,10.f)*5);
  box(x,83-std::max(0,g),xx,84-std::min(0,g),g>0?mint:g<0?amber:dim);
 }
 for(int f:{20,50,100,200,500,1000,2000,5000,10000,20000}){
  wchar_t x[10];if(f>=1000)swprintf_s(x,L"%dk",f/1000);else swprintf_s(x,L"%d",f);
  txt(left+int(log(f/20.)/log(1000.)*(span-10))-5,139,x,pale);
 }
 if(!live)txt(145,62,L"Aguardando o \u00e1udio da saida selecionada. Ative a aplica\u00e7\u00e3o imediata no Editor.",pale);
 BitBlt(dc,0,0,width,height,h,0,0,SRCCOPY);SelectObject(h,old);DeleteObject(bmp);DeleteDC(h);EndPaint(w,&ps);
}
LRESULT CALLBACK chartProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 if(msg==WM_PAINT){paint(w,(Shaper*)data);return 0;}
 if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,chartProc,id);
 return DefSubclassProc(w,msg,wp,lp);
}
LRESULT CALLBACK panelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
 auto* s=(Shaper*)data;
 if(msg==WM_NCDESTROY){KillTimer(w,1);RemoveWindowSubclass(w,panelProc,id);s->panel=nullptr;s->reader.close();}
 if(msg==WM_TIMER){
  s->reader.open(false);auto m=s->reader.data;
  if(m){
   LONG start=m->seq;MemoryBarrier();Meter copy;memcpy(&copy,m,sizeof(copy));MemoryBarrier();
   if(!(start&1)&&start==m->seq)memcpy(&s->display,&copy,sizeof(copy));
  }
  InvalidateRect(s->chart,nullptr,FALSE);return 0;
 }
 if(msg==WM_HSCROLL&&lp){
  int i=GetDlgCtrlID((HWND)lp)-200;
  if(i>=0&&i<16){change(s,i,float(SendMessageW((HWND)lp,TBM_GETPOS,0,0))*.001f);update(s);}return 0;
 }
 if(msg==WM_COMMAND){
  int cmd=LOWORD(wp);
  if(HIWORD(wp)==CBN_SELCHANGE){
   int j=int(SendMessageW((HWND)lp,CB_GETCURSEL,0,0));
   if(cmd==104)apply(s,j);
   if(cmd==105&&j>=0&&j<=5){change(s,16,j*.2f);update(s);}
  }else if(HIWORD(wp)==BN_CLICKED){
   if(cmd==101)apply(s,0);
   if(cmd==102||cmd==103){s->page=cmd-102;update(s);}
   if(cmd==106||cmd==107){change(s,16,int(val(&s->fx,16))==(cmd==106?2:5)?0.f:(cmd==106?.4f:1.f));update(s);}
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
 HWND w=s->panel=child(parent,L"STATIC",L"",0,0,844,665,WS_CLIPCHILDREN);
 if(!w||!SetWindowSubclass(w,panelProc,1,reinterpret_cast<DWORD_PTR>(s))){closePanel(s);return false;}

 child(w,L"STATIC",L"AUTO SNAP     /     Planar",14,15,176,20,0);
 child(w,L"STATIC",L"Preset",195,15,45,22,0);
 s->combo=child(w,L"COMBOBOX",L"",242,10,232,310,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,104);
 child(w,L"BUTTON",L"Default",482,9,78,26,WS_TABSTOP,101);
 child(w,L"STATIC",L"Ouvir",580,15,43,22,0);
 s->listen=child(w,L"COMBOBOX",L"",624,10,204,210,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,105);
 for(auto label:modes)SendMessageW(s->listen,CB_ADDSTRING,0,(LPARAM)label);
 for(auto label:presets)SendMessageW(s->combo,CB_ADDSTRING,0,(LPARAM)label);
 SendMessageW(s->combo,CB_ADDSTRING,0,(LPARAM)L"Ao abrir - recuperar");
 SendMessageW(s->combo,CB_ADDSTRING,0,(LPARAM)L"Personalizado");
 for(int i=0;i<N;i++)s->opening[i]=get(&s->fx,i);
 s->chart=child(w,L"STATIC",L"",14,45,814,158,0);
 SetWindowSubclass(s->chart,chartProc,1,(DWORD_PTR)s);
 s->descBox=child(w,L"STATIC",L"",16,211,815,24,0);
 child(w,L"BUTTON",L"1   Ataque e textura",14,235,200,28,WS_TABSTOP,102);
 child(w,L"BUTTON",L"2   Cauda, qualidade e sa\u00edda",220,235,213,28,WS_TABSTOP,103);
 child(w,L"BUTTON",L"Delta  /  HE",506,235,142,28,WS_TABSTOP,106);
 child(w,L"BUTTON",L"Anterior  /  HE",654,235,174,28,WS_TABSTOP,107);
 for(int i=0;i<16;i++){
  int y=275+(i%8)*48;
  child(w,L"STATIC",spec[i].title,16,y,370,18,0,300+i);
  child(w,L"STATIC",spec[i].hint,16,y+18,420,22,0,400+i);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",445,y+3,283,30,TBS_NOTICKS|WS_TABSTOP,200+i);
  s->value[i]=child(w,L"STATIC",L"",733,y+7,93,21,SS_RIGHT,500+i);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  SendMessageW(s->slider[i],TBM_SETPAGESIZE,0,25);
 }
 s->page=0;update(s);SetTimer(w,1,34,nullptr);return true;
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
 case 49:return 801;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=N;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x53504C31;e.version=801;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;s->reset();return &e;
}
