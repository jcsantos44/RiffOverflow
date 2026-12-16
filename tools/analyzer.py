"""Silent, delay-aligned displays based on real plugin output."""
import numpy as np
from stack import BIN
from tools.host import Plugin

RATE=48000


def signal(tone):
    t=np.arange(19200)/RATE
    if tone:
        wave=10**(-18/20)*np.sin(2*np.pi*1000*t)
    else:
        rng=np.random.default_rng(88)
        wave=.035*np.sin(2*np.pi*110*t)+.016*np.sin(2*np.pi*330*t)
        for start,base,amp in ((.025,65,.38),(.145,184,.25),(.22,90,.18),(.31,235,.3)):
            d=np.maximum(0,t-start)
            attack=(t>start)*(1-np.exp(-2200*d))
            wave+=attack*amp*(np.sin(2*np.pi*(base*d+1-np.exp(-75*d)))*np.exp(-36*d)
                             +.37*rng.normal(size=len(d))*np.exp(-130*d))
    return np.array([wave,wave],dtype='f')


def level(v):
    return 20*np.log10(np.maximum(1e-7,np.abs(v)))


def analyze(stages,tone):
    x=signal(tone)
    y=x
    delay=0
    for item in stages:
        if item['enabled']:
            with Plugin(BIN/(item['plugin']+'.dll')) as p:
                y=p.render(y,RATE,item['params'])
                delay+=p.e.delay
    a,b=x[0].astype(float),y[0].astype(float)
    def spectrum(v):
        win=np.hanning(len(v))
        return level(2*np.abs(np.fft.rfft(v*win))/win.sum())
    def rms(v):
        return float(level(np.sqrt(np.mean(v*v))))
    data=dict(peak=float(level(np.max(abs(b)))),change=rms(b)-rms(a),delay=delay/RATE*1000)
    if tone:
        harmonics=spectrum(b[-9600:])[200:2600:200]
        data.update(harmonics=harmonics-harmonics[0],x=a[-336:-240],y=b[-336:-240])
    else:
        edges=np.geomspace(8,8000,161).astype(int)
        def bands(v):
            sp=spectrum(v)
            return np.array([max(sp[i:max(i+1,j)]) for i,j in zip(edges,edges[1:])])
        data.update(before=bands(a),after=bands(b),x=a,y=b)
    return data

