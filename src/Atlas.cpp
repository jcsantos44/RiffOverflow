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

constexpr char product[]="Auto Snap Atlas";
constexpr int N=29,MAX=8192,B=88;
using Z=std::complex<float>;
constexpr Param spec[]={
{"Impact",L"Impacto",L"Mais peso no primeiro golpe, sobretudo abaixo de 200 Hz.","dB",0,9,0.33},
{"Snap",L"Estalo",L"Destaca o clique inicial da caixa e dos pratos.","dB",0,9,0.27},
{"Tight",L"Cauda",L"Encurta apenas a energia que cai depois de um ataque.","dB",0,15,0.24},
{"Protect",L"Proteger voz",L"Preserva notas estaveis, vibrato e o centro da voz.","%",0,100,0.94},
{"Split",L"Separacao",L"Exige mais evidencia de percussao antes de agir.","%",0,100,0.88},
{"Sharp",L"Foco",L"Maior = menos efeito sobre frequencias vizinhas.","%",0,100,0.72},
{"Texture",L"Palhetada",L"Realca detalhes curtos de cordas entre 1,4 e 6 kHz.","dB",0,6,0.12},
{"Sense",L"Sensibilidade",L"Aumente para incluir ataques menores. Reduza se chiar.","%",0,100,0.82},
{"Bass",L"Graves",L"Janela de decaimento do grave. Maior = corte mais longo.","ms",45,300,0.53},
{"High",L"Agudos",L"Janela de decaimento dos pratos e da palhetada.","ms",12,140,0.18},
{"Ring",L"Ressonancias",L"Atenua picos estreitos que persistem depois do golpe.","dB",0,6,0.19},
{"Contour",L"Contorno",L"0% neutro / 100% ponderacao de ataque do H3.","%",0,100,0},
{"Floor",L"Piso",L"Piso relativo ao volume recente. Suba para ignorar detalhes.","dB",-90,-35,0.44},
{"Quality",L"Resolucao",L"1, 2 ou 3 janelas simultaneas. Mais janelas usam mais CPU.","",1,3,1},
{"Mix",L"Mistura",L"Combina o original alinhado e o efeito. Delta segue o Mix.","%",0,100,0.6},
{"Output",L"Saida",L"Mesmo ganho de comparacao em todos os modos.","dB",-15,0,0.47},
{"Listen",L"Monitor",L"","",0,5,0},
{"PreA",L"A  Original",L"","dB",-15,5,.75},
{"PreB",L"B  Atlas",L"","dB",-15,5,.75},
{"Open",L"Abertura",L"","%",0,100,0},
{"SubHit",L"Subgrave / impacto",L"Reforca o inicio do golpe em 30-95 Hz e solta antes da cauda.","dB",0,5,0},
{"Cymbal",L"Pratos / ar",L"Realca o brilho amplo dos pratos e recua diante do S.","dB",0,4,0},
{"Even",L"Caixa / 2a harmonica",L"Mais corpo na caixa. 100% reproduz a referencia.","%",0,150,0},
{"Round",L"Caixa / suavidade",L"Apara o estalo da esteira. 100% reproduz a referencia.","%",0,150,0},
{"Guitar",L"Guitarra / controle de aspereza",L"Reduz picos insistentes e estalos fortes de 2 a 6 kHz.","dB",0,5,0},
{"BassDef",L"Baixo / definicao",L"Destaca as notas graves e seus ataques entre os bumbos.","dB",0,4,0},
{"Rumble",L"Bumbo / profundidade",L"Reforca brevemente o subgrave que segue o impacto.","dB",0,3,0},
{"Voice",L"Voz / centro",L"Destaca notas centrais. Pode incluir guitarra centralizada.","dB",0,2.5,0},
{"Studio",L"Novos ajustes",L"","",0,1,1}};
constexpr const wchar_t* modes[]={L"B  Atlas",L"A  Original",L"Delta",L"Transientes suaves",L"Tonal",L"Pulse anterior"};
constexpr const wchar_t* desc[]={L"Processamento adaptativo. Ou\u00e7a primeiro com o preset Default.",L"A - ORIGINAL. Impacto e Estalo desligados. Clique A > B para ouvir B.",L"S\u00f3 o que mudou. Inclui o timbre e os ataques. Inclui a caixa.",L"Parte estimada como ataque, antes dos ganhos.",L"Restante do sinal, incluindo sons sustentados e ru\u00eddo.",L"Pulse anterior com os mesmos controles. Usa o ganho B."};
constexpr int count=7;
const wchar_t* presets[]={L"Default  /  Atlas",L"Vocal protegido",L"Guitarra e palheta",L"Rock e bateria",L"Grave firme",L"Detalhe suave",L"Percuss\u00e3o seca"};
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
constexpr auto mapname=L"Global\\RiffOverflow_Atlas_Buses_1";
struct Link{
 HANDLE map=nullptr; Meter* data=nullptr;
 void close(){if(data)UnmapViewOfFile(data);if(map)CloseHandle(map);data=nullptr;map=nullptr;}
 ~Link(){close();}
 void open(bool writer){
  if(data)return;
  constexpr DWORD bytes=256*sizeof(Meter);
  if(writer){
   PSECURITY_DESCRIPTOR sd=nullptr;
   if(!meterSecurity(&sd))return;
   SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
   map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,bytes,mapname);LocalFree(sd);
  }else map=OpenFileMappingW(FILE_MAP_READ,FALSE,mapname);
  if(map)data=(Meter*)MapViewOfFile(map,writer?FILE_MAP_WRITE:FILE_MAP_READ,0,0,bytes);
  if(!data)close();
 }
};
struct Bin{
 float hold=0,novelty=0,punch=0,recent=0,crest=0;
 float hist[9]{},mag=0,ref=0,life=0,mask=0,move=0,proposal=0,trans=0,prev=0;
 Z prevL{},prevR{},rotL{},rotR{};
 float bite,vocalBand,note,deep,glint,focus=0,front=0,subShape,topShape,mids,air,warm,f,voice,texture,room,c1,c2;
 int index,group;
};
struct View{float amp[B]{},gain[B]{};};
struct Band{double power=0,avg=0,env=0,hold=0,tail=0;};
struct EdgeDetector{
 double fast=0,slow=0,pulse=0;
 double tick(double x,double floor,double ms,bool bass,double evidence){
  fast+=(-expm1(-ms/(bass?4.:1.8)))*(x-fast);
  double rise=clip(((fast-slow)/(fast+slow+floor)-.17)/.42);
  slow+=(-expm1(-ms/(fast>slow?(bass?17.:12.):60.)))*(fast-slow);
  double vote=rise*evidence*clip(x/(floor*3.));
  pulse+=(-expm1(-ms/(vote>pulse?(bass?3.:1.5):(bass?14.:47.))))*(vote-pulse);
  if(pulse<1e-8)pulse=0;
  return pulse;
 }
};
struct Engine{
 EdgeDetector kick,metal;
 double mixNew=0,rum=0,sheen=0,hatAvg=0,hatFast=0;
 Band bands[16]{};double refLevel=0,base=0,center=0,top=0,amount=0;
 int len=0,hop=0,rev[MAX]{},slot=0,id=0;
 Z a[MAX]{},tw[MAX/2]{};float win[MAX]{};Bin b[MAX/2+1]{};
 void init(int n,int j,double rate){
  kick={};metal={};mixNew=rum=sheen=hatAvg=hatFast=0;base=center=top=amount=refLevel=0;for(auto& g:bands)g=Band{};len=n;id=j;hop=len/(j==0?16:8);slot=0;
  for(int i=0;i<n;i++){
   win[i]=float(.5-.5*cos(2*PI*i/n));
   rev[i]=(rev[i>>1]>>1)|((i&1)*(n/2));
   if(i<n/2)tw[i]=std::polar(1.f,float(-2*PI*i/n));
   if(i<=n/2){
    Bin& q=b[i];q=Bin{};double f=i*rate/n;q.f=float(f);
    q.bite=float(bell(f,3750,.62)*clip((f-1750)/750)*clip((6800-f)/1700));
    q.vocalBand=float(clip((f-250)/340)*clip((2580-f)/880));
    q.note=float((.89*bell(f,85,.68)+.34*bell(f,154,.45))*clip((f-35)/27)*clip((220-f)/60));
    q.deep=float(bell(f,44,.52)*clip((f-18)/13)*clip((82-f)/25));
    q.glint=float(clip((f-7700)/2250)*clip((17800-f)/3100));
    q.subShape=float(clip((f-17.)/15.)*clip((125.-f)/58.)*(.58+.42*bell(f,45,.82)));
    q.topShape=float(clip((f-9800.)/2200.)*clip((18700.-f)/3100.));
    q.mids=float(2.7*bell(f,950,.87)+2.15*bell(f,3300,.56)-.72*bell(f,1900,.36));
    q.air=float(1.75*bell(f,8900,.57)-.55*bell(f,6100,.24));
    q.warm=float(1.55*bell(f,215,.94));
    q.voice=float(clip((f-120)/230)*clip((5100-f)/2400));
    q.texture=float(bell(f,3100,.76));
    q.c1=float(clip((f-235)/310));q.c2=float(clip((f-2000)/2000));
    q.group=std::min(15,int(2*log2(1+f/150.)));q.index=int(clip(log(std::max(20.,f)/20)/log(1000.))*(B-1));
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
  const double ms=1000.*hop/rate,sense=.33-.0028*v[7],split=.01*v[4],protect=.01*v[3];
  // Integrate energy across broad bands before allowing any local spectral motion.
  for(auto& g:bands)g.power=0;
  double energy=0;
  for(int i=0;i<=h;i++){
   double p=double(b[i].mag)*b[i].mag;
   bands[b[i].group].power+=p;energy+=p;
  }
  // Slow stereo-linked spectral balance. Estimate masking before modifying the spectrum.
  double lo=0,midPower=0,hi=0;
  for(int i=0;i<=h;i++){
   double power=double(b[i].mag)*b[i].mag,f=b[i].f;
   if(f>45&&f<430)lo+=power;
   else if(f>=430&&f<4300)midPower+=power;
   else if(f>=4300&&f<15000)hi+=power;
  }
  double smooth=-expm1(-ms/145.);
  base+=smooth*(lo-base);center+=smooth*(midPower-center);top+=smooth*(hi-top);
  amount+=(-expm1(-ms/32.))*(v[19]*.01-amount);
  double maskRatio=base/(base+2.5*center+1e-10);
  double brilliance=1.-clip(3.*top/(base+center+top+1e-10));
  refLevel=std::max(sqrt(energy),refLevel*exp(-ms/370));
  double noise=mode==5?db(v[12]):std::max(1e-8,db(v[12])*std::max(.0001,refLevel*.38));
  // Evidence is pooled across bins, never used to amplify the full signal.
  double subExtra=0,airExtra=0;
  mixNew+=(-expm1(-ms/32.))*((v[28]>.5&&mode!=5?1.:0.)-mixNew);
  if(mixNew<1e-8)mixNew=0;
  double sparkle=0;
  if(mode!=5){
   if(id==0){
    double sub=0;
    for(int i=1;i<=h&&b[i].f<110;i++)sub+=b[i].mag*b[i].mag;
    subExtra=v[20]*kick.tick(sqrt(sub),noise*4,ms,true,1.);
   }
   if(id==quality-1&&rate>=32000){
    double hiss=0,shine=0,peak=0,upper=0;
    int bins=0;
    for(int i=1;i<=h;i++){
     double f=b[i].f,p=double(b[i].mag)*b[i].mag;
     if(f>=4800&&f<9700)hiss+=p;
     if(f>=10200&&f<17400){
      shine+=p;peak=std::max(peak,p);bins++;
      if(f>13200)upper+=p;
     }
    }
    double ratio=shine/(shine+hiss+1e-16);
    double broad=clip((shine/(peak*std::max(1,bins)+1e-16)-.045)*8.);
    double reach=clip(upper/(shine+1e-16)*5.);
    double guard=clip((ratio-.105)/.275);
    // Broad noisy HF onsets with slower shimmer; reject concentrated fricatives.
    double hiBand=sqrt(shine+.12*hiss);
    hatFast+=(-expm1(-ms/2.2))*(hiBand-hatFast);
    hatAvg+=(-expm1(-ms/48.))*(hatFast-hatAvg);
    double edge=clip((hatFast-hatAvg)/(hatFast+hatAvg+noise)*2.4-.24);
    double spreadHF=clip((shine/(peak*std::max(1,bins)+1e-16)-.019)*12.);
    double airy=clip((ratio-.035)*8.2)*clip(upper/(shine+1e-16)*8.);
    double event=edge*spreadHF*airy*clip(hiBand/(noise*6));
    sheen+=(-expm1(-ms/(event>sheen?2.:92.)))*(event-sheen);
    sparkle=sheen*airy;
    airExtra=v[21]*metal.tick(sqrt(shine),noise*2,ms,false,broad*reach*guard)*guard;
   }
  }
  double common=0;
  for(auto& g:bands){
   double x=sqrt(g.power);
   g.env+=(-expm1(-ms/(id==0?6.:3.5)))*(x-g.env);
   double jump=clip(((g.env-g.avg)/(g.env+g.avg+noise*2)-.085-.46*sense)/.24);
   g.avg+=(-expm1(-ms/(g.env>g.avg?25.:55.)))*(g.env-g.avg);
   g.hold=std::max(jump,g.hold*exp(-ms/(id==0?16.:9.)));
   common+=g.hold;
   g.tail=std::max(g.hold,g.tail*exp(-ms/65.));
  }
  // Late bass support, linked to low-band onsets. The initial kick is already boosted.
  if(id==0){
   double evidence=std::max(bands[0].hold,.68*bands[1].hold);
   rum+=(-expm1(-ms/(evidence>rum?26.:47.)))*(evidence-rum);
  }
  // Compare against a frozen, frequency-dilated past spectrum before updating history.
  int lag=std::clamp(int(8/ms+.5),2,8),past=(slot+9-lag)%9;
  for(int i=0;i<=h;i++){
   Bin& z=b[i];
   double x=z.mag,prior=z.hist[past];
   int radius=std::clamp(int(.025*i+.5),1,6);
   for(int k=std::max(0,i-radius);k<=std::min(h,i+radius);k++)
    prior=std::max(prior,double(b[k].hist[past]));
   double floor=noise*.18+.045*z.ref;
   double contrast=(x-prior)/(x+prior+floor);
   z.novelty=float(clip((contrast-.055-.65*sense)/.56)*x/(x+floor));
  }
  for(int i=0;i<=h;i++){
   Bin& z=b[i];double x=z.mag;
   double adj=std::max(b[std::max(i-1,0)].mag,b[std::min(i+1,h)].mag);

   if(x<1e-12&&z.ref<1e-12&&z.life<1e-7&&abs(z.move)<1e-8){z.hold=z.punch=z.recent=z.crest=z.hist[slot]=0;z.proposal=z.trans=0;continue;}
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
   tr=clip(1.45*tr);
   double transientGate=gate;
   {
    // Pool only local, simultaneous rises. Sustained bins veto spill from nearby hits.
    double pool=0,weights=0;
    int radius=std::clamp(int(2+i*.09),2,9);
    for(int k=std::max(0,i-radius);k<=std::min(h,i+radius);k++){
     double w=(radius+1-abs(k-i))*b[k].mag/(b[k].mag+noise*.24);
     pool+=w*b[k].novelty;weights+=w;
    }
    pool/=weights+.000001;
    double level=std::max(x,.45*adj);
    transientGate=level/(level+noise*.26)*clip(4*x/(adj+noise*.05));
    double fresh=clip((x-horizontal)/(x+.1*noise));
    double evidence=(.75*z.novelty+.25*pool*fresh)*(.68+.32*clip(pool*2));
    double stable=clip(horizontal/(x+.08*noise))*(1-.55*phase);
    double event=clip(1.8*evidence)*transientGate*(1-protect*stable)
      *(1-.48*vocal*(1-pool))*(1-.34*split*(1-clip(pool*2)));
    // Bridge window rise to actual attack, then release before the body of the note.
    double peak=std::max(tr,event);
    // Hold through the leading half of the Hann window, then switch to body shaping.
    if(peak>.48&&peak>=.85*z.punch)z.hold=float(id==0?9.:id==1?4.:2.);
    else z.hold=float(std::max(0.,z.hold-ms));
    double fall=z.hold>0?1.:exp(-ms/(id==0?10.:id==1?6.:4.));
    z.punch=float(std::max(peak,z.punch*fall));
    tr=std::max(tr,z.punch*(1-(.14+.38*z.c1)*protect*stable)*(1-.30*vocal));
    z.recent=float(std::max(peak,z.recent*exp(-ms/(.55*(v[8]*(1-z.c1)+v[9]*z.c1)))));
    z.crest=float(std::max(x,z.crest*exp(-ms/(v[8]*(1-z.c1)+v[9]*z.c1))));
   }
   auto& g=bands[z.group];
   if(mode!=5){
    double coherent=g.hold*clip(2*x/(noise+adj*.24))*(1-protect*tonal*.92)*(1-.38*vocal);
    double weight=clip(g.hold+.78*clip((common-1.)/2.6));
    // Suppress FFT leakage from slowly moving isolated notes.
    double support=clip((g.env/(refLevel+1e-10)-.012)*25.);
    tr=clip(1.14*tr*weight+.62*coherent)*support;
   }
   // Soft center mask and persistence relative to nearby FFT bins.
   double voiceLike=clip((mid-.57)/.34)*clip(1.5*tonal)*(1.-phase)*(1.-tr);
   z.front+=float((-expm1(-ms/(voiceLike>z.front?35.:65.)))*(voiceLike-z.front));
   if(z.bite>.001){
    double prominence=clip((x-1.18*vertical)/(x+2.*noise));
    double strength=clip(11.*x/(refLevel+1e-9));
    double peakiness=strength*(.34+.66*prominence)*(.36+.64*clip(tonal*1.5));
    z.focus+=float((-expm1(-ms/(peakiness>z.focus?15.:75.)))*(peakiness-z.focus));
   }
   z.trans=float(tr);z.prev=float(clip(1.45*tonal)*clip(1.5*horizontal/(vertical+noise)-.6));
   double decay=v[8]*(1-z.c1)+v[9]*z.c1;
   z.life=float(std::max(tr,z.life*exp(-ms/(1.55*decay))));
   double tail=clip((-flux-.055)/.46)*clip(1.55*z.life)*gate*clip(1-protect*tonal*.43)*(1-.6*vocal);
   {
    double falling=clip((z.crest-x)/(z.crest+.2*noise)*2.4);
    // A tracked crest can decay while the slow flux still points upward.
    double residual=clip((x-.04*noise)/(.28*noise+x));
    double body=falling*clip(1.75*z.recent)*residual*(1-(.28+.54*z.c1)*protect*tonal)*(1-.65*vocal);
    tail=std::max(tail,body)*(1-clip(1.6*tr));
   }
   double resonance=clip((x-vertical*1.8)/(x+noise))*clip((-flux+.03)/.28)*z.life*gate;
   double rise=v[0]*(1-z.c1)+v[1]*z.c1+v[6]*z.texture*(.60+.65*confidence);
   // Contour interpolates from generic transient shaping to H3 weighting.
   double profile=v[11]*.01;
   double low=1.-profile*(1.-clip((z.f-34.)/36.));
   double upper=profile*clip((z.f-5100.)/2900.);
   double target=rise*tr*(1+.20*profile*z.texture)*(.40+.60*low)*(1-.58*upper)
     -(v[2]*tail+v[10]*resonance)*(.68+.32*low)*(1-.34*upper);
   if(mode!=5){
    if(target<0)target*=clip(g.tail*1.6)*clip((g.env/(refLevel+1e-10)-.012)*25.);
    else target*=1.22;
   }
   z.proposal=float(std::clamp(target,mode==5?-12.:-5.,mode==5?10.:11.));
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
   double w=quality==1?1:id==0?1-z.c1:id==1?z.c1*(quality==3?1-z.c2:1):z.c2;
   if(!w){a[i]=0;if(i>0&&i<h)a[len-i]=0;continue;}
   double spread=.04+.22*(1-v[5]*.01);
   double m;
   {
    double goal=z.proposal*(1-2*spread)+spread*(left.proposal+right.proposal);
    z.move+=float((1-exp(-ms/(mode==5?(goal>z.move?.85:6.):(goal>z.move?1.6:8.))))*(goal-z.move));
    if(abs(z.move)<1e-8)z.move=0;
    m=z.move;
    if(mode!=5){
     // Keep kick fronts intact, make room during bass sustain and ease off bright hits.
     double hit=clip(z.trans*1.6);
     double color=z.mids*(.52+.68*maskRatio)*(1.-.35*hit)
        +z.air*(.18+.90*brilliance)*(1.-.82*hit)
        -z.warm*(.22+.92*maskRatio)*(1.-.95*hit);
     m=std::clamp(m+amount*color,-6.,11.);
     // Keep the previous Open path exact when disabled.
     double extra=subExtra*z.subShape+airExtra*z.topShape;
     m+=std::min(extra,13.5-m);
     if(mixNew>0){
      double sustained=clip(z.prev+.12);
      double kickNow=clip(std::max(double(z.trans),bands[0].hold));
      double bassShape=z.note*(.54+.23*sustained+.28*clip(2*z.trans))*(1.-.96*clip(1.6*kickNow));
      double weight=clip(2.*rum)*(1.-.85*kickNow);
      double hard=clip((m-2.)/6.)*clip(12.*z.mag/(refLevel+1e-10));
      double hurt=z.bite*clip(1.22*z.focus+.55*hard)*(1.-.23*z.trans)*(1.-.85*clip((common-2.)/3.));
      double centerBoost=z.vocalBand*(.66*z.front+.17*(left.front+right.front));
      double lift=v[25]*bassShape+v[26]*z.deep*weight+v[27]*centerBoost;
      lift+=z.glint*sparkle*(1.10*v[21]-.40*airExtra)*clip((10.-m)/4.);
      m=std::clamp(m+mixNew*(lift-v[24]*hurt),-8.,13.5);
     }
    }
   }
   double part=.60*z.mask+.20*(left.mask+right.mask);
   double residual=(mode==3||mode==4)?part:(db(m)-1)*(v[14]*.01);
   float delta=float(w*residual);
   a[i]*=delta;if(i>0&&i<h)a[len-i]*=delta;
   int k=z.index;
   if(w>=.4&&z.mag>graph.amp[k]){
    graph.amp[k]=z.mag;graph.gain[k]=float(mode==1?0:20*log10(std::max(.001,1+(db(m)-1)*(v[14]*.01))));
   }
  }
  fft(true);
  float sc=float(hop/(.375*len*len));
  for(int j=0;j<len;j++)sum[(pos+delay-len+j)&mask]+=a[j]*(win[j]*sc);
 }
};
struct SnareProcessor {
 struct BP {
  float a=0,b=0,c=0;
  Z x1{},x2{},y1{},y2{};
  void init(double sr,double f,double q){
   double w=2*PI*std::min(f,.435*sr)/sr,k=sin(w)/(2*q);
   a=float(k/(1+k));b=float(2*cos(w)/(1+k));c=float((k-1)/(k+1));
  }
  Z step(Z x){
   Z y=a*(x-x2)+b*y1+c*y2;
   x2=x1;x1=x;y2=y1;y1=y;return y;
  }
 };
 struct Sense{
  BP f,g;
  double fast=0,avg=0,recent=0;
  void init(double sr,double hz,double q){f.init(sr,hz,q);g.init(sr,hz,q);}
  double step(Z x,double up,double dn){
   double p=norm(g.step(f.step(x)));
   fast+=up*(p-fast);avg+=dn*(fast-avg);
   recent=std::max(recent*(1.-up*.22),clip((fast-1.52*avg)/(fast+avg+1e-10)*2.1));return recent;
  }
 } core,crack,wires,bottom;
 BP harsh,low,second;
 int look=0;double up=0,dn=0,attack=0,release=0,tail=0,drop=0,gate=0,tone=0,level=0;
 void init(double rate){
  *this=SnareProcessor{};
  core.init(rate,201,1.25);crack.init(rate,3030,.85);wires.init(rate,6550,1.3);bottom.init(rate,76,1.);
  harsh.init(rate,3450,.86);low.init(rate,202,1.65);second.init(rate,404,1.);
  look=int(rate*.004);
  auto k=[rate](double ms){return -expm1(-1000./(rate*ms));};
  up=k(1.35);dn=k(28);attack=k(.65);release=k(6.5);tail=k(21);drop=k(16);
 }
 Z step(Z ahead,Z hit,double evenMix,double softMix){
  double body=core.step(ahead,up,dn),click=crack.step(ahead,up,dn),wire=wires.step(ahead,up,dn);
  bottom.step(ahead,up,dn);
  double support=clip(5*core.fast/(bottom.fast+crack.fast*.35+1e-9));
  double snap=clip(45*crack.fast/(core.fast+bottom.fast*.3+1e-9));
  double width=clip(8*wires.fast/(crack.fast+1e-9));
  double prob=clip((body*click*(.3+.7*wire)-.12)*1.65)*support*snap*width;
  prob*=clip(500*wires.fast/(core.fast+bottom.fast+1e-9));
  gate+=(prob>gate?attack:release)*(prob-gate);
  tone+=(gate>tone?up:tail)*(gate-tone);
  Z edge=harsh.step(hit),bodyBand=low.step(hit);
  double energy=norm(bodyBand);
  level+=(energy>level?up:drop)*(energy-level);
  // Second-order only, band-pass rejects DC and low difference products.
  float l=bodyBand.real(),r=bodyBand.imag();
  Z even=second.step(Z(l*l,r*r)*float(.30/sqrt(level+energy*.17+1e-8)));
  return float(tone)*even*float(evenMix)-float(.27*gate)*edge*float(softMix);
 }
};
struct Shaper{
 SnareProcessor snare;
 AEffect fx{};Host host=nullptr;struct Rect{short top,left,bottom,right;} rect{0,0,766,844};
 HWND panel=nullptr,combo=nullptr,listen=nullptr,descBox=nullptr,chart=nullptr,slider[N]{},value[N]{};
 std::atomic<float> p[N];float savedSub=.68f,savedAir=.65f,savedOpen=.75f,opening[N]{};int page=0;
 double sr=48000;int len=2048,pos=0,clock=0,lastMode=-1,lastQuality=0;
 Engine engines[3];Z ring[MAX]{},result[MAX]{};
 double limiter=1;View graph{};Link publisher,reader;Meter display{};
 // Bus is installation metadata. It never participates in sound or presets.
 std::atomic<int> bus{0};
 Shaper(){
  for(int i=0;i<N;i++)p[i]=float(spec[i].def);
  DWORD session=1;ProcessIdToSessionId(GetCurrentProcessId(),&session);
  if(session==0)publisher.open(true);
 }
 void reset(){
  pos=clock=0;limiter=1;len=sr>96000?8192:sr>48000?4096:sr>=32000?2048:1024;
  fx.initialDelay=len;snare.init(sr);
  std::fill_n(ring,len,Z{});std::fill_n(result,len,Z{});
  for(int j=0;j<3;j++)engines[j].init(len>>(j==0?0:j+1),j,sr);
  graph=View{};
 }
 void share(int mode){
  Meter* q=publisher.data?publisher.data+bus.load():nullptr;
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
float get(AEffect* e,int i){if(i==N)return state(e)->bus.load()/255.f;return unsigned(i)<N?state(e)->p[i].load():0;}
void set(AEffect* e,int i,float v){
 if(i==N&&std::isfinite(v)){state(e)->bus=int(round(std::clamp(v,0.f,1.f)*255));return;}
 if(unsigned(i)<N&&std::isfinite(v))state(e)->p[i]=std::clamp(v,0.f,1.f);}
double val(AEffect* e,int i){double x=spec[i].lo+(spec[i].hi-spec[i].lo)*get(e,i);return i==13||i==16?round(x):x;}
void process(AEffect* e,float** in,float** out,int n){
 if(!in||!out||!in[0]||!in[1]||!out[0]||!out[1])return;
 auto& s=*state(e);double v[N];for(int i=0;i<N;i++)v[i]=val(e,i);
 int mode=int(v[16]),quality=int(v[13]);
 if((s.lastMode!=mode&&std::max(s.lastMode,mode)>2)||s.lastQuality!=quality){
  std::fill_n(s.result,s.len,Z{});s.lastMode=mode;s.lastQuality=quality;
 }
 float trim=float(db(v[15]+v[mode==1?17:18]));double release=-expm1(-1/(s.sr*.06));
 for(int j=0;j<n;j++){
  int i=s.pos;Z dry=s.ring[i],d=s.result[i];
  if(mode<=2){
   Z diff=s.snare.step(s.ring[(i+s.snare.look)&(s.len-1)],dry+d,v[28]>.5?v[22]*.01:1.,v[28]>.5?v[23]*.01:1.);
   d+=float(v[14]*.01)*diff;
  }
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
  bool same=true;for(int i=0;i<15;i++)if(abs(get(&s->fx,i)-presetValue(j,i))>.0001)same=false;
  if(j==0&&(abs(get(&s->fx,19))>.001||abs(get(&s->fx,20))>.001||abs(get(&s->fx,21))>.001))same=false;
  if(j==0)for(int k=22;k<N;k++)if(abs(get(&s->fx,k)-spec[k].def)>.001)same=false;
  if(same){chosen=j;break;}
 }
 SendMessageW(s->combo,CB_SETCURSEL,chosen,0);
 int mode=int(val(&s->fx,16));
 SetDlgItemTextW(s->panel,108,mode==1?L"A > B":L"B > A");
 SendMessageW(s->listen,CB_SETCURSEL,mode,0);SetWindowTextW(s->descBox,mode==0?(get(&s->fx,28)>.5?L"Studio ativo. Ajuste os instrumentos na aba 3.":L"Referencia legada. Novas bandas em pausa e caixa a 100%."):desc[mode]);
 SetDlgItemTextW(s->panel,112,get(&s->fx,28)>.5?L"Legado":L"Ouvir Studio");
 ShowWindow(GetDlgItem(s->panel,111),s->page==2?SW_SHOWNA:SW_HIDE);
 SetDlgItemTextW(s->panel,111,get(&s->fx,20)+get(&s->fx,21)>0?L"Pausar extremos":L"Ativar extremos");
 SetDlgItemTextW(s->panel,109,get(&s->fx,19)>0?L"Fechar brilho":L"Abrir brilho");
 for(int i=0;i<N;i++){
  if(i==16||i==28)continue;
  bool active=i>=20?s->page==2:i>=17||(i/8==s->page);
  for(int base:{200,300,400,500})ShowWindow(GetDlgItem(s->panel,base+i),active?SW_SHOWNA:SW_HIDE);
  if(!active)continue;
  SendMessageW(s->slider[i],TBM_SETPOS,TRUE,long(get(&s->fx,i)*1000+.5f));
  wchar_t buf[48];swprintf_s(buf,L"%.1f %hs",val(&s->fx,i),spec[i].unit);
  SetWindowTextW(s->value[i],buf);
 }
}
void apply(Shaper* s,int j){
 if(j>=0&&j<=count){
  for(int i=0;i<15;i++)change(s,i,j==count?s->opening[i]:float(presetValue(j,i)));
  if(j==count)for(int k:{15,17,18,19,20,21,22,23,24,25,26,27,28})change(s,k,s->opening[k]);
  if(j==0){for(int k=19;k<N;k++)change(s,k,float(spec[k].def));}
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
  txt(6,y-7,j==0?L"0 dB":j>0?L"+14":L"-14",dim);
 }
 for(int i=0;i<B&&live;i++){
  int x=left+i*span/B,xx=left+(i+1)*span/B-1;
  int size=int(clip(1+20*log10(std::max(1e-8,double(m.input[i])))/84)*92);
  box(x,135-size,xx,135,RGB(47,76,105));
  int g=int(std::clamp(m.gain[i],-14.f,14.f)*3.21);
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
  s->reader.open(false);auto m=s->reader.data?s->reader.data+s->bus.load():nullptr;
  if(m){
   LONG start=m->seq;MemoryBarrier();Meter copy;memcpy(&copy,m,sizeof(copy));MemoryBarrier();
   if(!(start&1)&&start==m->seq)memcpy(&s->display,&copy,sizeof(copy));
  }
  InvalidateRect(s->chart,nullptr,FALSE);return 0;
 }
 if(msg==WM_HSCROLL&&lp){
  int i=GetDlgCtrlID((HWND)lp)-200;
  if(i>=0&&i<N&&i!=16){change(s,i,float(SendMessageW((HWND)lp,TBM_GETPOS,0,0))*.001f);update(s);}return 0;
 }
 if(msg==WM_COMMAND){
  int cmd=LOWORD(wp);
  if(HIWORD(wp)==CBN_SELCHANGE){
   int j=int(SendMessageW((HWND)lp,CB_GETCURSEL,0,0));
   if(cmd==104)apply(s,j);
   if(cmd==105&&j>=0&&j<=5){change(s,16,j*.2f);update(s);}
  }else if(HIWORD(wp)==BN_CLICKED){
   if(cmd==112){change(s,28,get(&s->fx,28)>.5?0.f:1.f);change(s,16,0);update(s);}
   if(cmd==110){s->page=2;update(s);}
   if(cmd==111){
    float sub=get(&s->fx,20),air=get(&s->fx,21);
    if(sub+air>0){s->savedSub=sub;s->savedAir=air;}
    change(s,20,sub+air>0?0.f:s->savedSub);change(s,21,sub+air>0?0.f:s->savedAir);

    change(s,16,0);update(s);
   }
   if(cmd==109){
    float f=get(&s->fx,19);
    if(f>0)s->savedOpen=f;
    change(s,19,f>0?0.f:s->savedOpen);change(s,16,0);update(s);
   }
   if(cmd==108){change(s,16,int(val(&s->fx,16))==1?0.f:.2f);update(s);}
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
 HWND w=s->panel=child(parent,L"STATIC",L"",0,0,844,766,WS_CLIPCHILDREN);
 if(!w||!SetWindowSubclass(w,panelProc,1,reinterpret_cast<DWORD_PTR>(s))){closePanel(s);return false;}

 child(w,L"STATIC",L"AUTO SNAP   /   ATLAS",14,15,176,20,0);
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
 s->descBox=child(w,L"STATIC",L"",16,211,540,22,0);
 child(w,L"BUTTON",L"Legado",694,206,134,25,WS_TABSTOP,112);
 child(w,L"BUTTON",L"1   Ataque e textura",14,235,123,28,WS_TABSTOP,102);
 child(w,L"BUTTON",L"2   Cauda e saida",141,235,132,28,WS_TABSTOP,103);
 child(w,L"BUTTON",L"3   Instrumentos",277,235,158,28,WS_TABSTOP,110);
 child(w,L"BUTTON",L"Pausar extremos",558,206,130,25,WS_TABSTOP,111);
 child(w,L"BUTTON",L"Delta  /  Atlas",506,235,142,28,WS_TABSTOP,106);
 child(w,L"BUTTON",L"Pulse / B",654,235,174,28,WS_TABSTOP,107);
 for(int i=0;i<N;i++){
  if((i>=16&&i<20)||i==28)continue;
  int y=275+(i>=20?i-20:i%8)*48;
  child(w,L"STATIC",spec[i].title,16,y,370,18,0,300+i);
  child(w,L"STATIC",spec[i].hint,16,y+18,420,22,0,400+i);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",445,y+3,283,30,TBS_NOTICKS|WS_TABSTOP,200+i);
  s->value[i]=child(w,L"STATIC",L"",733,y+7,93,21,SS_RIGHT,500+i);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  SendMessageW(s->slider[i],TBM_SETPAGESIZE,0,25);
 }
 child(w,L"BUTTON",L"A / B",441,235,60,28,WS_TABSTOP,108);
 child(w,L"STATIC",L"Pre-amp de comparacao em dB  /  depois do detector, antes do limitador. Setas para ajuste fino.",16,653,808,18,0);
 for(int i:{17,18}){
  int x=16+(i-17)*411;
  child(w,L"STATIC",spec[i].title,x,680,76,20,0,300+i);
  s->slider[i]=child(w,TRACKBAR_CLASSW,L"",x+77,676,244,29,TBS_NOTICKS|WS_TABSTOP,200+i);
  s->value[i]=child(w,L"STATIC",L"",x+322,680,75,20,SS_RIGHT,500+i);
  SendMessageW(s->slider[i],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
  SendMessageW(s->slider[i],TBM_SETLINESIZE,0,5);
 }
 child(w,L"BUTTON",L"Fechar brilho",16,718,103,30,WS_TABSTOP,109);
 child(w,L"STATIC",L"Abertura adaptativa",131,714,296,19,0,319);
 child(w,L"STATIC",L"Independente do contorno e dos demais instrumentos.",131,733,306,20,0,419);
 s->slider[19]=child(w,TRACKBAR_CLASSW,L"",445,718,283,29,TBS_NOTICKS|WS_TABSTOP,219);
 s->value[19]=child(w,L"STATIC",L"",733,722,93,21,SS_RIGHT,519);
 SendMessageW(s->slider[19],TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
 SendMessageW(s->slider[19],TBM_SETLINESIZE,0,10);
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
 case 6:case 7:case 8:if(ptr&&i==N){
  if(op==7)snprintf((char*)ptr,8,"%d",state(e)->bus.load());
  else strncpy_s((char*)ptr,8,op==8?"Bus":"",_TRUNCATE);
 }else if(ptr&&unsigned(i)<N){
  if(op==7)snprintf((char*)ptr,8,"%.2f",val(e,i));
  else strncpy_s((char*)ptr,8,op==8?spec[i].key:spec[i].unit,_TRUNCATE);
 }return 1;
 case 0:case 11:case 19:case 35:return 1;
 case 45:case 47:case 48:if(ptr)strncpy_s((char*)ptr,32,product,_TRUNCATE);return 1;
 case 49:return 1002;
 case 58:return 2400;
 default:return 0;
 }
}
}
extern "C" __declspec(dllexport) AEffect* VSTPluginMain(Host host){
 auto* s=new(std::nothrow) Shaper();if(!s)return nullptr;
 auto& e=s->fx;e.magic=0x56737450;e.dispatcher=dispatch;e.numPrograms=1;e.numInputs=e.numOutputs=2;
 e.numParams=N+1;s->host=host;e.flags=17;e.object=s;e.uniqueID=0x53415431;e.version=1002;
 e.setParameter=set;e.getParameter=get;e.processReplacing=process;s->reset();return &e;
}
