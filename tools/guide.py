"""Explain the portable profile without touching an endpoint or playing audio."""
import json

from tools.library import catalogue


def panel_support(profile):
    chain = profile['chain']
    return [s['plugin'] for s in chain] == ['Atlas','Ember'] and chain[0]['enabled']


def describe(key,profile,catalog):
    devices = catalogue()
    match = next((card for card in devices.values() if key in card['profiles']),None)
    info = match['profiles'][key] if match else None
    report = {
        'profile':profile['name'],
        'reference':dict(model=match['model'],origin=match['origin'],**info) if match else None,
        'afterglow_panels':panel_support(profile),
        'stages':[],
        'checks':[],
    }
    checks = report['checks']
    for step in profile['chain']:
        name = step['plugin']
        meta = catalog[name]
        values = {**meta['params'],**step['params']}
        stage = dict(plugin=name,enabled=step['enabled'],version=meta['version'],
                     shared_binary=name in ('Atlas','Ember'))
        if name=='Atlas':
            stage['contour_h3_percent'] = round(100*values['Contour'],2)
            stage['studio'] = values['Studio']>.5
            stage['mix_percent'] = round(100*values['Mix'],2)
            if values['Contour']>0:
                checks.append('Contorno H3 ativo. Para outro modelo, comece com neutral e Contour em zero.')
            if not stage['studio']:
                checks.append('Studio em modo legado. Confira o processamento da caixa e dos instrumentos.')
        elif name=='Ember':
            stage['drive_db'] = round(42*values['Drive'],2)
            stage['mix_percent'] = round(100*values['Mix'],2)
            if step['enabled']:
                checks.append('Ember ativo. Compare o ganho e a saturação em acordes e vozes.')
            else:
                checks.append('Ember desligado. Confira Drive, Mix e Output antes de ativar.')
        elif name=='Planar':
            checks.append('Planar preserva o motor HE 8.1. Para o caminho Studio no HE400se, consulte he400se-studio.')
        report['stages'].append(stage)
    if not report['afterglow_panels']:
        checks.append('Os painéis completos exigem Atlas ativo seguido de Ember. Para outra saída, comece com neutral.')
    checks.append('Confirme fone, conexão, DSP, taxa e saída real. O perfil não identifica o hardware conectado.')
    report['workflow'] = 'docs/Dispositivos.md'
    return report


def show(key,profile,catalog,as_json):
    data = describe(key,profile,catalog)
    if as_json:
        print(json.dumps(data,ensure_ascii=False,indent=2))
        return
    print(data['profile'])
    if data['reference']:
        print(data['reference']['route'],'·',data['reference']['origin'])
        print(data['reference']['purpose'])
    print('Painéis completos do Afterglow disponíveis após instalação' if data['afterglow_panels']
          else 'Cadeia fora do editor integrado do Afterglow')
    for s in data['stages']:
        fields = [s['plugin'],'ativo' if s['enabled'] else 'desligado',
                  'DLL compartilhada' if s['shared_binary'] else 'DLL por instalação']
        if 'contour_h3_percent' in s:
            fields.append(f"Contorno H3 {s['contour_h3_percent']:g}%")
        if 'drive_db' in s:
            fields.append(f"Drive {s['drive_db']:g} dB")
        if 'mix_percent' in s:
            fields.append(f"Mistura {s['mix_percent']:g}%")
        print(' · '.join(fields))
    for item in data['checks']:
        print('-',item)
    print('Roteiro em',data['workflow'])
