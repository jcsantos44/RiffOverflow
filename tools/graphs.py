"""Afterglow vector displays. Painting only runs on the Qt thread."""
from collections import deque
import math
import numpy as np
from PySide6.QtCore import Qt,QPointF,QRectF
from PySide6.QtGui import QColor,QFont,QPainter,QPen,QPainterPath,QLinearGradient,QImage
from PySide6.QtWidgets import QWidget
from tools.meters import band_label
from tools.analyzer import level

MINT='#53e5c1'
AMBER='#ffad6d'
BLUE='#859fff'
TEXT='#eef3fa'
SUB='#a4b2c8'
DARK='#101520'
GRID='#263044'
C=QColor
A=Qt.AlignmentFlag


def font(px,bold=False,mono=False):
    f=QFont('Consolas' if mono else 'Segoe UI')
    f.setPixelSize(px)
    if bold:
        f.setWeight(QFont.Weight.DemiBold)
    return f


def label(p,x,y,w,h,s,color=SUB,size=12,align=A.AlignLeft,mono=False,bold=False):
    p.setFont(font(size,bold,mono))
    p.setPen(C(color))
    p.drawText(QRectF(x,y,w,h),align|A.AlignVCenter,str(s))


def line(p,x,y,x2,y2,color=GRID,width=1):
    p.setPen(QPen(C(color),width))
    p.drawLine(QPointF(x,y),QPointF(x2,y2))


def trace(p,x,y,w,h,points,color,fill=False):
    path=QPainterPath()
    for i,v in enumerate(points):
        xy=QPointF(x+w*i/(len(points)-1),y+h*(1-float(v)))
        if i: path.lineTo(xy)
        else: path.moveTo(xy)
    p.setPen(QPen(C(color),1.9))
    p.drawPath(path)
    if fill:
        path.lineTo(x+w,y+h)
        path.lineTo(x,y+h)
        gradient=QLinearGradient(0,y,0,y+h)
        gradient.setColorAt(0,C(color).lighter(102))
        gradient.setColorAt(1,C('transparent'))
        p.setOpacity(.32)
        p.fillPath(path,gradient)
        p.setOpacity(1)


class Mark(QWidget):
    def __init__(self,color=MINT,kind=0):
        super().__init__()
        self.color,self.kind=color,kind
        self.setFixedSize(36,36)

    def paintEvent(self,event):
        p=QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        if self.kind==0:
            for j,height in enumerate((10,20,32,18,25,12)):
                line(p,4+j*5,18-height/2,4+j*5,18+height/2,self.color,3)
        elif self.kind==1:
            trace(p,2,4,32,28,[.45,.52,.45,1,.04,.68,.4,.58,.45,.52,.5],self.color)
        else:
            for phase,shade in ((0,self.color),(1.45,'#a57863')):
                trace(p,2,5,31,26,[.5+.34*math.sin(phase+i*.16) for i in range(40)],shade)
        p.end()


class Graph(QWidget):
    def __init__(self):
        super().__init__()
        self.setMinimumHeight(185)
        self.setMaximumHeight(330)
        self.setMouseTracking(True)
        self.mode='Onda'
        self.data=None
        self.frames=deque(maxlen=100)
        self.cursor=None
        self.frozen=False

    def leaveEvent(self,e):
        self.cursor=None
        self.update()

    def mouseMoveEvent(self,e):
        self.cursor=e.position()
        self.update()

    def paintEvent(self,event):
        p=QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        p.fillRect(self.rect(),C(DARK))
        w,h=self.width(),self.height()
        try:
            if self.mode=='Ao vivo':
                self.live(p,w,h)
            elif self.data is None:
                label(p,0,0,w,h,'Processando o sinal de teste…',SUB,14,A.AlignCenter)
            elif self.mode=='Harmônicos':
                self.tone(p,w,h)
            else:
                self.plot(p,w,h)
        finally:
            p.end()

    def tone(self,p,w,h):
        d=self.data
        split=round(w*.37)
        t,b=40,h-30
        label(p,18,4,split,24,'FORMA DE ONDA',SUB,11,bold=True)
        label(p,split+22,4,185,24,'HARMÔNICOS  /  dB REL. H1',SUB,11,bold=True)
        label(p,w-180,4,74,24,'●  Pares',MINT,12)
        label(p,w-98,4,88,24,'●  Ímpares',AMBER,12)
        line(p,split,10,split,h-9)
        for j in range(5):
            y=t+(b-t)*j/4
            line(p,20,y,split-19,y)
            line(p,split+56,y,w-18,y)
            label(p,split+6,y-10,41,20,-j*24,SUB,11,A.AlignRight,True)
        for j in range(9):
            x=20+(split-39)*j/8
            line(p,x,t,x,b)
        scale=max(.001,np.max(abs(d['x'])),np.max(abs(d['y'])))
        for k,col in (('x',BLUE),('y',AMBER)):
            trace(p,20,t,split-39,b-t,.5+.46*d[k]/scale,col)
        label(p,20,b+4,95,22,'●  Entrada',BLUE)
        label(p,110,b+4,100,22,'●  Saída',AMBER)
        step=(w-split-76)/11
        for i,v in enumerate(d['harmonics'][1:]):
            x=split+58+(i+.5)*step
            y=b-(b-t)*min(1,max(0,1+v/96))
            col=AMBER if i%2 else MINT
            grad=QLinearGradient(0,y,0,b)
            grad.setColorAt(0,C(col))
            grad.setColorAt(1,C(col).darker(250))
            p.fillRect(QRectF(x-step*.30,y,step*.6,b-y),grad)
            label(p,x-22,b+4,44,20,f'H{i+2}',col,12,A.AlignCenter,True)
            label(p,x-24,max(20,y-21),48,18,f'{v:.1f}' if v>=-96 else '·',TEXT,11,A.AlignCenter,True)

    def plot(self,p,w,h):
        x,y,r,b=52,18,w-20,h-30
        d=self.data
        spec=self.mode=='Espectro'
        scale=max(.01,float(np.max(abs(d['x']))),float(np.max(abs(d['y']))))
        for i in range(5):
            at=y+(b-y)*i/4
            line(p,x,at,r,at)
            label(p,0,at-10,x-9,20,str(-24*i) if spec else [f'+{scale:.2f}','','0','',f'−{scale:.2f}'][i],SUB,11,A.AlignRight,True)
        for i,tick in enumerate(['20 Hz','63','200','632','2k','6.3k','20k'] if spec else ['0','67','133','200','267','333','400 ms']):
            xx=x+(r-x)*i/6
            line(p,xx,y,xx,b)
            label(p,xx-28,b+4,56,21,tick,SUB,11,A.AlignCenter,True)
        for key,col in (('before',BLUE),('after',MINT)) if spec else (('x',BLUE),('y',MINT)):
            if spec:
                trace(p,x,y,r-x,b-y,np.clip(1+d[key]/96,0,1),col,True)
            else:
                v=d[key]/scale
                n=max(1,int(r-x))
                pos=np.arange(n)*len(v)//n
                hi=np.maximum.reduceat(v,pos)
                lo=np.minimum.reduceat(v,pos)
                for i in range(n):
                    line(p,x+i,(b+y)/2-hi[i]*(b-y)*.49,x+i,(b+y)/2-lo[i]*(b-y)*.49,col,1.2)
        if self.cursor and x<=self.cursor.x()<=r:
            xx=self.cursor.x()
            f=(xx-x)/(r-x)
            line(p,xx,y,xx,b,TEXT)
            i=min(159,int(f*160))
            text=(f'{20*1000**f:.0f} Hz    {d["after"][i]:.1f} dBFS' if spec else
                  f'{400*f:.1f} ms    {d["y"][int(f*(len(d["y"])-1))]:+.3f}')
            self.tip(p,xx,text,w)

    def tip(self,p,x,text,w):
        x=max(3,min(x+8,w-245))
        p.fillRect(QRectF(x,5,238,26),C('#35405b'))
        label(p,x+6,5,226,26,text,TEXT,12,A.AlignCenter,True)

    def live(self,p,w,h):
        if not self.frames:
            label(p,0,0,w,h,'Sem sinal nesta saída. Confira a reprodução ou use um teste offline.',SUB,14,A.AlignCenter)
            return
        x,r=52,w-22
        y,b=18,int(h*.53)
        hist=b+27
        row=0
        if self.cursor and self.frozen:
            row=min(len(self.frames)-1,max(0,int((self.cursor.y()-hist)*100/(h-hist-6))))
        f=self.frames[row]
        step=(r-x)/88
        for i in range(3):
            at=y+(b-y)*i/2
            line(p,x,at,r,at)
            label(p,0,at-10,x-9,20,['+12','0 dB','−12'][i],SUB,11,A.AlignRight,True)
        for i,(v,g) in enumerate(zip(level(f.levels),f.gain)):
            a=x+i*step
            height=(b-y)*max(0,min(1,1+v/84))
            p.fillRect(QRectF(a,b-height,step-1,height),C('#30456b'))
            gain=max(-12,min(12,g))*(b-y)/24
            p.fillRect(QRectF(a,(b+y)/2-max(0,gain),step-1,abs(gain)),C(MINT if g>0 else AMBER))
        for hz in (20,50,100,200,500,1000,2000,5000,10000,20000):
            a=x+(r-x)*math.log(hz/20,1000)
            label(p,a-19,b+3,38,20,str(hz) if hz<1000 else f'{hz//1000}k',SUB,11,A.AlignCenter,True)
        rgb=np.zeros((100,88,3),dtype=np.uint8)
        values=np.array([s.gain for s in self.frames])
        rgb[:len(values)]=np.where(values[:,:,None]>0,[83,229,193],[255,173,109])*np.clip(abs(values[:,:,None])/6,0,1)**.6
        image=QImage(rgb.data,88,100,264,QImage.Format_RGB888)
        p.drawImage(QRectF(x,hist,r-x,h-hist-6),image)
        if self.cursor and x<=self.cursor.x()<=r:
            i=min(87,int((self.cursor.x()-x)/step))
            line(p,self.cursor.x(),y,self.cursor.x(),h-6,TEXT)
            if self.frozen:
                yy=hist+row*(h-hist-6)/100
                line(p,x,yy,r,yy,TEXT)
            self.tip(p,self.cursor.x(),f'{band_label(i)}   {f.gain[i]:+.2f} dB',w)

