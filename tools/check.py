"""Offline regression and commissioning. No recording or sound playback."""
import contextlib
import ctypes as c
import json
import platform
import subprocess
import sys
import tempfile
import time
import uuid
from pathlib import Path

import numpy as np

from stack import (BIN, ROOT, LOCAL, PLUGINS, capture, deploy, digest, load_profile,
                   render_config, save, validate)
from tools.host import P, Plugin


def fixture(rate):
    t=np.arange(rate)/rate
    d=t%.25
    rng=np.random.default_rng(2026)
    low=.064*np.sin(2*np.pi*84*t)
    kick=.19*np.sin(2*np.pi*55*d)*np.exp(-21*d)
    snare=(.09*np.sin(2*np.pi*194*d)+.03*rng.normal(size=len(t)))*np.exp(-36*d)
    center=.04*np.sin(2*np.pi*660*t+.4*np.sin(22*t))
    edge=.014*np.sin(2*np.pi*3330*t+.7*np.sin(29*t))
    body=low+center+np.where(t%.5<.25,kick,snare)
    return np.array([body+edge,body-.4*edge],dtype='f')


def db(x):
    return round(float(10*np.log10(np.mean(x.astype(float)**2)+1e-20)),3)


def contrast(x):
    t=np.arange(x.shape[1])/x.shape[1]
    d=t%.25
    return db(x[:,(t>=.25)&(d<.03)])-db(x[:,(t>=.25)&(d>=.065)&(d<.13)])


def probe(profile):
    sr=44100
    x=fixture(sr)
    y=x.copy()
    report={'profile':profile['name'],'sample_rate':sr,'stages':[]}
    for stage in profile['chain']:
        if not stage['enabled']:
            continue
        name=stage['plugin']
        with Plugin(BIN/(name+'.dll')) as plug:
            t=time.perf_counter()
            y=plug.render(y,sr,stage['params'])
            report['stages'].append(dict(plugin=name,samples_delay=plug.e.delay,
                                         elapsed_s=round(time.perf_counter()-t,4),
                                         peak=float(np.max(abs(y))),rms_dbfs=db(y)))
    report['rms_change_db']=round(db(y)-db(x),2)
    report['attack_contrast_change_db']=round(contrast(y)-contrast(x),2)
    report['peak']=float(np.max(abs(y)))
    bands=[30,100,250,500,1500,3000,5500,9000,16000]
    freq=np.fft.rfftfreq(sr,1/sr)
    def energy(w,lo,hi):
        v=abs(np.fft.rfft(w*np.hanning(sr),axis=1))[:,(freq>=lo)&(freq<hi)]
        return db(v)
    report['band_gain_db']={f'{lo}-{hi}':round(energy(y,lo,hi)-energy(x,lo,hi),2)
                            for lo,hi in zip(bands,bands[1:])}
    path=LOCAL/('probe-'+uuid.uuid4().hex[:10]+'.json')
    save(path,report)
    print(json.dumps(report,indent=2),path)
    return report
