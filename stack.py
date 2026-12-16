"""RiffOverflow: Windows x64. All commands are offline."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import uuid
import zipfile

from tools.library import show as show_library, templates

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / 'build'
LOCAL = ROOT / 'local'
BIN = ROOT / 'bin' if (ROOT/'bin').is_dir() else BUILD
PLUGINS = ('Atlas','Planar','Ember','Tube','HiFiTube','TubeColor','AutoSnap','Impact','Snap','Transient')
APO = Path(os.environ.get('ProgramFiles',r'C:\Program Files'))/'EqualizerAPO'
KEY = r'SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render'


def require(test, message):
    if not test:
        raise ValueError(message)


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n', encoding='utf8')


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def compiler():
    if os.environ.get('STACK_VARS'):
        return Path(os.environ['STACK_VARS'])
    vs = Path(os.environ.get('ProgramFiles(x86)',''))/'Microsoft Visual Studio/Installer/vswhere.exe'
    if vs.is_file():
        install = subprocess.check_output([str(vs),'-latest','-products','*','-requires',
            'Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath','-utf8'],
            encoding='utf8').strip()
        if install:
            return Path(install)/'VC/Auxiliary/Build/vcvars64.bat'
    return Path('vcvars64.bat')


def devices():
    import winreg as reg
    result = {}
    with reg.OpenKey(reg.HKEY_LOCAL_MACHINE, KEY) as root:
        for i in range(reg.QueryInfoKey(root)[0]):
            key = reg.EnumKey(root,i)
            try:
                with reg.OpenKey(root,key) as device:
                    if reg.QueryValueEx(device,'DeviceState')[0] != 1:
                        continue
                    with reg.OpenKey(device,'Properties') as prop:
                        def label(index):
                            try:
                                keyname = ('{a45c254e-df1c-4efd-8020-67d146a850e0},2' if index==2 else
                                           '{b3f8fa53-0004-438e-9003-51a46e139bfc},6')
                                return reg.QueryValueEx(prop,keyname)[0]
                            except OSError:
                                return '?'
                        result[key.lower()] = f'{label(2)} / {label(6)}'
            except OSError:
                continue
    return result


def doctor(apo):
    import importlib.util
    print('Python',sys.version.split()[0],struct.calcsize('P')*8,'bits')
    print('APO',apo,'config:',(apo/'config/config.txt').is_file(),'Benchmark:',(apo/'Benchmark.exe').is_file())
    print('Compilador:',compiler().is_file(),'NumPy:',bool(importlib.util.find_spec('numpy')))
    print('DLLs presentes:',', '.join(p for p in PLUGINS if (BIN/(p+'.dll')).is_file()) or '-')
    for guid,name in devices().items():
        print(guid,name)
    print('Saidas ativas no Windows. Confirme a associacao no Configurator do APO.')


def build(selected):
    require(BIN==BUILD,'Compile no checkout de fontes.')
    vc = compiler()
    require(vc.is_file(),'Falta MSVC x64. Instale Desktop development with C++ ou informe STACK_VARS.')
    BUILD.mkdir(exist_ok=True)
    for plugin in selected:
        subprocess.run(['cmd.exe','/d','/c','tools\\compile.cmd',plugin],check=True,
                       cwd=ROOT,env={**os.environ,'STACK_VARS':str(vc.resolve())})
    from tools.host import inspect
    save(BUILD/'parameters.json',{p:inspect(BUILD/(p+'.dll')) for p in PLUGINS
                                   if (BUILD/(p+'.dll')).is_file()})


def load_profile(name):
    path = templates().get(name, Path(name))
    profile = json.loads(path.read_text(encoding='utf-8-sig'))
    return validate(profile)


def validate(profile):
    require(isinstance(profile,dict) and set(profile)=={'name','chain'},'Formato: name + chain')
    require(isinstance(profile['name'],str) and profile['name'].strip(),'Nome vazio')
    steps = profile['chain']
    require(isinstance(steps,list) and steps,'Cadeia vazia')
    catalog = json.loads((BIN/'parameters.json').read_text(encoding='utf8'))
    seen = set()
    for step in steps:
        require(isinstance(step,dict) and set(step)=={'plugin','enabled','params'},'Etapa invalida')
        p = step['plugin']
        require(p in PLUGINS and p in catalog and p not in seen,f'DLL desconhecida, repetida ou ausente: {p}')
        seen.add(p)
        require(type(step['enabled']) is bool and isinstance(step['params'],dict),'enabled/params invalidos')
        for k,v in step['params'].items():
            require(k in catalog[p]['params'] and type(v) in (int,float) and 0<=v<=1,
                    f'{p}.{k} desconhecido ou fora de 0..1')
        require('Bus' not in step['params'],'Bus pertence a instalacao.')
        require(step['params'].get('Listen',0)==0,'Salve em Processado, sem solo/Delta')
    return profile

def package_files():
    catalog=json.loads((BIN/'parameters.json').read_text(encoding='utf8'))
    for name,entry in catalog.items():
        require(name in PLUGINS and digest(BIN/(name+'.dll'))==entry['sha256'],
                f'{name}: DLL mudou desde o build')
        require(all(re.fullmatch('[A-Za-z0-9_]+',key) for key in entry['params']), 'Chave invalida')
    return catalog


def library_dir(name,entry,version):
    return 'bin\\'+entry['sha256'][:16] if name in ('Atlas','Ember') else version


def render_config(profile,scope='',bus=0):
    stamp=hashlib.sha256(scope.encode())
    catalog=package_files()
    for step in profile['chain']:
        stamp.update(catalog[step['plugin']]['sha256'].encode())
        stamp.update(bytes([step['enabled']]))
        params = {**catalog[step['plugin']]['params'], **step['params']}
        for k,v in params.items():
            stamp.update(f'{k}={v:.8f};'.encode())
    version=stamp.hexdigest()[:16]
    lines=[]
    for step in profile['chain']:
        name=step['plugin']
        values={**catalog[name]['params'],**step['params']}
        if name=='Atlas':
            values['Bus']=bus/255
        subdir=library_dir(name,catalog[name],version)
        params=' '.join(f'{k} {v:.8f}'.rstrip('0').rstrip('.') for k,v in values.items())
        prefix='' if step['enabled'] else '# '
        lines.append(prefix+rf'VSTPlugin: Library ..\config\StackOverdrive\{subdir}\{name}.dll '+params)
    return version,'\r\n'.join(lines)+'\r\n'


def safe_path(root,path):
    require(path.resolve().is_relative_to(root.resolve()),'Destino fora de config')
    return path


def editor_open():
    data=subprocess.check_output(['tasklist.exe','/FI','IMAGENAME eq Editor.exe','/FO','CSV','/NH'],creationflags=subprocess.CREATE_NO_WINDOW)
    return b'"editor.exe"' in data.lower()


def deploy(apo,device,profile=None,apply=False,sandbox=False):
    guid='{'+str(uuid.UUID(device))+'}'
    root=apo/'config'
    cfg=safe_path(root,root/'config.txt')
    original=cfg.read_bytes()
    require(b'\0' not in original,'config.txt deve ser texto ASCII/UTF-8')
    bom=b'\xef\xbb\xbf' if original.startswith(b'\xef\xbb\xbf') else b''
    raw=original[len(bom):]
    tag=guid.encode()
    start=b'# StackOverdrive BEGIN '+tag
    end=b'# StackOverdrive END '+tag
    base=safe_path(root,root/'StackOverdrive')
    note=safe_path(root,base/(guid+'.json'))
    previous=None
    if start in raw or end in raw or note.exists():
        require(note.is_file(),'Bloco sem recibo. Revise manualmente.')
        previous=json.loads(note.read_text(encoding='utf8'))
        old=previous['block'].encode()
        require(old.startswith(start+b'\r\n') and old.endswith(end+b'\r\n') and
                raw.count(old)==raw.count(start)==raw.count(end)==1,'Bloco editado externamente. Revise antes de prosseguir.')
        raw=raw.replace(old,b'',1)
    elif profile is None:
        raise ValueError('Nenhum bloco instalado para esta saida.')
    # Leave bytes outside the managed block alone, including BOM and missing final newline.
    if profile is not None:
        if guid.encode() in raw.lower() or re.search(rb'(?im)^\s*VSTPlugin:',raw):
            print('ATENCAO: outras rotas ou VSTs existentes. Verifique sobreposicao antes de aplicar.')
        from tools.meters import sources, POOL
        channels=sources(base)
        used={value[1] for value in channels.values() if isinstance(value,tuple) and value[0]==POOL}
        key,text=render_config(profile,guid)
        if any(step['plugin']=='Atlas' for step in profile['chain']):
            from tools.meters import slot
            existing=safe_path(root,base/key/'chain.txt')
            bus=slot(existing) if existing.is_file() else 0
            if not bus or (bus in used and not (previous and key in previous['block'])):
                bus=next((n for n in range(1,256) if n not in used),None)
                require(bus is not None,'Sem canais livres para o Atlas.')
            key,text=render_config(profile,guid,bus)
        folder=safe_path(root,base/key)
        chain=safe_path(root,folder/'chain.txt')
        if chain.exists():
            require(chain.read_bytes()==text.encode(),'chain.txt foi editado. Salve a variante e use novo perfil.')
        block=start+b'\r\nDevice: '+tag+b'\r\nInclude: StackOverdrive\\'+key.encode()+b'\\chain.txt\r\nDevice: all\r\n'+end+b'\r\n'
        print(text.strip())
        print(block.decode().strip())
        # Prepend an explicit per-output selection, restoring the initial device scope.
        raw=block+raw
    else:
        print('Desvincular somente StackOverdrive de',guid)
    proposed=bom+raw
    if not apply:
        print('SIMULACAO. Nenhum arquivo modificado.')
        return
    if not sandbox:
        require(not editor_open(),'Salve e feche o Configuration Editor para evitar sobrescrita.')
        if profile is not None:
            require(guid in devices(),'A saida nao esta ativa.')
    if profile is not None:
        folder.mkdir(parents=True,exist_ok=True)
        installed=package_files()
        for step in profile['chain']:
            file=step['plugin']+'.dll'
            source=BIN/file
            name=step['plugin']
            dst=safe_path(root,base/library_dir(name,installed[name],key)/file)
            dst.parent.mkdir(parents=True,exist_ok=True)
            if not dst.exists():
                with dst.open('xb') as f:
                    f.write(source.read_bytes())
            require(digest(dst)==digest(source),'DLL ja existe com conteudo diferente.')
        if not chain.exists():
            label = folder/'meter.txt'
            if not label.exists():
                with label.open('x', encoding='utf8') as f:
                    f.write(' '.join(profile['name'].split())[:28])
            with chain.open('xb') as f:
                f.write(text.encode())
    if proposed==original:
        print('Configuracao ja aplicada.')
        return
    stamp=uuid.uuid4().hex
    backup=safe_path(root,base/(stamp+'.bak'))
    with backup.open('xb') as f:
        f.write(original)
    print('Backup local:',backup)
    temp=root/('stack-'+stamp+'.tmp')
    with temp.open('xb') as f:
        f.write(proposed)
    require(cfg.read_bytes()==original,'config.txt mudou. Repita a leitura.')
    # Keep the old receipt in the backup set for recovery after a failed write.
    if previous:
        save(base/(stamp+'.json'),previous)
    if profile is not None:
        save(note,{'block':block.decode(),'backup':backup.name})
    try:
        os.replace(temp,cfg)
    except OSError:
        if previous:
            save(note,previous)
        elif note.exists():
            note.unlink()
        raise
    if profile is None:
        note.unlink()
    print('OK. Verifique o Editor e a cadeia do dispositivo.')


def capture(apo,device,slug):
    guid='{'+str(uuid.UUID(device))+'}'
    root=apo/'config'
    note=safe_path(root,root/'StackOverdrive'/(guid+'.json'))
    block=json.loads(note.read_text(encoding='utf8'))['block']
    ref=re.search(r'Include: StackOverdrive\\([0-9a-f]{16})\\chain\.txt',block)
    require(ref,'Recibo invalido')
    path=safe_path(root,root/'StackOverdrive'/ref[1]/'chain.txt')
    steps=[]
    for raw in path.read_text(encoding='utf-8-sig').splitlines():
        if not raw.strip():
            continue
        match=re.fullmatch(r'(#\s*)?VSTPlugin:\s+Library\s+(\S+)\s+(.+)',raw.strip(),re.I)
        require(match,'Edite somente os parametros na cadeia gerenciada.')
        file=Path(match[2])
        require(file.suffix.lower()=='.dll' and (file.parent.name==ref[1] or
                (file.stem in ('Atlas','Ember') and file.parent.parent.name=='bin' and
                 re.fullmatch('[0-9a-f]{16}',file.parent.name))),'Biblioteca inesperada.')
        fields=match[3].split()
        require(len(fields)%2==0 and len(set(fields[::2]))==len(fields)//2,'Parametros invalidos.')
        steps.append(dict(plugin=file.stem,enabled=not match[1],params=dict(zip(fields[::2],map(float,fields[1::2])))))
    for step in steps:
        step['params'].pop('Bus',None)
    write_local(validate(dict(name=slug,chain=steps)),slug)


def write_local(profile,slug):
    require(re.fullmatch(r'[a-z0-9][a-z0-9_-]{0,47}',slug),'Use slug ASCII simples.')
    path=LOCAL/(slug+'.json')
    require(not path.exists() and not path.is_reserved(),'Escolha outro nome de perfil.')
    profile['name']=slug
    save(path,profile)
    print(path)


def pack():
    catalog=package_files()
    require(set(catalog)==set(PLUGINS),'Faca o build completo primeiro.')
    dst=ROOT/'dist/RiffOverflow-win-x64.zip'
    dst.parent.mkdir(exist_ok=True)
    files=[ROOT/n for n in ('stack.py','README.md','AGENTS.md','requirements.txt','LICENSE','tools/compile.cmd')]
    for pattern in ['devices/*.json','devices/*.csv','src/*.cpp','src/*.h','docs/*.md','profiles/*.json','tools/*.py','tests/*.py']:
        files.extend(ROOT.glob(pattern))
    files.append(ROOT/'docs/images/Afterglow.png')
    files.extend(ROOT/'docs/images'/f'{plugin}.png' for plugin in PLUGINS)
    require((ROOT/"src/Atlas.cpp").is_file(),"Empacote a partir dos fontes.")
    with zipfile.ZipFile(dst,'w',zipfile.ZIP_DEFLATED) as z:
        for path in sorted(files):
            z.write(path,path.relative_to(ROOT))
        for file in ['parameters.json']+[p+'.dll' for p in PLUGINS]:
            z.write(BIN/file,'bin/'+file)
    print(dst,digest(dst))



def verify(apo,device,rate):
    """Use the real local APO configuration with file output only."""
    import tempfile
    guid='{'+str(uuid.UUID(device))+'}'
    note=apo/'config/StackOverdrive'/(guid+'.json')
    require(note.is_file(),'Nao ha recibo para esta saida.')
    block=json.loads(note.read_text(encoding='utf8'))['block']
    require(block.encode() in (apo/'config/config.txt').read_bytes(),'Bloco ausente ou alterado')
    ref=re.search(r'Include: StackOverdrive\\([0-9a-f]{16})\\chain\.txt',block)
    require(ref,'Recibo invalido')
    folder=apo/'config/StackOverdrive'/ref[1]
    lines=(folder/'chain.txt').read_text(encoding='utf-8-sig').splitlines()
    active=[Path(l.split()[2]) for l in lines if l.lstrip().lower().startswith('vstplugin:')]
    require(active,'Todos os filtros estao desligados.')
    with tempfile.TemporaryDirectory() as d:
        out=Path(d)/'verify.wav'
        p=subprocess.run([str(apo/'Benchmark.exe'),'--nopause','--guid',guid,
                          '-r',str(rate),'-l','2','-o',str(out),'-v'],
                         cwd=apo,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=45,check=True)
        log=p.stdout.decode(errors='replace').splitlines()
        loaded=[line for line in log if ' loaded library ' in line.lower()]
        for line in log:
            if any(k in line.lower() for k in ('loaded library','peak','error','max output','cpu load')):
                print(line)
        for file in active:
            require(any(str(file.parent.name+'/'+file.name).lower() in line.lower().replace('\\','/') for line in loaded),
                    f'Carregamento nao confirmado para {file}. Revise o log do Benchmark.')
        require(out.is_file() and out.stat().st_size>44,'WAV de saida vazio.')
    print('Benchmark offline confirmado. Valide a rota de reproducao no Windows.')


def main():
    parser=argparse.ArgumentParser(description='RiffOverflow / laboratorio DSP')
    cmd=parser.add_subparsers(dest='cmd',required=True)
    for name in ('scope','guide','library','doctor','build','inspect','test','pack','new','plan','install','rollback','probe','capture','interview','verify'):
        p=cmd.add_parser(name)
        if name=='guide':
            p.add_argument('profile',nargs='?',default='neutral',help='Perfil da biblioteca ou JSON local')
            p.add_argument('--json',action='store_true')
        if name=='scope':
            mode=p.add_mutually_exclusive_group()
            mode.add_argument('--classic',action='store_true',help='Monitor compacto Tk')
            mode.add_argument('--demo',action='store_true',help='Laboratório sem acesso às saídas')
        if name=='library':
            p.add_argument('key',nargs='?',help='Dispositivo ou perfil da biblioteca')
            p.add_argument('--json',action='store_true')
        if name in ('doctor','install','rollback','capture','verify'):
            p.add_argument('--apo',type=Path,default=APO)
        if name in ('new','plan','install','probe'):
            p.add_argument('profile',help='Nome de perfil (stack.py library), neutral, lab ou arquivo JSON')
        if name in ('install','rollback'):
            p.add_argument('--device',required=True)
            p.add_argument('--apply',action='store_true',help='efetiva a mudanca')
        if name=='verify':
            p.add_argument('--device',required=True)
            p.add_argument('--rate',type=int,choices=[44100,48000,88200,96000,176400,192000],default=44100)
        if name=='interview':
            p.add_argument('slug')
        if name=='capture':
            p.add_argument('--device',required=True)
            p.add_argument('slug')
        if name=='build':
            p.add_argument('plugin',nargs='?',choices=PLUGINS)
        if name=='new':
            p.add_argument('slug')
        if name=='inspect':
            p.add_argument('plugin',choices=PLUGINS)
    a=parser.parse_args()
    require(sys.platform=='win32' and struct.calcsize('P')==8,'Use Windows e Python x64')
    if a.cmd in ('library','guide') and not sys.stdout.isatty():
        sys.stdout.reconfigure(encoding='utf8')
    if a.cmd=='guide':
        from tools.guide import show
        show(a.profile,load_profile(a.profile),package_files(),a.json)
    elif a.cmd=='library':
        show_library(a.key,a.json)
    elif a.cmd=='scope':
        if a.classic:
            from tools.scope import run
            run()
        else:
            from importlib.util import find_spec
            if not all(find_spec(lib) for lib in ('PySide6','numpy')):
                venv=ROOT/'.venv'/'Scripts'/Path(sys.executable).name
                if venv.is_file() and venv.resolve()!=Path(sys.executable).resolve():
                    subprocess.run([str(venv),str(ROOT/'stack.py'),*sys.argv[1:]],check=True)
                    return
                raise ValueError('Execute python -m pip install -r requirements.txt ou use scope --classic.')
            from tools.suite import run
            run(demo=a.demo)
    elif a.cmd=='doctor':
        doctor(a.apo)
    elif a.cmd=='build':
        build([a.plugin] if a.plugin else PLUGINS)
    elif a.cmd=='inspect':
        print(json.dumps(package_files()[a.plugin],indent=2))
    elif a.cmd=='rollback':
        deploy(a.apo,a.device,apply=a.apply)
    elif a.cmd=='interview':
        from tools.wizard import interview
        interview(a.slug)
    elif a.cmd=='verify':
        verify(a.apo,a.device,a.rate)
    elif a.cmd=='capture':
        capture(a.apo,a.device,a.slug)
    elif a.cmd=='pack':
        pack()
    elif a.cmd=='test':
        require(not sys.flags.optimize,'Execute sem -O')
        package_files()
        from tools.check import suite
        suite()
    else:
        profile=load_profile(a.profile)
        if a.cmd=='new':
            write_local(profile,a.slug)
        elif a.cmd=='plan':
            print(render_config(profile)[1])
        elif a.cmd=='install':
            deploy(a.apo,a.device,profile,a.apply)
        elif a.cmd=='probe':
            package_files()
            from tools.check import probe
            probe(profile)


if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,KeyError,TypeError,subprocess.CalledProcessError) as exc:
        sys.exit(f'Falha: {exc}')
