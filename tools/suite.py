"""Afterglow desktop suite. No recording or playback in the analysis path."""
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy

from PySide6.QtCore import Qt,QTimer
from PySide6.QtWidgets import (QApplication,QWidget,QFrame,QMenu,QMessageBox,QInputDialog,
                               QGridLayout,QScrollArea,QCheckBox,QDialog)

import stack
from tools.analyzer import analyze
from tools.controls import routes
from tools.graphs import Graph,Mark,MINT,AMBER,BLUE,SUB,TEXT
from tools.meters import Reader,sources,follow,POOL
from tools.parameters import groups,choices
from tools.rack import Rack,TITLES,TUBES
from tools.widgets import STYLE,Native,Parameter,box,button,combo,text,panel,clear


def scroll_area():
    scroll=QScrollArea()
    scroll.setWidgetResizable(True)
    scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
    scroll.setStyleSheet('QScrollArea, QScrollArea > QWidget > QWidget {background:transparent;}')
    inner=QWidget()
    scroll.setWidget(inner)
    return scroll,inner


class Suite(QWidget):
    def __init__(self,apo=stack.APO,local=stack.LOCAL,demo=False):
        super().__init__()
        self.setWindowTitle('Afterglow   /   RiffOverflow')
        self.setStyleSheet(STYLE)
        area=self.screen().availableGeometry()
        self.resize(min(1310,area.width()-40),min(860,area.height()-60))
        self.setMinimumSize(998,680)
        self.catalog=stack.package_files()
        self.config=apo/'config'
        self.local=local
        self.demo=demo
        self.routes=[] if demo or not (self.config/'config.txt').exists() else routes(self.config,True)
        self.channels={} if demo else sources(self.config/'StackOverdrive')
        self.readers={}
        self.frames={}
        self.auto_follow=bool(self.routes)
        self.pool=ThreadPoolExecutor(max_workers=1)
        self.job=None
        self.sequence=0
        self.pending=None
        self.rack=None
        self.graph=Graph()
        self.tab=0
        self.whole=False
        self.columns=5
        self.refresh_timer=QTimer(self)
        self.refresh_timer.setSingleShot(True)
        self.refresh_timer.timeout.connect(self.schedule)
        self.apply_timer=QTimer(self)
        self.apply_timer.setSingleShot(True)
        self.apply_timer.timeout.connect(self.auto_apply)
        self.layout_ui()
        self.read_meters()
        active=follow(self.frames,None)
        route=next((r for r in self.routes if r.source==active),self.routes[0] if self.routes else None)
        self.load(route)
        if demo:
            self.select(6)
        self.timer=QTimer(self)
        self.timer.timeout.connect(self.tick)
        self.timer.start(65)

    def layout_ui(self):
        outer=box(self,gap=0)
        rail=QFrame()
        rail.setObjectName('rail')
        rail.setFixedWidth(258)
        outer.addWidget(rail)
        sidebar=box(rail,True,9,17)
        brand=box()
        logo=Mark()
        brand.addWidget(logo)
        brand.addWidget(text('Afterglow',25,TEXT,True))
        brand.addStretch()
        sidebar.addLayout(brand)
        sidebar.addWidget(text('R I F F O V E R F L O W',11,SUB,True))
        sidebar.addSpacing(9)
        sidebar.addWidget(text('SAÍDA',11,SUB,True))
        self.output=button('',self.outputs)
        sidebar.addWidget(self.output)
        self.follow=QCheckBox('Acompanhar reprodução')
        self.follow.setChecked(self.auto_follow)
        self.follow.setEnabled(bool(self.routes))
        self.follow.toggled.connect(self.follow_changed)
        sidebar.addWidget(self.follow)
        sidebar.addSpacing(10)
        row=box()
        self.count=text('',11,SUB,True)
        row.addWidget(self.count)
        row.addStretch()
        row.addWidget(button('+  Filtro',self.add_menu))
        sidebar.addLayout(row)
        scroll,inner=scroll_area()
        self.chain_view=box(inner,True,4)
        sidebar.addWidget(scroll,1)
        move=box()
        for title,fn in [('↑',lambda:self.move_stage(-1)),('↓',lambda:self.move_stage(1)),('Remover',self.remove)]:
            move.addWidget(button(title,fn))
        sidebar.addLayout(move)
        compare=box()
        compare.addWidget(button('Original',lambda:self.compare(True)))
        compare.addWidget(button('Processado',lambda:self.compare(False)))
        sidebar.addLayout(compare)
        sidebar.addWidget(button('Presets e perfis   ▾',self.presets))
        body=box(vertical=True,gap=13,margin=22)
        outer.addLayout(body,1)
        self.header=box()
        body.addLayout(self.header)
        graph_panel=panel()
        display=box(graph_panel,True,8,12)
        self.graph_bar=box()
        display.addLayout(self.graph_bar)
        display.addWidget(self.graph,1)
        self.info=text('',13,SUB,False,True)
        display.addWidget(self.info)
        body.addWidget(graph_panel,5)
        self.tabs=box()
        body.addLayout(self.tabs)
        self.scroll,self.inner=scroll_area()
        self.grid=QGridLayout(self.inner)
        self.grid.setAlignment(Qt.AlignTop)
        self.grid.setSpacing(9)
        self.grid.setContentsMargins(0,0,0,0)
        body.addWidget(self.scroll,4)
        self.note=text('',13,SUB)
        self.note.setWordWrap(True)
        body.addWidget(self.note)
        foot=box()
        self.auto=QCheckBox('Aplicar ao soltar')
        self.auto.toggled.connect(self.auto_changed)
        foot.addWidget(self.auto)
        foot.addStretch()
        self.back=button('Desfazer',lambda:self.apply(True))
        self.reload=button('Recarregar',self.reload_route,'flat')
        self.save=button('Salvar preset',self.save_preset)
        self.send=button('Aplicar no APO',self.apply,'accent')
        for w in (self.reload,self.back,self.save,self.send):
            foot.addWidget(w)
        body.addLayout(foot)

    def warning(self,exc):
        self.auto.setChecked(False)
        QMessageBox.warning(self,'Afterglow',str(exc))

    def ask(self,msg):
        return QMessageBox.question(self,'Afterglow',msg,QMessageBox.Yes|QMessageBox.No,QMessageBox.No)==QMessageBox.Yes

    def menu(self,items):
        self.apply_timer.stop()
        m=QMenu(self)
        for title,fn in items:
            if fn is None:
                m.addSection(title)
            else:
                m.addAction(title,fn)
        m.exec(self.cursor().pos())
        m.deleteLater()

    def discard(self):
        return not self.rack or not self.rack.dirty or self.ask('Descartar as alterações pendentes desta saída?')

    def load(self,route):
        try:
            self.rack=Rack(self.config,route,self.catalog,self.local)
        except (ValueError,OSError) as exc:
            self.warning(exc)
            if self.rack:
                return
            self.rack=Rack(self.config,None,self.catalog,self.local)
        self.auto.setChecked(False)
        if not self.rack.route:
            self.follow.setChecked(False)
        self.output.setText(((route.name if self.rack.route else 'Laboratório')[:24])+'   ▾')
        self.whole=False
        self.select(0)

    def switch(self,route):
        if self.discard():
            self.follow.setChecked(False)
            self.load(route)

    def reload_route(self):
        if self.discard():
            self.update_routes()
            current=self.rack.route
            self.load(next((r for r in self.routes if current and r.path==current.path),None))

    def outputs(self):
        self.update_routes()
        self.menu([(r.name,lambda checked=False,r=r:self.switch(r)) for r in self.routes]+[
            ('Teste sem gravação',None),('Laboratório · 10 filtros',lambda:self.switch(None))])

    def update_routes(self):
        if not self.demo and (self.config/'config.txt').is_file():
            self.routes=routes(self.config,True)
            self.channels=sources(self.config/'StackOverdrive')
            self.follow.setEnabled(bool(self.routes))
            for key in list(self.readers):
                if self.channels.get(key)!=self.readers[key].channel:
                    self.readers.pop(key).close()

    def follow_changed(self,value):
        self.auto_follow=value
        if value:
            self.auto.setChecked(False)

    @property
    def item(self):
        return self.rack.stages[self.index]

    @property
    def name(self):
        return self.item['plugin']

    def meter_key(self):
        if self.rack.route and self.name in ('Atlas','Planar'):
            if self.name=='Atlas' and 'Bus' in self.item['params']:
                bus=round(self.item['params']['Bus']*255)
                if not bus:
                    return None
                return next((k for k,v in self.channels.items() if v==(POOL,bus)),None)
            return next((k for k,v in self.channels.items() if isinstance(v,str) and
                         'Planar' in v and v.endswith(self.rack.route.path.parent.name)),None)

    def read_meters(self):
        self.frames={}
        for name,ch in self.channels.items():
            if name not in self.readers:
                self.readers[name]=Reader(name,ch)
            f=self.readers[name].read()
            if f:
                self.frames[name]=f

    def tick(self):
        if self.job and self.job.done():
            task,self.job=self.job,None
            if self.running==self.sequence:
                try:
                    self.graph.data=task.result()
                    d=self.graph.data
                    legend='' if self.graph.mode=='Harmônicos' else 'Entrada azul · Saída verde     '
                    self.info.setText(legend+f'Pico  {d["peak"]:.1f} dBFS      Δ RMS  {d["change"]:+.1f} dB      Atraso  {d["delay"]:.2f} ms      48 kHz')
                    self.graph.update()
                except Exception as exc:
                    self.info.setText(str(exc))
        if not self.job and self.pending:
            self.running,stages,tone=self.pending
            self.pending=None
            self.job=self.pool.submit(analyze,stages,tone)
        self.read_meters()
        if (self.auto_follow and not self.rack.dirty and not self.graph.frozen and
                not QApplication.activeModalWidget() and not QApplication.activePopupWidget()):
            current=self.rack.route.source if self.rack.route else None
            name=follow(self.frames,current)
            if name and name!=current:
                other=next((r for r in self.routes if r.source==name),None)
                if other:
                    self.load(other)
        if self.graph.mode=='Ao vivo' and not self.graph.frozen:
            f=self.frames.get(self.meter_key())
            history=self.graph.frames
            if f:
                if history and (history[0].mode,history[0].rate)!=(f.mode,f.rate):
                    history.clear()
                if not history or history[0].stamp!=f.stamp:
                    history.appendleft(f)
                self.info.setText(f'{f.rate/1000:g} kHz     Reforço  {max(f.gain):+.1f} dB     Corte  {min(f.gain):+.1f} dB     Limite  {abs(f.reduction):.1f} dB')
            else:
                history.clear()
                self.info.setText('Aguardando o APO')
            self.graph.update()

    def schedule(self):
        if self.graph.mode!='Ao vivo':
            stages=self.rack.stages if self.whole else [dict(self.item,enabled=True)]
            self.pending=(self.sequence,deepcopy(stages),self.graph.mode=='Harmônicos')

    def analyze_later(self):
        self.sequence+=1
        self.pending=None
        self.refresh_timer.start(125)

    def graph_mode(self,mode):
        self.graph.mode=mode
        self.graph.data=None
        self.graph.frames.clear()
        self.graph.frozen=False
        self.info.setText('Analisando…')
        self.graph.update()
        self.graph_header()
        self.analyze_later()

    def graph_header(self):
        row=self.graph_bar
        clear(row)
        modes=['Onda','Espectro','Harmônicos']
        if self.meter_key():
            modes.insert(0,'Ao vivo')
        for title in modes:
            row.addWidget(button(title,lambda title=title:self.graph_mode(title),'',self.graph.mode==title))
        row.addStretch()
        if self.graph.mode=='Ao vivo':
            row.addWidget(text('●  APO',12,MINT,True))
            row.addWidget(button('Retomar' if self.graph.frozen else 'Congelar',self.freeze))
        else:
            tone=self.graph.mode=='Harmônicos'
            row.addWidget(text('TESTE   /   1 kHz' if tone else 'TESTE   /   PULSOS',11,SUB,True))
            row.addWidget(combo(['Solo · ligado','Cadeia'],int(self.whole),self.set_whole))

    def freeze(self):
        self.graph.frozen=not self.graph.frozen
        self.graph_header()

    def set_whole(self,i):
        self.whole=bool(i)
        self.analyze_later()

    def chain_list(self):
        clear(self.chain_view)
        self.count.setText('CADEIA   /   '+str(len(self.rack.stages)).zfill(2))
        for i,s in enumerate(self.rack.stages):
            name=s['plugin']
            on=s['enabled']
            tone=name in TUBES
            col=(AMBER if tone else MINT) if on else '#657592'
            b=button('',lambda i=i:self.select(i),'stage',i==self.index)
            b.setFixedHeight(42)
            b.setToolTip(TITLES[name])
            row=box(b,gap=8,margin=6)
            row.addWidget(text(f'{i+1:02}',11,SUB,False,True))
            row.addWidget(Mark(col,2 if tone else 1))
            row.addWidget(text(name,14,TEXT if on else SUB,True))
            row.addStretch()
            row.addWidget(text('●' if on else '○',14,col))
            for child in b.findChildren(QWidget):
                child.setAttribute(Qt.WA_TransparentForMouseEvents)
            self.chain_view.addWidget(b)
        self.chain_view.addStretch()

    def select(self,i):
        self.index=i
        self.tab=0
        self.chain_list()
        self.title()
        self.controls()
        mode='Harmônicos' if self.name in TUBES else 'Onda'
        self.graph_mode('Ao vivo' if self.meter_key() else mode)
        self.status()

    def title(self):
        row=self.header
        clear(row)
        info=box(vertical=True,gap=2)
        info.addWidget(text(self.name,29,TEXT,True))
        info.addWidget(text(TITLES[self.name],13,SUB))
        row.addLayout(info,1)
        row.addWidget(button('Padrão',self.reset,'flat'))
        row.addWidget(button('Painel VST',self.native))
        on=self.item['enabled']
        row.addWidget(button('●  Ativo' if on else '○  Desligado',self.toggle,'',on))

    def controls(self):
        clear(self.tabs)
        pages=groups(self.name)
        for i,name in enumerate(pages):
            self.tabs.addWidget(button(name,lambda i=i:self.goto(i),'',self.tab==i))
        self.tabs.addStretch()
        if 'Listen' in self.item['params']:
            modes=choices(self.name,'Listen')
            idx=round(self.item['params']['Listen']*(len(modes)-1))
            self.tabs.addWidget(text('Ouvir',12,SUB))
            self.tabs.addWidget(combo(modes,idx,lambda i:self.set_value('Listen',i/(len(modes)-1))))
        self.parameters()

    def parameters(self):
        clear(self.grid)
        self.columns=5 if self.width()>=1290 else 4 if self.width()>=1100 else 3
        params=self.item['params']
        for j,spec in enumerate(list(groups(self.name).values())[self.tab]):
            key=spec[0]
            if key in params:
                widget=Parameter(self.name,spec,params[key],self.catalog[self.name]['params'][key],
                                 AMBER if self.name in TUBES else MINT,lambda v,k=key:self.set_value(k,v))
                self.grid.addWidget(widget,j//self.columns,j%self.columns)
        self.scroll.verticalScrollBar().setValue(0)

    def resizeEvent(self,event):
        super().resizeEvent(event)
        if self.rack and self.columns!=(5 if self.width()>=1290 else 4 if self.width()>=1100 else 3):
            self.parameters()

    def goto(self,i):
        self.tab=i
        self.controls()

    def set_value(self,key,v):
        self.item['params'][key]=v
        self.changed()

    def changed(self):
        self.status()
        self.analyze_later()
        if self.auto.isChecked() and self.rack.dirty:
            self.apply_timer.start(500)

    def toggle(self):
        self.item['enabled']=not self.item['enabled']
        self.auto.setChecked(False)
        self.chain_list()
        self.title()
        self.changed()

    def compare(self,original):
        self.auto.setChecked(False)
        count=0
        for s in self.rack.stages:
            p=s['params']
            if 'Listen' in p:
                p['Listen']=1/(len(choices(s['plugin'],'Listen'))-1) if original else 0
            elif 'Bypass' in p:
                p['Bypass']=float(original)
            else:
                continue
            count+=1
        self.controls()
        self.changed()
        self.note.setText(f'Escuta alterada em {count} de {len(self.rack.stages)} filtros. Os demais mantêm o processamento.')

    def reset(self):
        self.auto.setChecked(False)
        params=self.item['params']
        params.update({k:v for k,v in self.catalog[self.name]['params'].items() if k!='Bus'})
        self.controls()
        self.changed()

    def status(self):
        r=self.rack.route
        valid=bool(r and r.enabled and not r.overlap)
        self.send.setEnabled(valid and self.rack.dirty)
        self.auto.setEnabled(valid)
        self.back.setEnabled(bool(valid and self.rack.previous()))
        if not r:
            msg='Laboratório offline  ·  Nenhum som é reproduzido. Salve um preset para usar em uma saída.'
        elif not valid:
            msg='Gravação bloqueada. Confira a ativação e as cadeias sobrepostas desta saída.'
        elif self.rack.dirty:
            msg='Alterações pendentes em '+r.name+'   ·   O monitor ao vivo segue o último ajuste aplicado.'
        else:
            msg='Perfil salvo   ·   '+r.name+'   ·   Arraste na vertical ou digite o valor. Shift para ajuste fino.'
        self.note.setText(msg)

    def add_menu(self):
        entries=[(n,lambda checked=False,n=n:self.add(n)) for n in TITLES if n not in [s['plugin'] for s in self.rack.stages]]
        if entries:
            self.menu(entries)
        else:
            self.note.setText('Os dez filtros já estão na cadeia. Selecione um deles à esquerda.')

    def add(self,name):
        self.auto.setChecked(False)
        self.rack.add(name)
        self.select(len(self.rack.stages)-1)

    def remove(self):
        if len(self.rack.stages)<2:
            self.note.setText('Mantenha um filtro na cadeia. Use o botão Ativo para desativá-lo.')
            return
        self.auto.setChecked(False)
        self.rack.stages.pop(self.index)
        self.select(min(self.index,len(self.rack.stages)-1))

    def move_stage(self,step):
        i,j=self.index,self.index+step
        if 0<=j<len(self.rack.stages):
            self.auto.setChecked(False)
            s=self.rack.stages
            s[i],s[j]=s[j],s[i]
            self.select(j)

    def native(self):
        self.apply_timer.stop()
        self.auto.setChecked(False)
        try:
            dialog=Native(self,self.item)
            try:
                if dialog.exec()==QDialog.Accepted:
                    self.item['params'].update(dialog.values())
                    self.controls()
                    self.changed()
            finally:
                dialog.release()
        except (OSError,RuntimeError,ValueError,KeyError) as exc:
            self.warning(exc)

    def presets(self):
        entries=[]
        for title,folder in [('Desta saída',self.rack.presets),('Laboratório',self.local/'afterglow/presets/lab')]:
            files=sorted(folder.glob('preset-*.json'))
            if files and (title!='Laboratório' or self.rack.route):
                entries.append((title,None))
                entries.extend((p.stem[7:],lambda checked=False,p=p:self.recall(p)) for p in files)
        entries.append(('Biblioteca',None))
        entries.extend((k,lambda checked=False,p=p:self.recall(p)) for k,p in stack.templates().items())
        self.menu(entries)

    def recall(self,path):
        if not self.discard():
            return
        try:
            self.auto.setChecked(False)
            self.rack.preset(json.loads(path.read_text(encoding='utf-8-sig')))
            self.select(0)
        except (ValueError,KeyError,TypeError,OSError) as exc:
            self.warning(exc)

    def save_preset(self):
        title,ok=QInputDialog.getText(self,'Salvar cadeia','Nome do preset')
        if ok:
            try:
                self.rack.save(title)
                self.note.setText('Preset salvo em modo processado  ·  '+title)
            except (ValueError,OSError) as exc:
                self.warning(exc)

    def auto_changed(self,value):
        self.apply_timer.stop()
        if value:
            if self.rack.dirty:
                self.auto.setChecked(False)
                self.note.setText('Aplique ou recarregue a cadeia antes de ativar a gravação automática.')
            else:
                self.follow.setChecked(False)
                self.note.setText('Aplicação automática ativa. Os parâmetros serão gravados após cada ajuste.')

    def auto_apply(self):
        if QApplication.mouseButtons() or QApplication.activeModalWidget() or QApplication.activePopupWidget():
            self.apply_timer.start(250)
        elif self.auto.isChecked() and self.rack.dirty:
            self.apply()

    def apply(self,undo=False):
        self.apply_timer.stop()
        if undo and not self.discard():
            return
        if not undo:
            old=[s['plugin'] for s in self.rack.base if s['enabled']]
            new=[s['plugin'] for s in self.rack.stages if s['enabled']]
            if old!=new and not self.ask('A ordem ou ativação mudou. O volume pode subir ao retirar um estágio. Reduza o volume antes de aplicar. Continuar?'):
                return
        try:
            name=self.name
            self.rack.commit(undo)
            self.update_routes()
            route=next((r for r in self.routes if r.path==self.rack.route.path),None)
            if route:
                self.rack.route=route
                self.output.setText(route.name[:24]+'   ▾')
            index=next((i for i,s in enumerate(self.rack.stages) if s['plugin']==name),0)
            if undo:
                self.auto.setChecked(False)
                self.select(index)
            else:
                self.status()
                self.graph_header()
                self.analyze_later()
            self.note.setText('Versão anterior restaurada.' if undo else 'Cadeia aplicada em '+self.rack.route.name)
        except (ValueError,OSError,KeyError) as exc:
            self.warning(exc)

    def closeEvent(self,event):
        self.apply_timer.stop()
        if not self.discard():
            event.ignore()
            return
        self.timer.stop()
        self.refresh_timer.stop()
        for r in self.readers.values():
            r.close()
        self.pool.shutdown(wait=True,cancel_futures=True)
        event.accept()


def run(demo=False):
    app=QApplication.instance() or QApplication(sys.argv[:1])
    app.setStyle('Fusion')
    window=Suite(demo=demo)
    window.show()
    app.exec()

