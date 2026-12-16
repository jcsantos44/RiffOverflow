"""Transactional editor for RiffOverflow's managed device chains."""
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import re
import uuid

import stack
from tools.controls import routes, VST
from tools.meters import sources, POOL, slot

TITLES = {
    'Atlas':'Ataques por banda e detalhe dos instrumentos',
    'Planar':'Ataque multibanda e proteção das notas sustentadas',
    'AutoSnap':'Detecção automática de ataques por frequência',
    'Impact':'Contraste entre ataque e sustentação',
    'Snap':'Equalização dinâmica em uma banda ajustável',
    'Transient':'Envelope estéreo de ataque e cauda',
    'Ember':'Saturação com controle de harmônicos pares e ímpares',
    'Tube':'Saturação assimétrica com ajuste de peso e brilho',
    'HiFiTube':'Triodo dinâmico com realimentação e recuperação',
    'TubeColor':'Quatro famílias de válvulas e controle de polarização',
}
TUBES = tuple(TITLES)[6:]


def stage(name,catalog,params=None,enabled=True):
    defaults = catalog[name]['params']
    values = {**defaults,**(params or {})}
    if (values.keys()!=defaults.keys() or type(enabled)!=bool or
            any(type(v) not in (float,int) or not 0<=v<=1 for v in values.values())):
        raise ValueError(f'Parâmetros incompatíveis com {name}.')
    return dict(plugin=name,enabled=enabled,params=values)


def portable(stages):
    result = deepcopy(stages)
    for s in result:
        s['params'].pop('Bus',None)
        if 'Listen' in s['params']:
            s['params']['Listen']=0
    return result


class Rack:
    def __init__(self,root,route,catalog,local):
        self.root,self.route,self.catalog,self.local = root,route,catalog,local
        self.paths = {}
        self.bus = 0
        if route:
            self.raw = route.path.read_bytes()
            self.stages,self.paths = self.parse(self.raw)
            self.folder = local/'afterglow'/'history'/route.path.parent.name
            self.bus = next((s['params']['Bus'] for s in self.stages if s['plugin']=='Atlas'),0)
        else:
            self.stages = [stage(n,catalog,enabled=n in ('Atlas','Ember')) for n in TITLES]
        self.base = deepcopy(self.stages)

    def parse(self,raw):
        stages,paths = [],{}
        for line in raw.decode('utf-8-sig').splitlines():
            if not line.strip():
                continue
            m = VST.fullmatch(line)
            if not m:
                raise ValueError('Há comandos externos nesta cadeia. Edição suspensa.')
            ref = Path(m[2])
            name = ref.stem
            if name not in TITLES or name in paths or ref.name!=name+'.dll':
                raise ValueError('Plugin desconhecido ou repetido.')
            anchor = Path('../config/StackOverdrive')
            shared = name in ('Atlas','Ember') and ref.parent.parent==anchor/'bin' and re.fullmatch('[a-f0-9]{16}',ref.parent.name)
            if not shared and ref.parent!=anchor/self.route.path.parent.name:
                raise ValueError('Caminho de plugin fora da instalação.')
            target = (self.root/ref).resolve()
            if not target.is_relative_to(self.root.resolve()) or not target.is_file():
                raise ValueError(f'Biblioteca ausente ou externa: {name}.')
            fields=m[3].split()
            values=dict(zip(fields[::2],map(float,fields[1::2])))
            if len(values)*2!=len(fields) or values.keys()!=self.catalog[name]['params'].keys():
                raise ValueError(f'Versão ou parâmetros incompatíveis com {name}.')
            paths[name]=str(ref)
            stages.append(stage(name,self.catalog,values,not m[1]))
        if not stages:
            raise ValueError('Cadeia vazia.')
        return stages,paths

    @property
    def dirty(self):
        return self.base!=self.stages

    def add(self,name):
        if any(s['plugin']==name for s in self.stages):
            raise ValueError('O efeito já está na cadeia.')
        self.stages.append(stage(name,self.catalog))

    def preset(self,data):
        if not isinstance(data,dict):
            raise ValueError('Preset inválido.')
        if 'chain' not in data:
            # Earlier Afterglow snapshots only stored Studio and Ember.
            params=data['params']
            data={'chain':[dict(plugin='Atlas',params=params['Studio'],enabled=True),
                           dict(plugin='Ember',params=params['Ember'],enabled=data['enabled'])]}
        stack.validate(dict(name='Import',chain=data['chain']))
        self.stages=[stage(s['plugin'],self.catalog,s['params'],s['enabled']) for s in data['chain']]
        for s in self.stages:
            if s['plugin']=='Atlas':
                s['params']['Bus']=self.bus

    def save(self,title):
        if not re.fullmatch(r'[\w -]{1,40}',title) or not title.strip():
            raise ValueError('Use de 1 a 40 letras, espaços, números ou hífens.')
        self.presets.mkdir(parents=True,exist_ok=True)
        with (self.presets/('preset-'+title+'.json')).open('x',encoding='utf8') as f:
            json.dump(dict(name=title,chain=portable(self.stages)),f,indent=2,ensure_ascii=False)

    @property
    def presets(self):
        return self.local/'afterglow'/'presets'/(self.route.guid if self.route else 'lab')

    def previous(self):
        if self.route and self.folder.exists():
            key=hashlib.sha256(self.raw).hexdigest()
            return max(self.folder.glob('*-'+key+'.bak'),key=lambda p:p.stat().st_mtime_ns,default=None)

    def render(self):
        lines=[]
        for item in self.stages:
            name=item['plugin']
            sub=stack.library_dir(name,self.catalog[name],self.route.path.parent.name)
            ref=self.paths.get(name,rf'..\config\StackOverdrive\{sub}\{name}.dll')
            dest=stack.safe_path(self.root,(self.root/ref).resolve())
            if name not in self.paths:
                dest.parent.mkdir(parents=True,exist_ok=True)
                if not dest.exists():
                    with dest.open('xb') as f:
                        f.write((stack.BIN/dest.name).read_bytes())
                if stack.digest(dest)!=self.catalog[name]['sha256']:
                    raise ValueError('Outra versão da DLL já ocupa o destino.')
            params=item['params'].copy()
            if name=='Atlas':
                taken={v[1] for v in sources(self.root/'StackOverdrive').values()
                       if isinstance(v,tuple) and v[0]==POOL}
                if not self.bus:
                    bus=next((n for n in range(1,256) if n not in taken),None)
                    if not bus:
                        raise ValueError('Canais de medição esgotados.')
                    self.bus=bus/255
                params['Bus']=self.bus
            stage(name,self.catalog,params,item['enabled'])
            args=' '.join(f'{k} {v:.8f}'.rstrip('0').rstrip('.') for k,v in params.items())
            lines.append(('' if item['enabled'] else '# ')+f'VSTPlugin: Library {ref} '+args)
        return ('\r\n'.join(lines)+'\r\n').encode()

    def commit(self,undo=False):
        r=self.route
        if not r or not r.enabled or r.overlap or r not in routes(self.root,True):
            raise ValueError('Confira a rota ativa, as sobreposições e o perfil selecionado.')
        if stack.editor_open():
            raise ValueError('Feche o Configuration Editor. Seu rascunho foi mantido.')
        if r.path.read_bytes()!=self.raw:
            raise ValueError('Arquivo alterado externamente. Recarregue a cadeia.')
        if undo:
            prev=self.previous()
            if not prev:
                raise ValueError('Sem backup desta versão.')
            data=prev.read_bytes()
            if hashlib.sha256(data).hexdigest()!=prev.name.split('-')[1]:
                raise ValueError('Backup alterado.')
        else:
            data=self.render()
        parsed,_=self.parse(data)
        bus=next((round(s['params']['Bus']*255) for s in parsed if s['plugin']=='Atlas'),0)
        if bus and any(other.path!=r.path and slot(other.path)==bus for other in routes(self.root,True)):
            raise ValueError('Canal do Atlas em uso por outra saída.')
        if data==self.raw:
            return
        self.folder.mkdir(parents=True,exist_ok=True)
        token=uuid.uuid4().hex
        tmp=r.path.with_name(token+'.tmp')
        try:
            with tmp.open('xb') as out:
                out.write(data)
            before=hashlib.sha256(self.raw).hexdigest()
            after=hashlib.sha256(data).hexdigest()
            (self.folder/f'{token}-{before}-{after}.bak').write_bytes(self.raw)
            if r.path.read_bytes()!=self.raw:
                raise ValueError('Conflito de edição. Recarregue o perfil.')
            os.replace(tmp,r.path)
        finally:
            tmp.unlink(missing_ok=True)
        self.__init__(self.root,r,self.catalog,self.local)
