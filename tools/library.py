"""Portable device cards. Never infer a physical device from a Windows GUID."""
import csv
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / 'devices'


def catalogue():
    return json.loads((FOLDER/'catalog.json').read_text(encoding='utf8'))


def templates():
    return {path.stem: path for path in (ROOT/'profiles').glob('*.json')
            if re.fullmatch(r'[a-z0-9][a-z0-9_-]*', path.stem)}


def lookup(key):
    for name,card in catalogue().items():
        if name == key or key in card['profiles']:
            return card
    raise ValueError('Dispositivo desconhecido. Use python stack.py library.')


def show(key=None, as_json=False):
    data=lookup(key) if key else catalogue()
    if as_json:
        print(json.dumps(data,ensure_ascii=False,indent=2))
        return
    if not key:
        for slug,card in data.items():
            print(f"{slug:16} {card['model']} | {card['origin']}")
            print(' '*17+(', '.join(card['profiles']) or 'Apenas referência'))
        print('Detalhes: python stack.py library <dispositivo ou perfil>')
        return
    print(data['model'], '/',data['origin'])
    print(data['notes'])
    for name,info in data['profiles'].items():
        print(f"\n{name} | {info['route']}\n{info['purpose']}")
        print(f'python stack.py new {name} meu-{name}')
    for file in data['measurements']:
        with (FOLDER/file).open(encoding='utf8') as handle:
            rows=list(csv.DictReader(handle))
        valid=sum(float(r['Reliable'])==1 for r in rows)
        print(f"\n{file} | {valid}/{len(rows)} pontos confiáveis | "
              f"{rows[0]['Hz']} a {rows[-1]['Hz']} Hz")
    if not data['profiles']:
        print('Comece por python stack.py new neutral meu-fone')


def options(route):
    return [(key, info['route']) for card in catalogue().values()
            for key,info in card['profiles'].items() if info['path']==route]
