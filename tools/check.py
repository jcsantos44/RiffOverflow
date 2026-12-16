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


def ui(plugin):
    u=c.WinDLL('user32')
    u.CreateWindowExW.restype=P
    w=u.CreateWindowExW(0,'STATIC','',0,0,0,1000,900,None,None,None,None)
    assert w
    try:
        for i in range(3):
            box=P()
            plugin.call(13,ptr=c.byref(box))
            assert box.value
            plugin.call(14,ptr=w)
            assert u.GetWindow(P(w),5)
            plugin.call(15)
    finally:
        u.DestroyWindow(P(w))


def exercise(name):
    with Plugin(BIN/(name+'.dll')) as plugin:
        assert all(0<=value<=1 for value in plugin.defaults.values())
        for sr in [44100,48000,96000]:
            x=fixture(sr)[:,:sr//4]
            silent=plugin.render(np.zeros_like(x),sr)
            assert np.max(abs(silent))<1e-4,(name,'silence',abs(silent).max())
            y=plugin.render(x,sr)
            assert .0001<np.max(abs(y))<2,(name,'peak',abs(y).max())
            other=plugin.render(x,sr,block=128)
            assert np.max(abs(y-other))<.0001,(name,'batch',np.max(abs(y-other)))
            if name in ('Atlas','Planar'):
                clean=plugin.render(x,sr,dict(Listen=.2))
                delta=plugin.render(x,sr,dict(Listen=.4))
                assert np.max(abs(y-clean-delta))<1e-5
                if name=='Atlas':
                    assert np.array_equal(y,plugin.render(x,sr,dict(Bus=1)))
                    active=plugin.render(x,sr,dict(Open=0,Voice=1,BassDef=1))
                    assert np.max(abs(active-y))>.001
            if name=='HiFiTube':
                fn=plugin.lib.HiFiTubeSolverFailures
                fn.argtypes=[P]
                assert fn(plugin.q)==0
        if plugin.e.flags&1:
            ui(plugin)
    print(name,'OK',flush=True)


def deployment():
    import stack
    with tempfile.TemporaryDirectory(prefix='Stack Overdrive ') as temp:
        apo=Path(temp)
        config=apo/'config/config.txt'
        config.parent.mkdir()
        original=b'\xef\xbb\xbf# synthetic\r\nPreamp: -5 dB'
        config.write_bytes(original)
        one,two=str(uuid.uuid4()),str(uuid.uuid4())
        first=load_profile('neutral')
        second=load_profile('h3')
        saved=stack.LOCAL
        stack.LOCAL=apo/'drafts'
        try:
            deploy(apo,one,first)
            assert config.read_bytes()==original
            def apply(guid,p=None):
                deploy(apo,guid,p,True,sandbox=True)
            apply(one,first)
            before=digest(config)
            apply(one,first)
            assert before==digest(config)
            apply(two,first)
            assert len(list(config.parent.glob('StackOverdrive/*/chain.txt')))==2
            from tools.meters import sources
            channels=sources(config.parent/'StackOverdrive')
            routes=[ch for ch in channels.values() if isinstance(ch,tuple) and ch[1]]
            assert len(routes)==len(set(routes))==2
            for plugin in ('Atlas','Ember'):
                assert len(list((config.parent/'StackOverdrive').rglob(plugin+'.dll')))==1
            from tools.controls import Chain, routes as editable
            from unittest.mock import patch
            a,b=editable(config.parent)
            def edit():
                return Chain(config.parent,a,stack.LOCAL)
            other=b.path.read_bytes()
            draft=edit()
            original_chain=draft.original
            draft.set('Studio','Snap',.88)
            draft.set('Ember','Drive',.29)
            draft.use_ember=True
            with patch('stack.editor_open',return_value=False):
                draft.commit()
                assert b.path.read_bytes()==other
                actual=edit()
                assert actual.enabled and actual.get('Studio','Snap')==.88
                assert actual.get('Ember','Drive')==.29
                assert actual.get('Studio','Bus')==draft.get('Studio','Bus')
                try:
                    draft.commit()
                except ValueError:
                    pass
                else:
                    raise AssertionError('stale draft applied')
                actual.commit(undo=True)
                assert a.path.read_bytes()==original_chain
            capture(apo,one,'roundtrip')
            snap=load_profile(str(stack.LOCAL/'roundtrip.json'))
            assert render_config(snap)[1]==render_config(first)[1]
            apply(one,second)
            apply(two)
            apply(one)
            assert config.read_bytes()==original
            apply(one,second)
            config.write_bytes(config.read_bytes().replace(b'Device: all',b'Device:   all'))
            try:
                apply(one)
            except ValueError:
                pass
            else:
                raise AssertionError('edited block removed')
            for bad in [dict(Drive=3),dict(Unknown=0),dict(Listen=.4),dict(Mix=float('nan'))]:
                p=load_profile('lab')
                p['chain'][0]['params']=bad
                try:
                    validate(p)
                except ValueError:
                    continue
                raise AssertionError(bad)
        finally:
            stack.LOCAL=saved


def library_checks():
    import csv
    from unittest.mock import patch
    from tools.library import FOLDER, catalogue, lookup, options, templates
    from tools import wizard
    from tools.guide import describe
    from stack import package_files

    cards=catalogue()
    ids=set()
    for key,card in cards.items():
        assert lookup(key)==card
        assert card['model'] and card['origin'] and card['notes']
        for name,info in card['profiles'].items():
            assert name not in ids and lookup(name)==card
            ids.add(name)
            assert info['path'] in ('wired','bluetooth','speakers') and info['purpose']
            assert (name,info['route']) in options(info['path'])
            profile=load_profile(name)
            render_config(profile)
            assert not any(s['enabled'] and s['plugin']=='Ember' for s in profile['chain'])
        for file in card['measurements']:
            path=FOLDER/file
            assert path.parent==FOLDER and path.suffix=='.csv'
            with path.open(encoding='utf8') as handle:
                rows=list(csv.DictReader(handle))
            assert rows and set(rows[0])=={'Hz','StereoMedian_dB','MedianSNR_dB',
                                         'StereoRange_dB','Reliable','Left_dB','Right_dB'}
            assert all(np.isfinite(float(v)) for row in rows for v in row.values())
            assert all(float(r['Reliable']) in (0,1) for r in rows)
            assert np.all(np.diff([float(r['Hz']) for r in rows])>0)
    assert set(templates())==ids|{'neutral','lab'}
    for route,kind in [('1','wired'),('2','bluetooth'),('3','speakers')]:
        for i,(slug,_) in enumerate(options(kind),2):
            with patch('builtins.input',side_effect=['device',route,'1',str(i)]), \
                 patch.object(wizard,'write_local') as store:
                wizard.interview('copy')
                store.assert_called_once_with(load_profile(slug),'copy')
    with patch('builtins.input',side_effect=['unknown','4','1','1']), \
         patch.object(wizard,'write_local') as store:
        wizard.interview('copy')
        store.assert_called_once_with(load_profile('neutral'),'copy')
    with patch('builtins.input',side_effect=['foo','4','1','8']), \
         patch.object(wizard,'write_local') as store:
        wizard.interview('test')
        stages=store.call_args.args[0]['chain']
        assert [s['plugin'] for s in stages]==['Atlas','Ember']
        assert stages[0]['params']['Mix']==0 and not stages[1]['enabled']
    catalog=package_files()
    for slug in templates():
        profile=load_profile(slug)
        report=describe(slug,profile,catalog)
        assert bool(report['reference'])==(slug in ids)
        if slug in ('neutral','h3','he400se-studio','h3-ember'):
            assert report['afterglow_panels']
            assert all(s['shared_binary'] for s in report['stages'])
            assert report['stages'][0]['contour_h3_percent']==(100 if slug.startswith('h3') else 0)
        if slug in ('he400se','lab'):
            assert report['afterglow_panels']
        if slug=='h3-ember':
            assert report['stages'][1]['drive_db']==42
        result=probe(profile)
        assert 0<result['peak']<1
    return len(ids)


def meter_checks():
    from tools.meters import LAYOUT, BANDS, decode
    from tools.scope import band_label, stripe, color, follow
    assert LAYOUT.size == 724
    def sample(seq=2, stamp=100, mode=0, gain=3.0):
        return LAYOUT.pack(seq,stamp,48000,mode,*([.25]*BANDS),*([gain]*BANDS),.75)
    f=decode(sample(),110)
    both={'H3':f,'HE':f._replace(levels=(.6,)*BANDS)}
    assert follow(both,None)=='HE'
    assert follow(both,'H3')=='H3'
    assert follow(both,'H3','HE')=='HE'
    assert follow({'HE':f},'H3','H3') is None
    assert follow({'HE':f,'H3':f._replace(levels=(0,)*BANDS)},'H3')=='HE'
    assert follow({},'HE') is None
    assert f.reduction==.75 and f.levels[-1]==.25 and f.gain[0]==3
    assert not decode(sample(seq=3),110)
    assert not decode(sample(),750)
    assert not decode(sample(mode=6),110)
    assert not decode(sample(gain=float('nan')),110)
    assert decode(sample(stamp=0xfffffffe),10)
    assert stripe(f)==color(3)*BANDS and color(-3)!=color(3)
    assert color(8)==color(6) and color(-7)==color(-6)
    assert band_label(0).startswith('<') and '20 kHz' in band_label(87)


def suite():
    meter_checks()
    subprocess.run([sys.executable,str(ROOT/"tests/studio_ui.py")],cwd=ROOT,check=True,timeout=90)
    subprocess.run([sys.executable,str(ROOT/"tests/panels.py")],cwd=ROOT,check=True,timeout=65)
    import io
    ids=set()
    for name in PLUGINS:
        with Plugin(BIN/(name+'.dll')) as plugin:
            assert plugin.e.uid not in ids
            ids.add(plugin.e.uid)
        subprocess.run([sys.executable,'-m','tools.check',name],cwd=ROOT,check=True,timeout=100)
    subprocess.run([sys.executable,str(ROOT/'tests/ember.py')],cwd=ROOT,check=True,timeout=100)
    with contextlib.redirect_stdout(io.StringIO()):
        deployment()
        count=library_checks()
    print(f'OK: {count} perfis de dispositivos, DSP, interfaces, captura e rollback.')


if __name__=='__main__':
    assert sys.argv[1] in PLUGINS
    exercise(sys.argv[1])
