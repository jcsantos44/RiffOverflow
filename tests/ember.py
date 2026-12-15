import ctypes as c,numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=root/('bin' if (root/'bin').is_dir() else 'build')
P,I,F,H=c.c_void_p,c.c_int,c.c_float,c.c_ssize_t
D=c.CFUNCTYPE(H,P,I,I,H,P,F)
S=c.CFUNCTYPE(None,P,I,F)
R=c.CFUNCTYPE(None,P,P,P,I)
class E(c.Structure):
 _fields_=[('magic',I),('d',D),('r',P),('s',S),('g',P),('n',I),('num',I),('ni',I),('no',I),('fl',I),('a',P),('b',P),('delay',I),('rq',I),('oq',I),('io',F),('obj',P),('user',P),('uid',I),('v',I),('run',R)]
def plug(name):
 lib=c.CDLL(str(p/(name+'.dll')))
 fn=lib.VSTPluginMain;fn.restype=P
 ptr=fn(None);e=E.from_address(ptr);e.lib=lib
 return e,ptr
par={}
obj=plug('Ember')
e,q=obj
get=c.CFUNCTYPE(F,P,I)(e.g)
names=[]
for i in range(e.num):
 buf=c.create_string_buffer(12);e.d(q,8,i,0,buf,0);names.append(buf.value.decode())
def read():return dict(zip(names,[get(q,i) for i in range(e.num)]))
par=read();assert e.num==17 and e.delay==48

def run(plugin,x,sr=44100,**opts):
 e,q=plugin
 e.d(q,10,0,0,None,sr)
 params={**par,**opts}
 for i in range(e.num):
  b=c.create_string_buffer(10);e.d(q,8,i,0,b,0)
  k=b.value.decode()
  e.s(q,i,params.get(k,.75))
 u=np.array([np.r_[x,np.zeros(e.delay)]]*2,dtype='f')
 y=np.empty_like(u)
 for j in range(0,u.shape[1],511):
  def buf(v):return (P*2)(*[row.ctypes.data+4*j for row in v])
  e.run(q,buf(u),buf(y),min(511,u.shape[1]-j))
 assert np.isfinite(y).all() and abs(y).max()<.941
 return y[0,e.delay:]
def db(x):return 10*np.log10(np.mean(x*x)+1e-22)

u=c.WinDLL('user32');u.CreateWindowExW.restype=P
w=u.CreateWindowExW(0,'STATIC','',0,0,0,880,734,None,None,None,None)
u.GetWindow.restype=P;u.GetDlgItem.restype=P
assert w and e.d(q,14,0,0,w,0)
child=u.GetWindow(P(w),5);combo=u.GetDlgItem(P(child),104)
assert combo
print('combos',u.SendMessageW(P(combo),326,0,0))
for j in range(9):
 u.SendMessageW(P(combo),334,j,0);u.SendMessageW(P(child),273,104+65536,P(combo))
 chart=u.GetDlgItem(P(child),120);assert chart
 u.SendMessageW(P(chart),15,0,0)
 knobs=read()
 x=10**(-18/20)*np.sin(np.arange(24000)*np.pi/24)
 y=run(obj,x,48000,**knobs)
 spec=np.abs(np.fft.rfft(y[-4800:]))[100::100]
 print(j,'H2-H7',np.round(20*np.log10(1e-10+spec[1:7]/spec[0]),1),'THD',round(100*np.linalg.norm(spec[1:])/spec[0],2),'gain',round(db(y[-4800:])-db(x),2))
 if j==1:assert max(spec[2:12:2])/spec[0]<.0001
 if j==2:assert max(spec[1:12:2])/spec[0]<.0001
 if j==8: assert abs(y-x).max()<1e-6

for j in [102,102,103,101]:
 u.SendMessageW(P(child),273,j,0);print('mode',read()['Listen'])
for j in range(10):
 e.d(q,15,0,0,None,0);assert e.d(q,14,0,0,w,0)
e.d(q,15,0,0,None,0);u.DestroyWindow(P(w))
for rate in [44100,48000,96000,192000]:
 x=np.random.default_rng(123).normal(size=20000)*.075
 a,b,d,f,g=[run(obj,x,rate,Listen=i*.25) for i in range(5)]
 print(rate,abs(b-x).max(),abs(a-b-d).max(),abs(d-f-g).max())
 assert max(abs(b-x).max(),abs(a-b-d).max(),abs(d-f-g).max())<1e-6
 run(obj,x*10,rate,**{k:1 for k in names if k!='Listen'})
for rate in [44100,48000,96000]:
 t=np.arange(rate)/rate
 x=np.sin(2*np.pi*997*t)*.2
 z=run(obj,x,rate)
 print('DC',z[rate//2:].mean())
 assert np.max(abs(run(obj,x,rate,Mix=0)-x))<1e-6
e.d(q,1,0,0,None,0)