"""Embed the two RiffOverflow VST editors in the Afterglow window."""
import ctypes as ct
import json
import time
import tkinter as tk
from tkinter import messagebox

from tools.host import Plugin, P
from tools.scope import BG, GRID, UP, DOWN, DIM, INK

PLUGINS = {'Studio':'Atlas', 'Ember':'Ember'}


class Editor:
    """A local control instance. Audio continues to run exclusively in APO."""
    def __init__(self, stage, chain):
        from stack import BIN, digest
        name = PLUGINS[stage]
        file = BIN/(name+'.dll')
        entry = json.loads((BIN/'parameters.json').read_text(encoding='utf8'))[name]
        if digest(file)!=entry['sha256']:
            raise ValueError('A DLL local mudou. Confira a compilação antes de abrir o painel.')
        self.stage = stage
        self.plugin = p = Plugin(file)
        try:
            if set(p.names)!=set(chain.values[stage]):
                raise ValueError('Versão incompatível. Use os ajustes rápidos para esta instalação.')
            for i,key in enumerate(p.names):
                p.e.set(p.q,i,chain.get(stage,key))
            self.last = self.read()
            box = P()
            p.call(13,ptr=ct.byref(box))
            if not box.value:
                raise ValueError('O plugin não informou as dimensões do painel.')
            _,_,self.height,self.width = ct.cast(box,ct.POINTER(ct.c_short*4)).contents
        except Exception:
            self.close()
            raise

    def attach(self,parent):
        if not self.plugin.call(14,ptr=P(parent.winfo_id())):
            raise ValueError('Não foi possível abrir o painel nativo.')

    def read(self):
        p = self.plugin
        return {key:p.e.get(p.q,i) for i,key in enumerate(p.names) if key!='Bus'}

    def collect(self,chain):
        values = self.read()
        changed = False
        for key,value in values.items():
            if value!=self.last[key]:
                chain.set(self.stage,key,round(value,7))
                changed = True
        self.last = values
        return changed

    def close(self):
        if self.plugin:
            self.plugin.call(15)
            self.plugin.call(1)
            self.plugin = None


class Dock:
    def __init__(self,mixer):
        self.m = mixer
        self.root = mixer.scope.root
        self.editor = None
        self.timer = None
        self.deadline = None
        self.auto = tk.BooleanVar(self.root,False)
        self.user = ct.WinDLL('user32')
        self.user.GetCapture.restype = P
        self.previous_size = None

    def collect(self):
        if self.editor and self.editor.collect(self.m.chain):
            self.changed()

    def close(self):
        if self.timer:
            self.root.after_cancel(self.timer)
            self.timer = None
        self.deadline = None
        if self.editor:
            self.editor.close()
            self.editor = None

    def leave(self):
        self.close()
        if self.previous_size:
            self.root.geometry(self.previous_size)
            self.previous_size = None
        self.m.frame.place_configure(height=608)
        self.auto.set(False)

    def open(self,stage):
        m = self.m
        self.collect()
        self.close()
        if self.m.dirty():
            self.auto.set(False)
        try:
            self.editor = Editor(stage,m.chain)
            self.layout(stage)
            self.tick()
        except (ValueError,OSError,KeyError,RuntimeError,tk.TclError) as exc:
            self.leave()
            m.paint()
            messagebox.showerror('Painel do plugin',str(exc),parent=m.frame)

    def layout(self,stage):
        m,ed = self.m,self.editor
        for widget in m.frame.winfo_children():
            widget.destroy()
        if not self.previous_size:
            self.root.update_idletasks()
            self.previous_size = self.root.geometry()
        height = max(608,min(ed.height+122,self.root.winfo_screenheight()-104))
        # Keep the transport visible even on short displays.
        self.root.geometry(f'978x{height}')
        self.root.update_idletasks()
        if self.root.winfo_rooty()+height>self.root.winfo_screenheight()-64:
            self.root.geometry(f'+{max(0,self.root.winfo_x())}+28')
        m.frame.place_configure(height=height)
        m.button(14,10,105,'‹  Monitor',m.hide)
        m.button(127,10,138,'Ajustes rápidos',self.quick)
        m.button(278,10,99,'Atlas',lambda:self.open('Studio'),stage=='Studio')
        m.button(384,10,99,'Ember',lambda:self.open('Ember'),stage=='Ember',DOWN)
        m.button(495,10,302,m.chain.route.name[:30]+'   ▾',self.choose_profile)
        self.power = m.button(812,10,148,'',self.flip)
        self.mark_power()
        viewport = tk.Canvas(m.frame,bg=BG,bd=0,highlightthickness=0,
                             scrollregion=(0,0,944,ed.height))
        viewport.place(x=0,y=51,width=948,height=height-122)
        host = tk.Frame(viewport,width=ed.width,height=ed.height,bg='#efefef',bd=0)
        viewport.create_window(489,0,anchor='n',window=host)
        if height-122<ed.height:
            scroll = tk.Scrollbar(m.frame,command=viewport.yview)
            scroll.place(x=950,y=51,width=19,height=height-122)
            viewport.configure(yscrollcommand=scroll.set)
            viewport.bind('<MouseWheel>',lambda e:viewport.yview_scroll(-int(e.delta/120),'units'))
        self.root.update_idletasks()
        ed.attach(host)
        m.text(18,height-65,'',DIM,13,textvariable=m.note)
        check = tk.Checkbutton(m.frame,text='Aplicar ao soltar',variable=self.auto,
                               command=self.auto_changed,bg=BG,fg=INK,activebackground=BG,
                               activeforeground=UP,selectcolor=GRID,font=('Segoe UI',-14,'bold'),
                               cursor='hand2',takefocus=False)
        check.place(x=14,y=height-39,height=31)
        m.button(188,height-40,168,'Meus presets  ▾',self.presets)
        m.button(365,height-40,159,'Recarregar',self.reload)
        self.undo = m.button(533,height-40,177,'Desfazer aplicação',lambda:self.apply(True))
        m.apply = m.button(719,height-40,241,'Aplicar e salvar',self.apply,True)
        self.status()

    def popup(self,x,y,items):
        if hasattr(self,'menu'):
            self.menu.destroy()
        self.menu = tk.Menu(self.m.frame,tearoff=False)
        for label,command in items:
            if command:
                self.menu.add_command(label=label,command=command)
            else:
                self.menu.add_separator()
        try:
            self.menu.tk_popup(self.root.winfo_rootx()+x,self.root.winfo_rooty()+y)
        finally:
            self.menu.grab_release()

    def choose_profile(self):
        self.popup(495,43,[(r.name,lambda source=r.source:self.switch(source)) for r in self.m.options])

    def switch(self,source):
        if source==self.m.chain.route.source or not self.m.discard():
            return
        stage = self.editor.stage
        self.leave()
        self.m.chain = None
        self.m.requested = stage
        self.m.load(source)

    def presets(self):
        items = [('Salvar como novo preset…',self.save),('',None)]
        for path in sorted(self.m.preset_folder().glob('preset-*.json')):
            items.append((path.stem[7:],lambda p=path:self.recall(p)))
        self.popup(188,self.root.winfo_height()-40,items)

    def recall(self,path):
        self.collect()
        self.auto.set(False)
        self.deadline = None
        if self.m.recall(path,paint=False):
            stage = self.editor.stage
            self.close()
            self.open(stage)

    def quick(self):
        self.collect()
        self.m.page = 'Ember' if self.editor.stage=='Ember' else 'Ataque'
        self.leave()
        self.m.paint()

    def mark_power(self):
        on = self.m.chain.use_ember
        self.power.configure(text='Ember ligado' if on else 'Ember desligado',
                             bg=DOWN if on else GRID,fg=BG if on else INK)

    def flip(self):
        self.m.chain.use_ember = not self.m.chain.use_ember
        self.mark_power()
        self.changed()

    def save(self):
        self.collect()
        self.m.save_preset()

    def status(self):
        self.m.refresh()
        c = self.m.chain
        allowed = c.route.enabled and not c.route.overlap
        self.undo.configure(state='normal' if allowed and c.previous() else 'disabled')
        if allowed:
            if self.auto.get():
                self.m.note.set('Aplicação automática ativa · cada ajuste grava este perfil no APO após uma breve pausa.')
            elif not self.m.dirty():
                self.m.note.set('O gráfico do Atlas lê o APO. O Ember simula um tom de 1 kHz. Clique em Aplicar para ouvir as alterações.')

    def auto_changed(self):
        self.deadline = None
        if self.auto.get() and (self.m.chain.route.overlap or not self.m.chain.route.enabled):
            self.auto.set(False)
            self.status()
        elif self.auto.get() and self.m.dirty():
            self.auto.set(False)
            self.m.note.set('Aplique ou recarregue o rascunho antes de ativar a aplicação automática.')
        else:
            self.status()

    def changed(self):
        self.status()
        self.deadline = time.monotonic()+.45 if self.auto.get() and self.m.dirty() else None

    def tick(self):
        self.timer = None
        self.collect()
        if self.deadline and time.monotonic()>=self.deadline and not self.user.GetCapture():
            self.apply()
        if self.editor and self.timer is None:
            self.timer = self.root.after(75,self.tick)

    def reload(self):
        self.collect()
        if self.m.discard():
            self.reopen()

    def reopen(self):
        stage,source = self.editor.stage,self.m.chain.route.source
        self.leave()
        self.m.chain = None
        self.m.load(source)
        if self.m.chain and self.m.chain.route.source==source:
            self.open(stage)

    def apply(self,undo=False):
        from tools.controls import Chain
        self.collect()
        self.deadline = None
        if undo and not self.m.discard():
            return
        c = self.m.chain
        try:
            c.commit(undo)
            if undo:
                self.reopen()
            else:
                self.m.chain = Chain(c.root,c.route,c.backups)
                self.status()
                self.m.note.set('Salvo em '+c.route.name+' · '+('Aplicação automática ativa' if self.auto.get() else 'APO atualizado'))
        except (OSError,ValueError) as exc:
            self.auto.set(False)
            self.status()
            messagebox.showerror('Afterglow',str(exc),parent=self.m.frame)
