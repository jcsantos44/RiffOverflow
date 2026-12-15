"""Device-specific drafts for the shared Atlas and Ember plugins."""
import tkinter as tk
from tkinter import messagebox, simpledialog
import json
import re

from tools.controls import Chain, routes
from tools.scope import BG, PANEL, GRID, INK, DIM, UP, DOWN

# Parameter name, label, display range, unit, brief explanation.
PAGES = {
    'Ataque': [
        ('Impact','Impacto',0,9,'dB','Peso inicial do bumbo'),
        ('Snap','Estalo',0,9,'dB','Clique da caixa e dos pratos'),
        ('Tight','Cauda',0,15,'dB','Encurta o som após o golpe'),
        ('Texture','Palhetada',0,6,'dB','Detalhes curtos das cordas'),
        ('Sense','Sensibilidade',0,100,'%','Detecta golpes mais fracos'),
        ('Protect','Proteção vocal',0,100,'%','Preserva notas estáveis'),
        ('Split','Separação',0,100,'%','Exige sinais mais claros de percussão'),
        ('Sharp','Foco',0,100,'%','Poupa frequências vizinhas'),
        ('Ring','Ressonâncias',0,6,'dB','Reduz picos estreitos persistentes'),
        ('Floor','Piso',-90,-35,'dB','Ignora eventos abaixo do limiar')],
    'Instrumentos': [
        ('SubHit','Subgrave',0,5,'dB','Início do bumbo entre 30 e 95 Hz'),
        ('Rumble','Profundidade',0,3,'dB','Subgrave logo após o impacto'),
        ('BassDef','Baixo',0,4,'dB','Definição das notas graves'),
        ('Guitar','Guitarra',0,5,'dB','Reduz a aspereza entre 2 e 6 kHz'),
        ('Voice','Voz',0,2.5,'dB','Realça notas no centro estéreo'),
        ('Cymbal','Pratos',0,4,'dB','Brilho amplo com recuo em sons de S'),
        ('Even','Cor da caixa',0,150,'%','Acrescenta a segunda harmônica'),
        ('Round','Suavidade',0,150,'%','Arredonda o estalo da caixa'),
        ('Open','Abertura',0,100,'%','Clareza adaptativa dos médios e agudos'),
        ('Contour','Contorno H3',0,100,'%','0% neutro · 100% curva de ataque do H3')],
    'Mix e saída': [
        ('Mix','Mistura',0,100,'%','Proporção do processamento do Atlas'),
        ('PreA','Pré A',-15,5,'dB','Nível do original'),
        ('PreB','Pré B',-15,5,'dB','Nível do processado e do Delta'),
        ('Output','Saída Atlas',-15,0,'dB','Ganho comum antes do Ember'),
        ('Bass','Cauda grave',45,300,'ms','Janela de decaimento do grave'),
        ('High','Cauda aguda',12,140,'ms','Janela dos pratos e cordas'),
        ('Quality','Resolução',1,3,'','Número de janelas de análise'),
        ('Studio','Studio',0,1,'','1 ativa os ajustes de instrumentos')],
    'Ember': [
        ('Drive','Drive',0,42,'dB','Intensidade da saturação'),
        ('Even','Pares',0,200,'%','Força de H2, H4 e H6'),
        ('Odd','Ímpares',0,125,'%','Força de H3, H5 e H7'),
        ('Phase','Polaridade',-100,100,'%','No centro os pares se anulam'),
        ('Sag','Compressão',0,15,'dB','Recuo do drive após golpes fortes'),
        ('LowCut','Graves limpos',0,550,'Hz','Preserva o grave da distorção'),
        ('Tone','Teto de brilho',1200,20000,'Hz','Suaviza os agudos gerados'),
        ('Lift','Compensação',0,100,'%','Recupera nível ao saturar'),
        ('Mix','Mistura',0,100,'%','Combina o sinal limpo e o saturado'),
        ('Output','Saída Ember',-24,6,'dB','Ganho final da cadeia')],
    'Harmônicos': [
        (f'H{i}',f'H{i}  ·  '+label,0,100,'%',hint)
        for i,(label,hint) in enumerate([
            ('Corpo','Oitava acima da fundamental'),('Densidade','Compressão e presença'),
            ('Cor','Pode cancelar parte de H2'),('Grão','Textura nos médios'),
            ('Vidro','Contornos mais complexos'),('Fio','Aresta nas notas e acordes')],2)]
}
MODES = {'Studio':['B · Processado','A · Original','Delta','Transientes','Tonal','Anterior'],
         'Ember':['Processado','Original','Delta','Só pares','Só ímpares']}


class Mixer:
    def __init__(self,scope):
        from stack import LOCAL
        from tools.panels import Dock
        self.scope = scope
        self.dock = Dock(self)
        self.requested = None
        self.root = scope.folder.parent
        self.backups = LOCAL/'afterglow'
        self.frame = tk.Frame(scope.root,bg=BG)
        self.visible = False
        self.chain = None
        self.page = 'Ataque'
        self.note = tk.StringVar()

    def dirty(self):
        return self.chain and self.chain.render()!=self.chain.original

    def discard(self):
        self.dock.collect()
        self.dock.deadline = None
        return not self.dirty() or messagebox.askyesno('Rascunho','Descartar os ajustes ainda não aplicados?',parent=self.frame)

    def show(self,stage=None):
        self.requested = stage
        if self.visible:
            return
        self.visible = True
        self.frame.place(x=0,y=0,width=978,height=608)
        self.frame.lift()
        self.load(self.scope.source or self.scope.selected)

    def hide(self):
        if self.discard():
            self.dock.leave()
            self.chain = None
            self.frame.place_forget()
            self.visible = False

    def load(self,source=None,notice=''):
        if not self.discard():
            return
        self.chain = None
        self.options = []
        try:
            self.options = routes(self.root)
            if not self.options:
                raise ValueError('Nenhum perfil compatível encontrado.')
            route = next((r for r in self.options if r.source==source),None)
            if not route and len(self.options)==1 and not source:
                route = self.options[0]
            if route:
                self.chain = Chain(self.root,route,self.backups)
        except (OSError,ValueError) as exc:
            notice = str(exc)
        self.paint()
        if notice:
            self.note.set(notice)
        if self.chain and self.requested:
            stage,self.requested = self.requested,None
            self.dock.open(stage)

    def button(self,x,y,w,title,command,active=False,color=UP):
        b = tk.Button(self.frame,text=title,command=command,font=('Segoe UI',-13,'bold'),
                      cursor='hand2',bg=color if active else GRID,fg=BG if active else INK,
                      activebackground=color,activeforeground=BG,bd=0,highlightthickness=0)
        b.place(x=x,y=y,width=w,height=32)
        return b

    def text(self,x,y,title,color=INK,size=13,**options):
        t = tk.Label(self.frame,text=title,bg=BG,fg=color,font=('Segoe UI',-size),
                     anchor='w',padx=0,pady=0,**options)
        t.place(x=x,y=y)
        return t

    def refresh(self):
        c = self.chain
        if not c:
            return
        if c.route.overlap:
            msg = 'Mais de uma cadeia nesta saída. Aplicação bloqueada.'
        elif not c.route.enabled:
            msg = 'Saída desligada no APO.'
        elif self.dirty():
            msg = 'Rascunho · clique em Aplicar para ouvir e salvar.'
        else:
            msg = 'Salvo no APO · os ajustes pertencem apenas a este perfil.'
        self.note.set(msg)
        self.apply.configure(state='normal' if self.dirty() and c.route.enabled and not c.route.overlap else 'disabled')

    def paint(self):
        for child in self.frame.winfo_children():
            child.destroy()
        c = self.chain
        self.button(20,14,125,'‹  Monitor',self.hide)
        self.text(166,19,'EDITAR PERFIL',DIM,14)
        if len(self.options)<=3:
            for i,r in enumerate(self.options):
                self.button(300+i*215,14,205,r.name[:25],lambda n=r.source:self.load(n),bool(c and r==c.route))
        else:
            menu = tk.Menubutton(self.frame,text=(c.route.name if c else 'Escolher saída')+'  ▾',
                                 fg=INK,bg=GRID,font=('Segoe UI',-14,'bold'))
            choices = tk.Menu(menu,tearoff=False)
            for r in self.options:
                choices.add_command(label=r.name,command=lambda n=r.source:self.load(n))
            menu.configure(menu=choices)
            menu.place(x=300,y=14,width=360,height=32)
        if not c:
            self.note.set('Escolha uma saída acima. A edição fica fixa mesmo quando a reprodução muda.')
            self.text(25,115,'',DIM,15,textvariable=self.note)
            self.button(25,160,150,'Recarregar',self.load)
            return
        self.button(22,50,183,'Atlas completo',lambda:self.dock.open('Studio'),True)
        self.button(214,50,183,'Ember completo',lambda:self.dock.open('Ember'),True,DOWN)
        self.text(412,57,'Edição fixa neste perfil',DIM)
        self.button(641,50,150,'Salvar preset',self.save_preset)
        self.button(803,50,149,'Abrir preset  ▾',self.presets)
        for i,page in enumerate(PAGES):
            self.button(22+188*i,88,181,page,lambda p=page:self.goto(p),page==self.page,
                        UP if i<3 else DOWN)
        stage = 'Ember' if self.page in ('Ember','Harmônicos') else 'Studio'
        col = DOWN if stage=='Ember' else UP
        self.text(22,139,'EMBER' if stage=='Ember' else 'ATLAS',col,14)
        modes = MODES[stage]
        for i,mode in enumerate(modes):
            v = i/(len(modes)-1)
            self.button(99+i*117,131,112,mode,lambda a=v:self.change(stage,'Listen',a),
                        i==round(c.get(stage,'Listen')*(len(modes)-1)),col)
        self.button(812,131,140,'Ember ligado' if c.use_ember else 'Ember desligado',
                    self.flip,c.use_ember,DOWN)
        specs = [s for s in PAGES[self.page] if s[0] in c.values[stage]]
        for j,(key,name,lo,hi,unit,hint) in enumerate(specs):
            x,y = 24+474*(j//5),180+61*(j%5)
            self.text(x,y,name,INK,14)
            self.text(x,y+25,hint,DIM,12)
            t = self.text(x+372,y,'',col,13)
            def fmt(v,low=lo,high=hi,u=unit):
                return f'{low+v*(high-low):.2f}'.rstrip('0').rstrip('.')+' '+u
            t.configure(text=fmt(c.get(stage,key)),cursor='hand2',font=('Segoe UI',-13,'bold'))
            t.bind('<Button-1>',lambda event,s=stage,k=key,n=name,a=lo,b=hi,u=unit:
                   self.number(s,k,n,a,b,u))
            def move(value,k=key,label=t,format_value=fmt):
                c.set(stage,k,float(value))
                label.configure(text=format_value(float(value)))
                self.refresh()
            scale = tk.Scale(self.frame,from_=0,to=1,orient='horizontal',showvalue=False,
                             resolution={'Quality':.5,'Studio':1}.get(key,.001),length=209,
                             bg=BG,fg=INK,troughcolor=GRID,activebackground=col,sliderlength=16,
                             bd=0,highlightthickness=0,width=16,sliderrelief='flat')
            var = tk.DoubleVar(self.frame,c.get(stage,key))
            scale.configure(variable=var,bg=col)
            scale.value = var
            token = var.trace_add('write',lambda *_,v=var,callback=move:callback(v.get()))
            scale.bind('<Destroy>',lambda event,v=var,t=token:v.trace_remove('write',t))
            scale.place(x=x+153,y=y+3,width=203,height=17)
        atlas = MODES['Studio'][round(c.get('Studio','Listen')*5)]
        ember = MODES['Ember'][round(c.get('Ember','Listen')*4)] if c.use_ember else 'Desligado'
        self.text(23,486,f'Atlas   {atlas}       →       Ember   {ember}',INK,14)
        self.text(23,511,'Clique no valor para digitar. A/B atua por efeito. Original nos dois mantém os ganhos de comparação.',DIM)
        self.text(23,544,'',DOWN,13,textvariable=self.note)
        self.button(22,568,131,'Recarregar',lambda:self.load(c.route.source))
        undo = self.button(163,568,170,'Desfazer aplicação',lambda:self.commit(True))
        if not c.previous() or not c.route.enabled or c.route.overlap:
            undo.configure(state='disabled')
        self.button(480,568,135,'Original nos dois',lambda:self.both(True))
        self.button(625,568,135,'Processado',lambda:self.both(False))
        self.apply = self.button(770,568,182,'Aplicar e salvar',self.commit,True)
        self.refresh()

    def number(self,stage,key,title,lo,hi,unit):
        current = lo+self.chain.get(stage,key)*(hi-lo)
        value = simpledialog.askstring(title,f'Valor entre {lo} e {hi} {unit}',
                                       initialvalue=f'{current:.5f}'.rstrip('0').rstrip('.'),parent=self.frame)
        if value is None:
            return
        try:
            v = float(value.strip().replace(',','.'))
            if not lo<=v<=hi or (key in ('Quality','Studio') and not v.is_integer()):
                raise ValueError
        except ValueError:
            self.note.set(f'Valor inválido para {title}. Use a escala de {lo} a {hi} {unit}.')
            return
        self.change(stage,key,(v-lo)/(hi-lo))

    def preset_folder(self):
        return self.backups/'presets'/self.chain.route.guid

    def save_preset(self):
        title = simpledialog.askstring('Salvar preset','Nome para este fone. O áudio atual será mantido.',parent=self.frame)
        if not title:
            return
        if not re.fullmatch(r'[\w -]{1,40}',title) or not title.strip():
            self.note.set('Use até 40 letras, números, espaços ou hífens.')
            return
        c = self.chain
        try:
            folder = self.preset_folder()
            folder.mkdir(parents=True,exist_ok=True)
            params = {stage:{k:c.get(stage,k) for k in values if k not in ('Bus','Listen')}
                      for stage,values in c.values.items()}
            with (folder/('preset-'+title+'.json')).open('x',encoding='utf8') as f:
                json.dump({'params':params,'enabled':c.use_ember},f,indent=2)
            self.note.set('Preset salvo. A escuta volta a Processado ao abrir.')
        except FileExistsError:
            self.note.set('Já existe um preset com esse nome.')
        except OSError as exc:
            messagebox.showerror('Salvar preset',str(exc),parent=self.frame)

    def presets(self):
        if hasattr(self,'menu'):
            self.menu.destroy()
        self.menu = menu = tk.Menu(self.frame,tearoff=False)
        for path in sorted(self.preset_folder().glob('preset-*.json')):
            menu.add_command(label=path.stem[7:],command=lambda p=path:self.recall(p))
        if menu.index('end') is None:
            self.note.set('Use Salvar preset para guardar o primeiro ajuste deste fone.')
            return
        try:
            menu.tk_popup(self.frame.winfo_rootx()+803,self.frame.winfo_rooty()+82)
        finally:
            menu.grab_release()

    def recall(self,path,paint=True):
        if not self.discard():
            return
        c = self.chain
        try:
            saved = json.loads(path.read_text(encoding='utf8'))
            params = saved['params']
            expected = {(s,k) for s,k in c.locations if k not in ('Listen','Bus')}
            actual = {(s,k) for s,values in params.items() for k in values}
            if (type(saved['enabled']) is not bool or actual!=expected or
                    any(type(params[s][k]) not in (int,float) or not 0<=params[s][k]<=1 for s,k in expected)):
                raise ValueError('Preset incompatível com este perfil.')
            for s,k in expected:
                c.set(s,k,params[s][k])
            c.use_ember = saved['enabled']
            for stage in MODES:
                c.set(stage,'Listen',0)
            if paint:
                self.paint()
            return True
        except (OSError,ValueError,AttributeError,TypeError,KeyError) as exc:
            messagebox.showerror('Abrir preset',str(exc),parent=self.frame)

    def goto(self,page):
        self.page = page
        self.paint()

    def change(self,stage,key,value):
        self.chain.set(stage,key,value)
        self.paint()

    def both(self,original):
        for stage,modes in MODES.items():
            self.chain.set(stage,'Listen',1/(len(modes)-1) if original else 0)
        self.paint()

    def flip(self):
        self.chain.use_ember = not self.chain.use_ember
        self.paint()

    def commit(self,undo=False):
        c = self.chain
        if undo and not self.discard():
            return
        try:
            c.commit(undo)
        except (OSError,ValueError) as exc:
            messagebox.showerror('Afterglow',str(exc),parent=self.frame)
            return
        self.chain = None
        self.load(c.route.source,'Versão anterior restaurada.' if undo else 'Aplicado e salvo em '+c.route.name+'.')
