"""Minimal isolated VST2 x64 host for this repository's binaries only."""
import ctypes as c
import hashlib

P,I,F,H=c.c_void_p,c.c_int,c.c_float,c.c_ssize_t
D=c.CFUNCTYPE(H,P,I,I,H,P,F)
S=c.CFUNCTYPE(None,P,I,F)
G=c.CFUNCTYPE(F,P,I)
R=c.CFUNCTYPE(None,P,P,P,I)

class Effect(c.Structure):
    _fields_=[('magic',I),('d',D),('r',P),('set',S),('get',G),('n',I),('num',I),
              ('ni',I),('no',I),('flags',I),('a',P),('b',P),('delay',I),('rq',I),
              ('oq',I),('io',F),('obj',P),('user',P),('uid',I),('v',I),('run',R)]


class Plugin:
    def __init__(self,path):
        self.lib=c.CDLL(str(path.resolve()))
        main=self.lib.VSTPluginMain
        main.restype=P
        self.q=main(None)
        if not self.q:
            raise RuntimeError(path)
        self.e=e=Effect.from_address(self.q)
        assert e.magic==0x56737450 and e.ni==e.no==2 and e.flags&16 and e.run
        self.call(0)
        self.names=[self.label(8,i) for i in range(e.num)]
        assert len(set(self.names))==e.num and all(self.names),self.names
        self.defaults={k:round(e.get(self.q,i),7) for i,k in enumerate(self.names)}

    def label(self,op,i=0):
        buf=c.create_string_buffer(128)
        self.call(op,i,ptr=buf)
        return buf.value.decode('ascii')

    def call(self,op,index=0,value=0,ptr=None,opt=0):
        return self.e.d(self.q,op,index,value,ptr,opt)

    def __enter__(self):
        return self

    def __exit__(self,*exc):
        self.call(1)

    def render(self,x,rate=44100,params=None,block=511):
        import numpy as np
        values={**self.defaults,**(params or {})}
        assert values.keys()==self.defaults.keys()
        for i,k in enumerate(self.names):
            self.e.set(self.q,i,values[k])
        self.call(10,opt=rate)
        self.call(11,value=block)
        self.call(12,value=1)
        assert x.ndim==2 and x.shape[0]==2
        u=np.ascontiguousarray(np.pad(x,((0,0),(0,self.e.delay))),dtype='f')
        y=np.full_like(u,np.nan)
        for j in range(0,u.shape[1],block):
            def buf(v):
                return (P*2)(*[row.ctypes.data+4*j for row in v])
            self.e.run(self.q,buf(u),buf(y),min(block,u.shape[1]-j))
        out=y[:,self.e.delay:]
        self.call(12,value=0)
        assert np.isfinite(y).all()
        return out


def inspect(path):
    with Plugin(path) as p:
        return dict(id=f'{p.e.uid:08x}',name=p.label(45),version=p.e.v,params=p.defaults,
                    sha256=hashlib.sha256(path.read_bytes()).hexdigest())
