#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <atomic>
#include <algorithm>

#pragma comment(lib, "Comctl32.lib")

struct VstRect { short top, left, bottom, right; };
struct AEffect;
using HostCallback = intptr_t (__cdecl*)(AEffect*, int32_t, int32_t, intptr_t, void*, float);
using Dispatcher = intptr_t (__cdecl*)(AEffect*, int32_t, int32_t, intptr_t, void*, float);
using Process = void (__cdecl*)(AEffect*, float**, float**, int32_t);
using SetParameter = void (__cdecl*)(AEffect*, int32_t, float);
using GetParameter = float (__cdecl*)(AEffect*, int32_t);

struct AEffect {
    int32_t magic; Dispatcher dispatcher; Process process; SetParameter setParameter;
    GetParameter getParameter; int32_t numPrograms, numParams, numInputs, numOutputs;
    int32_t flags; void* resvd1; void* resvd2; int32_t initialDelay, realQualities, offQualities;
    float ioRatio; void* object; void* user; int32_t uniqueID, version;
    Process processReplacing; void* processDoubleReplacing; char future[56];
};

enum { kOpen=0, kClose=1, kSetSampleRate=10, kSetBlockSize=11, kMainsChanged=12,
       kGetEffectName=45, kGetVendorString=47, kGetProductString=48, kGetVendorVersion=49,
       kCanDo=51, kGetParamLabel=6, kGetParamDisplay=7, kGetParamName=8,
       kEditOpen=14, kEditClose=15, kEditIdle=19 };
static const int kEditGetRect = 13;
static const int kMagic = 0x56737450;
static const int kCanReplacing = 1 << 4;
static const int kEditor = 1 << 0;
static const int kAutomate = 0;
static const int kParamCount = 5;

struct TubeProfile { const char* name; float asym, softness, bass, treble, cutoff; };
static const TubeProfile profiles[] = {
    {"6A2 (stock)",       0.65f, 1.00f,  0.60f, -0.60f, 19500.0f},
    {"6J1 / EF95",        0.40f, 0.92f,  0.15f, -0.15f, 20500.0f},
    {"5654 / 6AK5",       0.30f, 0.88f,  0.00f,  0.00f, 21500.0f},
    {"6J4 / EF94",        0.80f, 1.08f,  0.85f, -0.90f, 17000.0f},
};

// 4x oversampling, 129-tap Blackman FIR in each direction. Total delay: 32 samples.
struct FIR {
    double z[129]{}; int pos=0;
    double tick(double x, const double* h) {
        z[pos]=x; double y=0; int j=pos;
        for(int i=0;i<129;i++){y+=h[i]*z[j]; if(--j<0)j=128;}
        if(++pos==129)pos=0; return y;
    }
};
struct Channel {
    FIR up,down; double delay[32]{}; int pos=0;
    double dcIn=0,dcOut=0,bass=0,treble=0;
};
struct Instance {
    AEffect effect{}; HostCallback host{}; std::atomic<float> p[kParamCount] = {0.0f, 0.25f, 0.333333f, 0.35f, 0.50f};
    double sampleRate = 48000.0; int blockSize = 512; bool active = false;
    Channel channels[2]{}; double fir[129]{}; double smooth[6]{}; bool primed=false; HWND editor = nullptr; HWND sliders[5]{}; HWND valueLabels[5]{}; HWND tubeCombo=nullptr;
    VstRect rect{0,0,410,560};
};

static HINSTANCE moduleHandle = nullptr;
static const char* paramNames[kParamCount] = {"Tube", "Drive", "Bias", "Mix", "Output"};
static const char* tubeNames[4] = {"6A2 (stock)", "6J1 / EF95", "5654 / 6AK5", "6J4 / EF94"};
static const int sliderIds[kParamCount] = {110,111,112,113,114};

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int tubeIndex(float p) { return (int)std::floor(clampf(p,0,0.9999f)*4.0f); }
static float driveDb(const Instance* s) { return s->p[1] * 24.0f; }
static float biasPct(const Instance* s) { return s->p[2] * 30.0f; }
static float mixWet(const Instance* s) { return s->p[3]; }
static float outputDb(const Instance* s) { return (s->p[4] * 48.0f) - 24.0f; }

static void formatParam(Instance* s, int index, char* out, size_t n) {
    if (index == 0) snprintf(out,n,"%s",profiles[tubeIndex(s->p[0])].name);
    else if (index == 1) snprintf(out,n,"%.1f",driveDb(s));
    else if (index == 2) snprintf(out,n,"%.1f",biasPct(s));
    else if (index == 3) snprintf(out,n,"%.1f",s->p[3]*100.0f);
    else if (index == 4) snprintf(out,n,"%.1f",outputDb(s));
    else snprintf(out,n,"");
}

static void updateLabel(Instance* s, int index) {
    if (!s->editor || !s->valueLabels[index]) return;
    char text[80]; formatParam(s,index,text,sizeof(text));
    SetWindowTextA(s->valueLabels[index],text);
}

static void setParam(Instance* s, int index, float value, bool notify) {
    if (index < 0 || index >= kParamCount) return;
    s->p[index] = std::isfinite(value) ? clampf(value,0.0f,1.0f) : 0.0f;
    if (s->editor) {
        if (index > 0 && s->sliders[index])
            SendMessage(s->sliders[index], TBM_SETPOS, TRUE, (LPARAM)std::lround(s->p[index]*1000.0f));
        updateLabel(s,index);
        if (index == 0 && s->tubeCombo) SendMessage(s->tubeCombo, CB_SETCURSEL, tubeIndex(s->p[0]), 0);
    }
    if (notify && s->host) s->host(&s->effect,kAutomate,index,0,nullptr,s->p[index]);
}

static void resetDSP(Instance* s) {
    for(auto& c:s->channels)c=Channel{};
    s->primed=false;
}
static void initFIR(Instance* s) {
    double sum=0;
    for(int i=0;i<129;i++){
        double n=i-64, a=6.283185307179586*i/128.0;
        double sinc=n==0?0.225:std::sin(6.283185307179586*0.1125*n)/(3.141592653589793*n);
        s->fir[i]=sinc*(0.42-0.5*std::cos(a)+0.08*std::cos(2*a)); sum+=s->fir[i];
    }
    for(auto& h:s->fir)h/=sum;
}
static void __cdecl setParameter(AEffect* e,int32_t i,float v){auto* s=(Instance*)e->object;if(s)setParam(s,i,v,false);}
static float __cdecl getParameter(AEffect* e,int32_t i){auto* s=(Instance*)e->object;return s&&i>=0&&i<kParamCount?s->p[i].load():0.0f;}
static void __cdecl processReplacing(AEffect* e,float** in,float** out,int32_t frames){
    auto* s=(Instance*)e->object;if(!s||!in||!out)return;
    const auto& t=profiles[tubeIndex(s->p[0])];
    // Conservative hi-fi calibration: 0 dB Drive starts well below saturation.
    double target[]={0.12*t.softness*std::pow(10.0,driveDb(s)/20.0),
        t.asym*biasPct(s)/100.0,mixWet(s),std::pow(10.0,outputDb(s)/20.0),
        std::pow(10.0,t.bass/20.0)-1,std::pow(10.0,t.treble/20.0)-1};
    if(!s->primed){std::copy(target,target+6,s->smooth);s->primed=true;}
    double slew=1-std::exp(-1/(0.020*s->sampleRate));
    double bassA=1-std::exp(-6.283185307179586*200/s->sampleRate);
    double trebleA=1-std::exp(-6.283185307179586*4000/s->sampleRate);
    double dcR=std::exp(-6.283185307179586*5/s->sampleRate);
    for(int i=0;i<frames;i++){
        for(int j=0;j<6;j++)s->smooth[j]+=slew*(target[j]-s->smooth[j]);
        double k=s->smooth[0],b=s->smooth[1],tb=std::tanh(b),norm=k*(1-tb*tb);
        for(int ch=0;ch<2;ch++){
            auto& c=s->channels[ch]; double x=std::isfinite(in[ch][i])?in[ch][i]:0;
            double dry=c.delay[c.pos];c.delay[c.pos]=x;c.pos=(c.pos+1)%32;
            double residual=0;
            for(int os=0;os<4;os++){
                double up=c.up.tick(os==0?4*x:0,s->fir);
                // Constant bias gives controlled asymmetry. Remove DC offset and
                // normalize the derivative at zero; retain original linear path.
                double distorted=(std::tanh(k*up+b)-tb)/norm-up;
                double down=c.down.tick(distorted,s->fir);if(os==0)residual=down;
            }
            double dc=residual-c.dcIn+dcR*c.dcOut;c.dcIn=residual;c.dcOut=dc;
            double wet=dry+dc;
            c.bass+=bassA*(wet-c.bass);c.treble+=trebleA*(wet-c.treble);
            wet+=s->smooth[4]*c.bass+s->smooth[5]*(wet-c.treble);
            out[ch][i]=(float)((dry+s->smooth[2]*(wet-dry))*s->smooth[3]);
        }
    }
}

static LRESULT CALLBACK editorProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Instance* s=(Instance*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
    if(msg==WM_NCCREATE){ auto* cs=(CREATESTRUCTW*)lp; s=(Instance*)cs->lpCreateParams; SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)s); }
    if(!s) return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_CREATE){
        s->editor=hwnd;
        HFONT font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
        auto label=[&](const wchar_t* txt,int x,int y,int w,int h){ HWND q=CreateWindowExW(0,L"STATIC",txt,WS_CHILD|WS_VISIBLE,x,y,w,h,hwnd,nullptr,moduleHandle,nullptr); SendMessage(q,WM_SETFONT,(WPARAM)font,TRUE); return q; };
        label(L"Tube Color v2  |  Hi-fi voicings",18,14,340,24);
        label(L"Tube family",18,54,110,20);
        HWND combo=CreateWindowExW(0,WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,145,50,220,120,hwnd,(HMENU)310,moduleHandle,nullptr);
        SendMessage(combo,WM_SETFONT,(WPARAM)font,TRUE);
        for(int i=0;i<4;i++){ wchar_t wname[80]; MultiByteToWideChar(CP_UTF8,0,tubeNames[i],-1,wname,80); SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)wname); }
        s->tubeCombo=combo; SendMessage(combo,CB_SETCURSEL,tubeIndex(s->p[0]),0);
        const wchar_t* names[]={L"Drive",L"Bias",L"Wet mix",L"Output"};
        const wchar_t* units[]={L"dB",L"%",L"% wet",L"dB"};
        for(int i=1;i<5;i++){
            int row=i-1, y=100+row*58;
            label(names[row],18,y,100,20);
            HWND tb=CreateWindowExW(0,TRACKBAR_CLASSW,L"",WS_CHILD|WS_VISIBLE|TBS_AUTOTICKS,115,y-6,245,34,hwnd,(HMENU)(INT_PTR)sliderIds[i],moduleHandle,nullptr);
            SendMessage(tb,TBM_SETRANGE,TRUE,MAKELONG(0,1000)); SendMessage(tb,TBM_SETPOS,TRUE,(LPARAM)std::lround(s->p[i]*1000)); s->sliders[i]=tb;
            HWND val=label(L"",370,y+2,55,20); s->valueLabels[i]=val;
            label(units[row],435,y+2,55,20); updateLabel(s,i);
        }
        label(L"Start: Drive 6 dB, Bias 10%, Wet 35%, Output 0 dB.",18,342,470,22);
        label(L"Voicings are DSP interpretations, not measured captures of physical tubes.",18,365,470,22);
        return 0;
    }
    if(msg==WM_HSCROLL){
        HWND control=(HWND)lp; int id=GetDlgCtrlID(control);
        for(int i=1;i<5;i++) if(id==sliderIds[i]){ setParam(s,i,(float)SendMessage(control,TBM_GETPOS,0,0)/1000.0f,true); return 0; }
    }
    if(msg==WM_COMMAND && LOWORD(wp)==310 && HIWORD(wp)==CBN_SELCHANGE){ int i=(int)SendMessage((HWND)lp,CB_GETCURSEL,0,0); setParam(s,0,(i+0.01f)/4.0f,true); return 0; }
    if(msg==WM_DESTROY){ s->editor=nullptr; return 0; }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

static intptr_t __cdecl dispatcher(AEffect* e,int32_t op,int32_t index,intptr_t value,void* ptr,float opt){
    auto* s=(Instance*)e->object;
    switch(op){
    case kOpen: return 1;
    case kClose: if(s){ if(s->editor) DestroyWindow(s->editor); UnregisterClassW(L"TubeColorU10EditorV2",moduleHandle); delete s; } return 1;
    case kSetSampleRate: if(s) s->sampleRate=opt>1000?opt:48000; return 1;
    case kSetBlockSize: if(s) s->blockSize=(int)value; return 1;
    case kMainsChanged: if(s)resetDSP(s); return 1;
    case kGetEffectName: if(ptr) strncpy_s((char*)ptr,64,"Tube Color U10",_TRUNCATE); return 1;
    case kGetProductString: if(ptr) strncpy_s((char*)ptr,64,"Tube Color U10",_TRUNCATE); return 1;
    case kGetVendorString: if(ptr) strncpy_s((char*)ptr,64,"Stack Overdrive",_TRUNCATE); return 1;
    case kGetVendorVersion: return 200;
    case kGetParamName: if(ptr && index>=0&&index<kParamCount) strncpy_s((char*)ptr,8,paramNames[index],_TRUNCATE); return 1;
    case kGetParamDisplay: if(ptr&&s) formatParam(s,index,(char*)ptr,8); return 1;
    case kGetParamLabel: if(ptr){ const char* u=index==1||index==4?"dB":(index==2||index==3?"%":""); strncpy_s((char*)ptr,8,u,_TRUNCATE); } return 1;
    case kCanDo: if(ptr && (strcmp((char*)ptr,"plugAsChannelInsert")==0 || strcmp((char*)ptr,"plugAsSend")==0)) return 1; return 0;
    case kEditGetRect: if(ptr&&s){ *(VstRect**)ptr=&s->rect; return 1; } return 0;
    case kEditOpen: if(!s) return 0; {
        INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES}; InitCommonControlsEx(&ic);
        { WNDCLASSW wc{}; wc.lpfnWndProc=editorProc; wc.hInstance=moduleHandle; wc.lpszClassName=L"TubeColorU10EditorV2"; wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); RegisterClassW(&wc); }
        s->editor=CreateWindowExW(0,L"TubeColorU10EditorV2",L"Tube Color U10",WS_CHILD|WS_VISIBLE,0,0,560,410,(HWND)ptr,nullptr,moduleHandle,s); return s->editor?1:0;
    }
    case kEditClose: if(s&&s->editor) DestroyWindow(s->editor); return 1;
    case kEditIdle: return 1;
    default:return 0;
    }
}

extern "C" __declspec(dllexport) AEffect* __cdecl VSTPluginMain(HostCallback host){
    auto* s=new Instance(); s->host=host; s->effect.magic=kMagic; s->effect.dispatcher=dispatcher;
    s->effect.setParameter=setParameter; s->effect.getParameter=getParameter; s->effect.numPrograms=1;
    s->effect.numParams=kParamCount; s->effect.numInputs=2; s->effect.numOutputs=2;
    s->effect.flags=kCanReplacing|kEditor; s->effect.object=s; s->effect.uniqueID=0x54435531;
    s->effect.version=200; s->effect.initialDelay=32; initFIR(s); s->effect.processReplacing=processReplacing;  return &s->effect;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID){if(reason==DLL_PROCESS_ATTACH)moduleHandle=h;return TRUE;}
