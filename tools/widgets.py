"""Afterglow controls, keyboard editing and native VST panels."""
import math
import ctypes as ct
from PySide6.QtCore import Qt,Signal,QPointF,QRectF
from PySide6.QtGui import QPainter,QPen,QColor,QLinearGradient
from PySide6.QtWidgets import (QWidget,QHBoxLayout,QVBoxLayout,QLabel,QPushButton,
    QComboBox,QDoubleSpinBox,QAbstractSpinBox,QDialog,QScrollArea,QFrame)
from tools.graphs import MINT,AMBER,GRID,SUB,TEXT,font
from tools.parameters import choices
from tools.host import Plugin,P
from stack import BIN

STYLE="""
QWidget {background:#0c1019;color:#edf2fa;font:14px "Segoe UI";}
QFrame#rail {background:#111724;border-right:1px solid #283145;}
QFrame#panel {background:#131b29;border:1px solid #273247;border-radius:12px;}
QLabel {background:transparent;border:none;}
QToolTip {color:#fafafa;background:#2b354b;padding:6px;border:1px solid #4d5970;}
QPushButton,QComboBox {background:#202b40;border:1px solid #32405a;border-radius:7px;padding:7px 12px;font-weight:600;}
QPushButton:hover,QComboBox:hover {border-color:#748aaa;background:#2a3750;}
QPushButton:checked {background:#243c42;color:#60e8c5;border-color:#3f8a7a;}
QPushButton#accent {background:#53e5c1;color:#082a27;border:none;padding:9px 20px;}
QPushButton#accent:hover {background:#7ffbda;}
QPushButton:disabled,QPushButton#accent:disabled {color:#8190aa;background:#1c2536;border:none;}
QPushButton#flat {background:transparent;border-color:transparent;color:#a8bbd6;}
QPushButton#flat:hover {background:#26354c;color:white;}
QPushButton#stage {border:1px solid transparent;text-align:left;background:#151e2f;padding:12px;}
QPushButton#stage:checked {background:#22324a;border:1px solid #7089b5;}
QPushButton#stage:hover {background:#28364d;}
QComboBox::drop-down {border:none;width:0px;}
QComboBox {padding-right:10px;}
QComboBox QAbstractItemView,QMenu {background:#1a2233;border:1px solid #364561;padding:6px;selection-background-color:#344769;}
QMenu::item {padding:7px 14px;}
QMenu::item:selected {background:#344769;}
QDoubleSpinBox {background:#192336;border:1px solid #2b384e;border-radius:5px;padding:2px 5px;font:13px Consolas;}
QDoubleSpinBox:focus {border-color:#53e5c1;}
QScrollArea {border:0;background:transparent;}
QScrollBar:vertical {background:#121928;width:9px;}
QScrollBar::handle:vertical {background:#394663;border-radius:4px;min-height:28px;}
QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
QCheckBox {background:transparent;color:#c5d1e4;}
QCheckBox::indicator {border:1px solid #526682;border-radius:4px;width:15px;height:15px;}
QCheckBox::indicator:checked {background:#53e5c1;border:3px solid #2d7365;width:11px;height:11px;}
"""


def box(parent=None,vertical=False,gap=8,margin=0):
    layout=(QVBoxLayout if vertical else QHBoxLayout)(parent)
    layout.setContentsMargins(margin,margin,margin,margin)
    layout.setSpacing(gap)
    return layout


def panel():
    w=QFrame()
    w.setObjectName('panel')
    return w


def text(value,size=14,color=TEXT,bold=False,mono=False):
    w=QLabel(value)
    w.setTextFormat(Qt.PlainText)
    w.setStyleSheet(f'color:{color};font:{"600 " if bold else ""}{size}px {"Consolas" if mono else "Segoe UI"};')
    return w


def button(title,callback,style='',checked=None):
    b=QPushButton(title)
    b.setCursor(Qt.PointingHandCursor)
    b.setObjectName(style)
    if checked is not None:
        b.setCheckable(True)
        b.setChecked(checked)
    b.clicked.connect(lambda:callback())
    return b


def combo(items,current,callback):
    w=QComboBox()
    w.addItems([item+'   ▾' for item in items])
    w.setCurrentIndex(current)
    w.activated.connect(callback)
    return w


def clear(layout):
    while layout.count():
        item=layout.takeAt(0)
        if item.widget():
            item.widget().hide()
            item.widget().deleteLater()
        elif item.layout():
            clear(item.layout())


class Dial(QWidget):
    moved=Signal(float)

    def __init__(self,value,color,default):
        super().__init__()
        self.value,self.color,self.default=value,color,default
        self.setFixedSize(62,62)
        self.setCursor(Qt.SizeVerCursor)
        self.start=None

    def paintEvent(self,event):
        p=QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        for value,col,width in ((1,'#334259',4),(self.value,self.color,4)):
            pen=QPen(QColor(col),width,Qt.SolidLine,Qt.RoundCap)
            p.setPen(pen)
            p.drawArc(QRectF(5,5,52,52),-135*16,round(-270*16*value))
        grad=QLinearGradient(0,8,0,54)
        grad.setColorAt(0,QColor('#3b4a61'))
        grad.setColorAt(1,QColor('#171f2f'))
        p.setBrush(grad)
        p.setPen(QPen(QColor('#44536b'),1))
        p.drawEllipse(QPointF(31,31),20,20)
        angle=math.radians(135+270*self.value)
        p.setPen(QPen(QColor(self.color),3,Qt.SolidLine,Qt.RoundCap))
        p.drawLine(*[QPointF(31+r*math.cos(angle),31+r*math.sin(angle)) for r in (10,17)])
        p.end()

    def mousePressEvent(self,e):
        if e.button()==Qt.LeftButton:
            self.start=e.globalPosition().y(),self.value

    def mouseMoveEvent(self,e):
        if self.start and e.buttons()&Qt.LeftButton:
            y,base=self.start
            self.moved.emit(max(0,min(1,base+(y-e.globalPosition().y())/(1000 if e.modifiers()&Qt.ShiftModifier else 145))))

    def mouseReleaseEvent(self,e):
        self.start=None

    def mouseDoubleClickEvent(self,e):
        self.start=None
        self.moved.emit(self.default)


class Parameter(QFrame):
    def __init__(self,plugin,spec,value,default,color,change):
        super().__init__()
        key,title,lo,hi,unit,hint=spec
        self.setToolTip(hint+'  ·  Arraste na vertical, Shift para ajuste fino e clique duplo para restaurar.')
        self.setObjectName('panel')
        self.setMinimumHeight(86)
        row=box(self,gap=8,margin=9)
        info=box(vertical=True,gap=4)
        options=choices(plugin,key)
        if options:
            n=len(options)
            index=min(n-1,int(value*n)) if key=='Tube' else int(value*(n-1)+.5)
            pick=combo(options,index,lambda i:change(i/(n-1)))
            info.addWidget(text(title,13,TEXT,True))
            info.addWidget(pick)
        else:
            dial=Dial(value,color,default)
            row.addWidget(dial)
            spin=QDoubleSpinBox()
            spin.setButtonSymbols(QAbstractSpinBox.NoButtons)
            spin.setRange(lo,hi)
            spin.setDecimals(1 if hi>=100 else 2)
            spin.setSingleStep(1 if hi>=100 else .1)
            spin.setKeyboardTracking(False)
            spin.setSuffix(' '+unit)
            spin.setMinimumWidth(90)
            logarithmic=key=='Center' or (plugin=='HiFiTube' and key=='Recover')
            def show(v):
                dial.value=v
                dial.update()
                spin.blockSignals(True)
                spin.setValue(lo*(hi/lo)**v if logarithmic else lo+(hi-lo)*v)
                spin.blockSignals(False)
            def update(v):
                v=round(max(0,min(1,v)),6)
                show(v)
                change(v)
            show(value)
            spin.valueChanged.connect(lambda v:update(math.log(v/lo,hi/lo) if logarithmic else (v-lo)/(hi-lo)))
            dial.moved.connect(update)
            info.addWidget(text(title,13,TEXT,True))
            info.addWidget(spin)
        row.addLayout(info,1)


class Native(QDialog):
    def __init__(self,parent,item):
        super().__init__(parent)
        self.setWindowTitle('Afterglow   /   '+item['plugin'])
        layout=box(self,True,8,12)
        self.plugin=None
        try:
            self.plugin=p=Plugin(BIN/(item['plugin']+'.dll'))
            for i,key in enumerate(p.names):
                p.e.set(p.q,i,item['params'][key])
            rect=P()
            p.call(13,ptr=ct.byref(rect))
            if not rect.value:
                raise ValueError('Dimensões do painel indisponíveis.')
            _,_,h,w=ct.cast(rect,ct.POINTER(ct.c_short*4)).contents
            self.host=QWidget()
            self.host.setStyleSheet('background:#efefef;')
            self.host.setFixedSize(w,h)
            scroll=QScrollArea()
            scroll.setWidget(self.host)
            layout.addWidget(scroll)
            foot=box()
            foot.addWidget(text('Os ajustes voltam ao rascunho.',13,SUB))
            foot.addStretch()
            foot.addWidget(button('Cancelar',self.reject))
            foot.addWidget(button('Usar ajustes',self.accept,'accent'))
            layout.addLayout(foot)
            self.resize(w+52,min(h+96,parent.screen().availableGeometry().height()-50))
            if not p.call(14,ptr=P(int(self.host.winId()))):
                raise ValueError('O painel não abriu.')
        except Exception:
            self.release()
            raise

    def release(self):
        if self.plugin:
            self.plugin.call(15)
            self.plugin.call(1)
            self.plugin=None
        self.deleteLater()

    def values(self):
        p=self.plugin
        return {k:round(p.e.get(p.q,i),7) for i,k in enumerate(p.names) if k!='Bus'}

