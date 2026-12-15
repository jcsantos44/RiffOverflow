// HiFi Tube v3 -- generic, gain-normalized hi-fi triode circuit.
// Independent source: previous plugin versions are deliberately untouched.
// Model equations, calibration and limitations are documented in README-v3.md.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr int osFactor = 4, taps = 129, latency = 32;
enum Param { Drive, Feedback, Recovery, Bass, Treble, Mix, Output, ToneOn, Bypass, paramCount };
constexpr float defaults[paramCount] = {.25f,.25f,.5f,.5f,.5f,1.f,.7f,0.f,0.f};
const char* names[paramCount] = {"Drive","Feedbk","Recover","Bass","Treble","Mix","Output","Tone","Bypass"};
constexpr double supply=120., ra=22000., rk=1000., rs=10000., rg=1000000.;
constexpr double mu=20., perveance=.001, gridPerveance=.0002;
double limit(double x,double lo,double hi) { return std::clamp(x,lo,hi); }
double dbGain(double d) { return std::pow(10.,d/20.); }

struct Vec { double p=0,g=0,k=0; };
struct Mat {
    double a,b,c,d,e,f,g,h,i;
    Vec solve(Vec v) const {
        const double A=e*i-f*h, B=c*h-b*i, C=b*f-c*e;
        const double D=f*g-d*i, E=a*i-c*g, F=c*d-a*f;
        const double G=d*h-e*g, H=b*g-a*h, I=a*e-b*d;
        const double det=a*A+b*D+c*G;
        return {(A*v.p+B*v.g+C*v.k)/det,
                (D*v.p+E*v.g+F*v.k)/det,
                (G*v.p+H*v.g+I*v.k)/det};
    }
};

// Smooth positive part, with its analytic derivative. Stable for negative x.
double positive(double x,double width,double& derivative) {
    const double r=std::sqrt(x*x+width*width);
    derivative=.5*(1.+x/r);
    return x>=0 ? .5*(x+r) : .5*width*width/(r-x);
}
struct Currents { double plate,grid,gm,gp,gg; };
Currents currents(Vec v) {
    double dq,dv,dg;
    const double q=positive(v.g-v.k+(v.p-v.k)/mu,.04,dq);
    const double vp=positive(v.p-v.k,.1,dv);
    const double grid=positive(v.g-v.k,.02,dg);
    const double root=std::sqrt(q), rootGrid=std::sqrt(grid);
    const double plateFactor=vp/(vp+5.);
    const double base=perveance*q*root;
    const double gm=1.5*perveance*root*dq*plateFactor;
    return {base*plateFactor,gridPerveance*grid*rootGrid,
            gm,gm/mu+base*5.*dv/((vp+5.)*(vp+5.)),
            1.5*gridPerveance*rootGrid*dg};
}
Mat jacobian(Currents t,double capConductance,double beta) {
    return {1./ra+t.gp,t.gm,-t.gp-t.gm,
            -beta/rs,1./rs+1./rg+t.gg,-t.gg,
            -t.gp,-t.gm-t.gg,1./rk+capConductance+t.gp+t.gm+t.gg};
}

struct Circuit {
    Vec operating{},state{};
    Currents idle{};
    double previousCathode=0.,linearCathode=0.,effectiveConductance=0.;
    unsigned failures=0;
    void solveOperatingPoint() {
        state={75.,0.,2.};
        for(int j=0;j<30;++j) {
            const auto t=currents(state);
            Vec f={(state.p-supply)/ra+t.plate,state.g/rs+state.g/rg+t.grid,
                   state.k/rk-t.plate-t.grid};
            const Vec delta=jacobian(t,0.,0.).solve(f);
            state.p-=delta.p; state.g-=delta.g; state.k-=delta.k;
        }
        operating=state; idle=currents(state);
        previousCathode=state.k; linearCathode=0.; failures=0;
        const Mat a=jacobian(idle,0.,0.);
        // Cathode driving-point conductance with the plate and grid eliminated.
        const double gridPerCathode=-a.f/a.e;
        const double platePerCathode=-(a.b*gridPerCathode+a.c)/a.a;
        effectiveConductance=a.i+a.g*platePerCathode+a.h*gridPerCathode;
    }
    double tick(double vin,double capG,double beta,const Vec& linInput,
                const Vec& linHistory,double gain) {
        // Implicit backward Euler: C*(Vk[n]-Vk[n-1])/dt + Vk/Rk = Ip + Ig.
        // Grid source includes negative feedback from the inverted plate output.
        // A damped 3-node Newton solve includes grid conduction and plate loading.
        vin=limit(vin,-24.,24.); // bounded overload domain, far beyond the default.
        bool converged=false;
        for(int j=0;j<16;++j) {
            const auto t=currents(state);
            const Vec f={(state.p-supply)/ra+t.plate,
                (state.g-vin-beta*(state.p-operating.p))/rs+state.g/rg+t.grid,
                state.k/rk+capG*(state.k-previousCathode)-t.plate-t.grid};
            const Vec delta=jacobian(t,capG,beta).solve(f);
            const double scale=std::max({1.,std::abs(delta.p)/30.,std::abs(delta.g)/4.,std::abs(delta.k)/1.});
            state.p-=delta.p/scale; state.g-=delta.g/scale; state.k-=delta.k/scale;
            if(std::max({std::abs(delta.p),std::abs(delta.g),std::abs(delta.k)})<1.e-8) {converged=true;break;}
        }
        if(!converged) ++failures;
        if(!std::isfinite(state.p)||!std::isfinite(state.g)||!std::isfinite(state.k)) {
            state=operating; previousCathode=operating.k; linearCathode=0.; ++failures; return 0.;
        }
        const double linearPlate=linInput.p*vin+linHistory.p*linearCathode;
        linearCathode=linInput.k*vin+linHistory.k*linearCathode;
        previousCathode=state.k;
        // Subtract the identically discretized small-signal circuit. Preserve its
        // nonlinear memory, but do not impose its linear response on the music.
        return (-(state.p-operating.p)+linearPlate)/gain;
    }
};

struct Oversampler {
    double input[33]{},residual[taps]{};
    int inPos=0,outPos=0;
    void push(double x) { if(++inPos==33)inPos=0; input[inPos]=x; }
    double up(int phase,const double* h) const {
        double y=0.; int j=inPos;
        for(int n=phase;n<taps;n+=osFactor) {y+=4.*h[n]*input[j]; if(--j<0)j=32;}
        return y;
    }
    double down(double x,const double* h,bool emit) {
        residual[outPos]=x; double y=0.; int j=outPos;
        if(emit) for(int n=0;n<taps;++n) {y+=h[n]*residual[j]; if(--j<0)j=taps-1;}
        if(++outPos==taps)outPos=0;
        return y;
    }
};
struct Channel {
    Circuit tube; Oversampler os;
    double delay[latency]{}; int position=0;
    double dcIn=0.,dcOut=0.,lowState=0.,highState=0.;
    void reset() { *this=Channel{}; tube.solveOperatingPoint(); }
};
} // namespace

// Minimal VST2 ABI, matching the host used by Equalizer APO.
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
struct Rect {short top,left,bottom,right;};
struct Instance {
    AEffect effect{}; Host host=nullptr;
    std::atomic<float> param[paramCount];
    double smooth[paramCount]{},rate=48000.,fir[taps]{};
    Channel channel[2]; bool primed=false;
    std::atomic<float> inputPeak{0},outputPeak{0},differenceDb{-160};
    std::atomic<unsigned> solverFailures{0};
    HWND editor=nullptr,slider[paramCount]{},value[paramCount]{},check[3]{},meter=nullptr;
    Rect rect{0,0,615,690};
    Instance() {
        for(int j=0;j<paramCount;++j)param[j]=defaults[j];
        double sum=0.;
        for(int j=0;j<taps;++j) {
            const double n=j-64.,angle=2.*pi*j/128.;
            const double sinc=n==0?.225:std::sin(2.*pi*.1125*n)/(pi*n);
            fir[j]=sinc*(.42-.5*std::cos(angle)+.08*std::cos(2.*angle)); sum+=fir[j];
        }
        for(auto& h:fir)h/=sum;
        for(auto& c:channel)c.reset();
    }
    void reset() {
        for(auto& c:channel)c.reset(); primed=false;
        inputPeak=0;outputPeak=0;differenceDb=-160;solverFailures=0;
    }
};
static HINSTANCE module=nullptr;
static const wchar_t* editorClass=L"HiFiTubeV3Editor";

static double physical(int i,double p) {
    switch(i) {
    case Drive:return .35*dbGain(24.*p);
    case Feedback:return .18*p;
    case Recovery:return .005*std::pow(30.,p);
    case Bass:case Treble:return dbGain(12.*p-6.);
    case Output:return dbGain(30.*p-24.);
    case ToneOn:case Bypass:return p>=.5?1.:0.;
    default:return p;
    }
}
static void formatParam(Instance* s,int i,char* text,size_t size) {
    const double p=s->param[i].load();
    if(i==Drive)snprintf(text,size,"%.1f",24.*p);
    else if(i==Recovery)snprintf(text,size,"%.1f",1000.*physical(i,p));
    else if(i==Bass||i==Treble)snprintf(text,size,"%+.1f",12.*p-6.);
    else if(i==Output)snprintf(text,size,"%+.1f",30.*p-24.);
    else if(i==ToneOn||i==Bypass)snprintf(text,size,"%s",p>=.5?"On":"Off");
    else snprintf(text,size,"%.0f",100.*p);
}
static void refreshEditor(Instance* s) {
    if(!s->editor)return;
    for(int i=0;i<=Output;++i) {
        if(GetCapture()!=s->slider[i])SendMessage(s->slider[i],TBM_SETPOS,TRUE,(LPARAM)std::lround(s->param[i]*1000));
        char text[32];formatParam(s,i,text,sizeof(text));SetWindowTextA(s->value[i],text);
    }
    SendMessage(s->check[0],BM_SETCHECK,s->param[ToneOn]>=.5?BST_CHECKED:BST_UNCHECKED,0);
    SendMessage(s->check[1],BM_SETCHECK,s->param[Bypass]>=.5?BST_CHECKED:BST_UNCHECKED,0);
    const float in=s->inputPeak.exchange(0),out=s->outputPeak.exchange(0);
    char text[180];
    snprintf(text,sizeof(text),"Instance input %.1f dBFS   Output %.1f dBFS   Tube difference %.1f dB%s",
        20.*std::log10(std::max(in,1.e-8f)),20.*std::log10(std::max(out,1.e-8f)),
        s->differenceDb.load(),out>1.f?"   |   OVER 0 dBFS":"");
    SetWindowTextA(s->meter,text);
}
static void __cdecl setParameter(AEffect* e,int32_t i,float v) {
    if(i>=0&&i<paramCount)static_cast<Instance*>(e->object)->param[i]=std::isfinite(v)?(float)limit(v,0.,1.):defaults[i];
}
static float __cdecl getParameter(AEffect* e,int32_t i) {
    return i>=0&&i<paramCount?static_cast<Instance*>(e->object)->param[i].load():0.f;
}
static void userParameter(Instance* s,int i,float p) {
    setParameter(&s->effect,i,p);
    if(s->host)s->host(&s->effect,0,i,0,nullptr,s->param[i]);
}
static void peakStore(std::atomic<float>& dst,float p) {
    float old=dst.load();while(old<p&&!dst.compare_exchange_weak(old,p)){}
}
static void __cdecl processAudio(AEffect* e,float** input,float** output,int32_t frames) {
    auto* s=static_cast<Instance*>(e->object);
    if(!input||!output||!input[0]||!input[1]||!output[0]||!output[1]||frames<=0)return;
    double target[paramCount];
    for(int j=0;j<paramCount;++j)target[j]=physical(j,s->param[j]);
    if(!s->primed) {std::copy(target,target+paramCount,s->smooth);s->primed=true;}
    const double slew=1.-std::exp(-1./(.025*s->rate));
    const double dcPole=std::exp(-2.*pi*3./s->rate);
    const double bassG=std::tan(pi*120./s->rate),trebleG=std::tan(pi*4000./s->rate);
    const double bassA=bassG/(1.+bassG),trebleA=trebleG/(1.+trebleG);
    double inPeak=0.,outPeak=0.,differencePower=0.,signalPower=0.;
    for(int n=0;n<frames;++n) {
        for(int j=0;j<paramCount;++j)s->smooth[j]+=slew*(target[j]-s->smooth[j]);
        const double drive=s->smooth[Drive],beta=s->smooth[Feedback];
        const auto& reference=s->channel[0].tube;
        const double capG=s->smooth[Recovery]*reference.effectiveConductance*s->rate*osFactor;
        const Mat a=jacobian(reference.idle,capG,beta);
        const Vec linInput=a.solve({0.,1./rs,0.}),linHistory=a.solve({0.,0.,capG});
        const auto t=reference.idle;
        const double highGain=t.gm/((1./ra+t.gp)*(1.+rs/rg+rs*t.gg)+beta*t.gm);
        for(int ch=0;ch<2;++ch) {
            auto& c=s->channel[ch];
            const double x=std::isfinite(input[ch][n])?limit(input[ch][n],-100.,100.):0.;
            inPeak=std::max(inPeak,std::abs(x));
            const double dry=c.delay[c.position];c.delay[c.position]=x;c.position=(c.position+1)%latency;
            c.os.push(x); double residual=0.;
            for(int phase=0;phase<osFactor;++phase) {
                const double up=c.os.up(phase,s->fir);
                const double delta=c.tube.tick(up*drive,capG,beta,linInput,linHistory,highGain)/drive;
                const double down=c.os.down(delta,s->fir,phase==0);if(phase==0)residual=down;
            }
            const double ac=residual-c.dcIn+dcPole*c.dcOut;c.dcIn=residual;c.dcOut=ac;
            const double tubeMix=s->smooth[Mix]*(1.-s->smooth[Bypass]);
            const double tube=dry+tubeMix*ac;
            const double lowV=bassA*(tube-c.lowState),low=lowV+c.lowState;c.lowState=low+lowV;
            const double bass=tube+(s->smooth[Bass]-1.)*low;
            const double highV=trebleA*(bass-c.highState),highLow=highV+c.highState;c.highState=highLow+highV;
            const double toned=highLow+s->smooth[Treble]*(bass-highLow);
            const double toneMix=s->smooth[ToneOn]*(1.-s->smooth[Bypass]);
            const double y=(tube+toneMix*(toned-tube))*s->smooth[Output];
            output[ch][n]=(float)y;outPeak=std::max(outPeak,std::abs(y));
            differencePower+=(tubeMix*ac)*(tubeMix*ac);signalPower+=dry*dry;
        }
    }
    peakStore(s->inputPeak,(float)inPeak);peakStore(s->outputPeak,(float)outPeak);
    s->differenceDb=(float)(10.*std::log10(std::max(differencePower,1.e-30)/std::max(signalPower,1.e-14)));
    s->solverFailures=s->channel[0].tube.failures+s->channel[1].tube.failures;
}

static LRESULT CALLBACK editorProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    auto* s=reinterpret_cast<Instance*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(message==WM_NCCREATE) {
        s=static_cast<Instance*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
    }
    if(!s)return DefWindowProcW(hwnd,message,wp,lp);
    if(message==WM_CREATE) {
        s->editor=hwnd;const HFONT font=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        auto label=[&](const wchar_t* text,int x,int y,int w,int h) {
            HWND q=CreateWindowExW(0,L"STATIC",text,WS_CHILD|WS_VISIBLE,x,y,w,h,hwnd,nullptr,module,nullptr);
            SendMessage(q,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return q;
        };
        label(L"HiFi Tube  /  Dynamic triode stage",18,14,640,24);
        label(L"For finished music and headphones. Generic circuit; no named-amp claim.",18,40,645,22);
        const wchar_t* titles[]={L"Drive",L"Feedback",L"Recovery",L"Bass",L"Treble",L"Wet mix",L"Output"};
        const wchar_t* units[]={L"dB",L"%",L"ms",L"dB",L"dB",L"% wet",L"dB"};
        const wchar_t* hints[]={L"More tube excitation; small-signal gain compensated.",
            L"More negative feedback reduces coloration.",L"Cathode capacitor recovery; most apparent on bass and bursts.",
            L"Broad shelf around 120 Hz. Requires tone controls on.",L"Broad shelf around 4 kHz. Requires tone controls on.",
            L"0% = clean tube path; 100% = full modeled stage.",L"Listening level / headroom. Also applies during clean comparison."};
        for(int i=0;i<=Output;++i) {
            const int y=78+i*59;
            label(titles[i],18,y,100,20);
            s->slider[i]=CreateWindowExW(0,TRACKBAR_CLASSW,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|TBS_AUTOTICKS,
                120,y-5,350,30,hwnd,reinterpret_cast<HMENU>((INT_PTR)(100+i)),module,nullptr);
            SendMessage(s->slider[i],TBM_SETRANGE,TRUE,MAKELONG(0,1000));
            s->value[i]=label(L"",485,y,60,20);label(units[i],550,y,70,20);
            label(hints[i],120,y+24,550,20);
        }
        s->check[0]=CreateWindowExW(0,L"BUTTON",L"Tone controls on",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTOCHECKBOX,
            18,495,180,25,hwnd,reinterpret_cast<HMENU>(200),module,nullptr);
        s->check[1]=CreateWindowExW(0,L"BUTTON",L"Compare clean (same output level)",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTOCHECKBOX,
            210,495,300,25,hwnd,reinterpret_cast<HMENU>(201),module,nullptr);
        s->check[2]=CreateWindowExW(0,L"BUTTON",L"Reset",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,
            575,495,80,25,hwnd,reinterpret_cast<HMENU>(202),module,nullptr);
        for(auto q:s->check)SendMessage(q,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        s->meter=label(L"",18,537,650,22);
        label(L"4x oversampling | 32 samples latency | Output meter shows sample peaks, not true peaks.",18,566,655,22);
        label(L"APO Editor meters describe its analysis instance, not the separate live audio engine.",18,590,655,20);
        SetTimer(hwnd,1,100,nullptr);refreshEditor(s);return 0;
    }
    if(message==WM_HSCROLL) {
        const HWND control=reinterpret_cast<HWND>(lp);const int i=GetDlgCtrlID(control)-100;
        if(i>=0&&i<=Output) {userParameter(s,i,(float)SendMessage(control,TBM_GETPOS,0,0)/1000.f);return 0;}
    }
    if(message==WM_COMMAND&&HIWORD(wp)==BN_CLICKED) {
        const int id=LOWORD(wp);
        if(id==200||id==201)userParameter(s,id==200?ToneOn:Bypass,SendMessage(reinterpret_cast<HWND>(lp),BM_GETCHECK,0,0)==BST_CHECKED?1.f:0.f);
        else if(id==202)for(int i=0;i<paramCount;++i)userParameter(s,i,defaults[i]);
        refreshEditor(s);return 0;
    }
    if(message==WM_TIMER) {refreshEditor(s);return 0;}
    if(message==WM_DESTROY) {KillTimer(hwnd,1);s->editor=nullptr;return 0;}
    return DefWindowProcW(hwnd,message,wp,lp);
}
static intptr_t __cdecl dispatch(AEffect* e,int32_t op,int32_t index,intptr_t,void* ptr,float opt) {
    auto* s=static_cast<Instance*>(e->object);
    switch(op) {
    case 0:return 1;
    case 1:if(s->editor)DestroyWindow(s->editor);delete s;return 1;
    case 10:if(std::isfinite(opt)&&opt>=8000&&opt<=768000&&s->rate!=opt){s->rate=opt;s->reset();}return 1;
    case 11:return 1;
    case 12:s->reset();return 1;
    case 6:if(ptr){const char* u=index==Drive||index==Bass||index==Treble||index==Output?"dB":index==Recovery?"ms":index==Feedback||index==Mix?"%":"";strncpy_s((char*)ptr,8,u,_TRUNCATE);}return 1;
    case 7:if(ptr&&index>=0&&index<paramCount)formatParam(s,index,(char*)ptr,8);return 1;
    case 8:if(ptr&&index>=0&&index<paramCount)strncpy_s((char*)ptr,8,names[index],_TRUNCATE);return 1;
    case 13:if(ptr)*static_cast<Rect**>(ptr)=&s->rect;return 1;
    case 14:{
        if(s->editor)DestroyWindow(s->editor);
        INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES};InitCommonControlsEx(&ic);
        WNDCLASSW wc{};wc.lpfnWndProc=editorProc;wc.hInstance=module;wc.lpszClassName=editorClass;
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);RegisterClassW(&wc);
        s->editor=CreateWindowExW(0,editorClass,L"HiFi Tube",WS_CHILD|WS_VISIBLE,0,0,690,615,
            static_cast<HWND>(ptr),nullptr,module,s);return s->editor?1:0;}
    case 15:if(s->editor)DestroyWindow(s->editor);return 1;
    case 19:return 1;
    case 45:case 48:if(ptr)strncpy_s((char*)ptr,32,"HiFi Tube v3",_TRUNCATE);return 1;
    case 47:if(ptr)strncpy_s((char*)ptr,64,"HiFi DSP",_TRUNCATE);return 1;
    case 49:return 300;
    case 51:return ptr&&(!strcmp((char*)ptr,"plugAsChannelInsert")||!strcmp((char*)ptr,"plugAsSend"));
    default:return 0;
    }
}
extern "C" __declspec(dllexport) AEffect* __cdecl VSTPluginMain(Host host) {
    auto* s=new Instance();s->host=host;auto& e=s->effect;
    e.magic=0x56737450;e.dispatcher=dispatch;e.setParameter=setParameter;e.getParameter=getParameter;
    e.numPrograms=1;e.numParams=paramCount;e.numInputs=e.numOutputs=2;e.flags=(1<<4)|1;
    e.initialDelay=latency;e.object=s;e.uniqueID=0x48465433;e.version=300;
    e.processReplacing=processAudio;return &e;
}
// Read-only diagnostics for the offline validation harness, not an audio control.
extern "C" __declspec(dllexport) unsigned __cdecl HiFiTubeSolverFailures(AEffect* e) {
    return static_cast<Instance*>(e->object)->solverFailures.load();
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {if(reason==DLL_PROCESS_ATTACH)module=h;return TRUE;}
