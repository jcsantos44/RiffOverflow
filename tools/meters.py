"""Read-only client for the 88-band Auto Snap meter ABI on Windows x64."""
import ctypes as c
import math
import struct
import re
from pathlib import Path
from typing import NamedTuple

SOURCES = {
    'Atlas': r'Global\StackOverdrive_Atlas_1',
    'Planar': r'Global\StackOverdrive_Planar_1',
    'H3 Studio': r'Global\QCYH3AutoSnap_9807ad_Meters',
    'HE 8.1': r'Global\HE400seAutoSnap_81c9b8_Meters',
}
POOL = r'Global\RiffOverflow_Atlas_Buses_1'
BANDS = 88
LAYOUT = struct.Struct('<4I177f')


class Frame(NamedTuple):
    stamp: int
    rate: int
    mode: int
    levels: tuple
    gain: tuple
    reduction: float


def decode(raw, now):
    seq, stamp, rate, mode, *values = LAYOUT.unpack(raw)
    if seq & 1 or not stamp or ((now - stamp) & 0xffffffff) >= 650:
        return None
    if not 8000 <= rate <= 768000 or mode > 5 or not all(map(math.isfinite, values)):
        return None
    return Frame(stamp, rate, mode, tuple(values[:BANDS]), tuple(values[BANDS:-1]), values[-1])


def slot(path):
    text = path.read_text(encoding='utf-8-sig')
    match = re.search(r'(?im)^[ \t]*(?:#[ \t]*)?VSTPlugin:\s+Library\s+\S+\\Atlas\.dll\s+.*?\bBus\s+([\d.]+)(?:\s|$)',text)
    if match and 0<float(match[1])<=1:
        return round(float(match[1])*255)
    return 0


def sources(folder):
    """Keep legacy channels and discover per-install channels without reading audio."""
    result = dict(SOURCES)
    result['Atlas standalone'] = (POOL,0)
    cfg = folder.parent/'config.txt'
    includes = set(re.findall(r'(?im)^[ \t]*(?:#[ \t]*)?Include:\s+StackOverdrive\\([0-9a-f]{16})\\chain\.txt\s*$',
                              cfg.read_text(encoding='utf-8-sig',errors='replace'))) if cfg.is_file() else None
    for path in sorted(folder.glob('*/chain.txt')):
        key = path.parent.name
        if not re.fullmatch('[0-9a-f]{16}', key):
            continue
        try:
            label = (path.parent/'meter.txt').read_text(encoding='utf8').strip()[:28]
        except (OSError, UnicodeError):
            label = ''
        if includes is not None and key not in includes:
            continue
        try:
            bus = slot(path)
        except (OSError,ValueError):
            continue
        if bus:
            name = label or f'Atlas {key[:6]}'
            if name in result:
                name += ' '+key[:6]
            result[name] = (POOL,bus)
        for plugin in ('Atlas', 'Planar'):
            if (path.parent/(plugin+'.dll')).is_file():
                name = label or f'{plugin} {key[:6]}'
                if name in result:
                    name = f'{name} {key[:6]} {plugin}'
                result[name] = SOURCES[plugin]+'_'+key
    return result


class Reader:
    def __init__(self, name, channel=None):
        self.channel = channel or SOURCES[name]
        self.mapping,index = self.channel if isinstance(self.channel,tuple) else (self.channel,0)
        self.offset = index*LAYOUT.size
        k = c.WinDLL('kernel32')
        k.OpenFileMappingW.restype = k.MapViewOfFile.restype = c.c_void_p
        k.GetTickCount.restype = c.c_uint32
        self.k, self.name, self.address = k, name, None

    def read(self):
        if not self.address:
            handle = self.k.OpenFileMappingW(4, False, self.mapping)
            if not handle:
                return None
            try:
                self.address = self.k.MapViewOfFile(c.c_void_p(handle), 4, 0, 0, self.offset+LAYOUT.size)
            finally:
                self.k.CloseHandle(c.c_void_p(handle))
            if not self.address:
                return None
        addr = self.address+self.offset
        seq = c.c_uint32.from_address(addr)
        for _ in range(3):
            first = seq.value
            if first & 1:
                continue
            raw = c.string_at(addr, LAYOUT.size)
            if first == seq.value == struct.unpack_from('<I', raw)[0]:
                frame = decode(raw, self.k.GetTickCount())
                if not frame:
                    self.close()
                return frame
        return None

    def close(self):
        if self.address:
            self.k.UnmapViewOfFile(c.c_void_p(self.address))
            self.address = None


def band_label(i):
    # DSP uses floor(log1000(f / 20) * 87), clipping the outer edges.
    edge = lambda j: 20 * 1000 ** (j / (BANDS - 1))
    if i == 0:
        return f'< {edge(1):.1f} Hz'
    if i == BANDS - 1:
        return '≥ 20 kHz'
    return f'{edge(i):.1f}–{edge(i+1):.1f} Hz'


def follow(active, current, pinned=None):
    """Stay with a playing source across brief sounds from other outputs."""
    if pinned:
        return pinned if pinned in active else None
    audible = {name:max(f.levels) for name,f in active.items() if max(f.levels)>1e-7}
    return current if current in audible else max(audible, key=audible.get, default=None)
