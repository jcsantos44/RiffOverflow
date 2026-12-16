"""Conservative editing of existing, device-scoped Afterglow chains."""
import hashlib
import os
import re
import uuid
from dataclasses import dataclass
from pathlib import Path

from tools.meters import sources, SOURCES, POOL, slot

VST = re.compile(r'^\s*(#\s*)?VSTPlugin:\s+Library\s+(\S+)\s+(.+?)\s*$',re.I)
MANAGED = re.compile(r'StackOverdrive\\([0-9a-f]{16})\\chain\.txt',re.I)
H3 = 'QCY-H3-AutoSnap.txt'


@dataclass(frozen=True)
class Route:
    name: str
    source: str
    guid: str
    path: Path
    enabled: bool
    overlap: bool = False


def routes(root, all_plugins=False):
    """Only explicit top-level Device GUIDs and known Include layouts."""
    channels = {v:k for k,v in sources(root/'StackOverdrive').items()}
    guid = None
    found = []
    counts = {}
    depth = 0
    for raw in (root/'config.txt').read_text(encoding='utf-8-sig').splitlines():
        cmd,_,arg = raw.strip().partition(':')
        cmd,arg = cmd.lower(),arg.strip()
        if cmd in ('if','elseif','else','endif'):
            depth += int(cmd=='if')-int(cmd=='endif')
            guid = None
        if depth:
            continue
        if cmd=='device':
            guid = arg.lower() if re.fullmatch(r'\{[0-9a-fA-F-]{36}\}',arg) else None
        if guid and cmd in ('include','vstplugin'):
            counts[guid] = counts.get(guid,0)+1
        if not guid or cmd not in ('include','# include'):
            continue
        managed = MANAGED.fullmatch(arg)
        if not managed and arg.lower()!=H3.lower():
            continue
        path = root/arg
        if not path.is_file() or not path.resolve().is_relative_to(root.resolve()):
            continue
        if managed:
            bus = slot(path)
            channel = channels.get((POOL,bus) if bus else SOURCES['Atlas']+'_'+managed[1].lower())
            if not channel and all_plugins:
                label = path.parent/'meter.txt'
                channel = label.read_text(encoding='utf8').strip() if label.exists() else managed[1][:8]
            if not channel:
                continue
            name = channel
        elif all_plugins:
            continue
        else:
            channel,name = 'H3 Studio','QCY H3 · MiniFuse'
        found.append(Route(name,channel,guid,path,cmd=="include"))
    found = [r for r in found if r.enabled or not any(t.enabled and t.guid==r.guid for t in found)]
    from dataclasses import replace
    return [replace(r,overlap=counts.get(r.guid,0)>int(r.enabled))
            for r in found if sum(t.path==r.path for t in found)==1]


class Chain:
    def __init__(self, root, route, backups, raw=None):
        self.root,self.route,self.backups = root,route,backups
        self.original = route.path.read_bytes() if raw is None else raw
        self.lines = self.original.decode('utf8').splitlines(keepends=True)
        self.values,self.locations = {},{}
        for i,line in enumerate(self.lines):
            match = VST.fullmatch(line.lstrip('\ufeff'))
            if not match:
                if line.lstrip('\ufeff').strip().startswith('#') or not line.lstrip('\ufeff').strip():
                    continue
                raise ValueError('Esta cadeia contém comandos adicionais. Use o Editor.')
            dll = Path(match[2])
            if route.path.name.lower()==H3.lower():
                allowed = {r'..\config\roomdsp\studio\qcy-h3\autosnaph3studio.dll':'Studio',
                           r'..\config\roomdsp\studio\ember\ember.dll':'Ember'}
            else:
                allowed = {str(Path('../config/StackOverdrive')/route.path.parent.name/(n+'.dll')).lower():label
                           for n,label in [('Atlas','Studio'),('Ember','Ember')]}
                if re.fullmatch(r'\.\.\\config\\stackoverdrive\\bin\\[0-9a-f]{16}\\(atlas|ember)\.dll',str(dll).lower()):
                    allowed[str(dll).lower()] = 'Studio' if dll.stem.lower()=='atlas' else 'Ember'
            stage = allowed.get(str(dll).lower())
            if not stage or stage in self.values or (match[1] and stage=='Studio'):
                raise ValueError('Cadeia incompatível ou Studio desativado.')
            fields = list(re.compile(r'\S+').finditer(line,match.start(3)+int(line.startswith('\ufeff'))))
            if len(fields)%2:
                raise ValueError('Parâmetros incompletos.')
            params = self.values[stage] = {}
            for k,v in zip(fields[::2],fields[1::2]):
                key = k.group()
                value = float(v.group())
                if key in params or not 0<=value<=1:
                    raise ValueError('Parâmetro repetido ou inválido.')
                params[key] = value
                self.locations[stage,key] = (i,v.start(),v.end())
            if stage=='Ember':
                self.ember_line = i
                self.enabled = not match[1]
        if list(self.values)!=['Studio','Ember'] or any('Listen' not in p for p in self.values.values()):
            raise ValueError('É preciso Studio seguido de Ember com o controle Ouvir.')
        self.changes = {}
        self.use_ember = self.enabled
        key = hashlib.sha256(str(route.path).encode()).hexdigest()[:20]
        self.folder = backups/key

    def get(self,stage,key):
        return self.changes.get((stage,key),self.values[stage][key])

    def set(self,stage,key,value):
        if not 0<=value<=1:
            raise ValueError('Fora da escala.')
        if abs(self.values[stage][key]-value)<1e-7:
            self.changes.pop((stage,key),None)
        else:
            self.changes[stage,key] = value

    def render(self):
        lines = self.lines.copy()
        for (i,start,end),value in sorted(((self.locations[k],v) for k,v in self.changes.items()),reverse=True):
            lines[i] = lines[i][:start]+f'{value:.8f}'.rstrip('0').rstrip('.')+lines[i][end:]
        if self.use_ember != self.enabled:
            line = lines[self.ember_line]
            lines[self.ember_line] = re.sub(r'^(\s*)#\s*',r'\1',line) if self.use_ember else '# '+line
        return ''.join(lines).encode()

    def previous(self):
        if self.folder.exists():
            stamp = hashlib.sha256(self.original).hexdigest()
            return max(self.folder.glob('*-'+stamp+'.bak'),default=None,key=lambda p:p.stat().st_mtime_ns)

    def commit(self,undo=False):
        from stack import editor_open
        if not self.route.enabled or self.route.overlap:
            raise ValueError('Saída desativada ou com mais de uma cadeia. Confira as rotas do APO.')
        if editor_open():
            raise ValueError('Feche o Configuration Editor antes de aplicar. Seu rascunho foi mantido.')
        data = self.render()
        if undo:
            backup = self.previous()
            if not backup:
                raise ValueError('Sem versão anterior para esta configuração.')
            data = backup.read_bytes()
            # A backup may only change numbers and the Ember enable flag.
            Chain(self.root,self.route,self.backups,data)
            if hashlib.sha256(data).hexdigest()!=backup.name.split('-')[1]:
                raise ValueError('O backup foi alterado.')
        if data==self.original:
            return
        if self.route not in routes(self.root):
            raise ValueError('A rota mudou. Reabra os controles.')
        self.folder.mkdir(parents=True,exist_ok=True)
        token = uuid.uuid4().hex
        dest = self.route.path
        temp = dest.with_name(token+'.tmp')
        try:
            with temp.open('xb') as f:
                f.write(data)
            if dest.read_bytes()!=self.original:
                raise ValueError('O arquivo mudou. Recarregue antes de aplicar.')
            digest = hashlib.sha256(data).hexdigest()
            before = hashlib.sha256(self.original).hexdigest()
            (self.folder/(token+'-'+before+'-'+digest+'.bak')).write_bytes(self.original)
            os.replace(temp,dest)
        finally:
            temp.unlink(missing_ok=True)
