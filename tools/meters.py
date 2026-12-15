"""Read-only client for the 88-band Auto Snap meter ABI on Windows x64."""
import ctypes as c
import math
import struct
from typing import NamedTuple

SOURCES = {
    'Atlas': r'Global\StackOverdrive_Atlas_1',
    'Planar': r'Global\StackOverdrive_Planar_1',
    'H3 Studio': r'Global\QCYH3AutoSnap_9807ad_Meters',
    'HE 8.1': r'Global\HE400seAutoSnap_81c9b8_Meters',
}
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


class Reader:
    def __init__(self, name):
        k = c.WinDLL('kernel32')
        k.OpenFileMappingW.restype = k.MapViewOfFile.restype = c.c_void_p
        k.GetTickCount.restype = c.c_uint32
        self.k, self.name, self.address = k, name, None

    def read(self):
        if not self.address:
            handle = self.k.OpenFileMappingW(4, False, SOURCES[self.name])
            if not handle:
                return None
            try:
                self.address = self.k.MapViewOfFile(c.c_void_p(handle), 4, 0, 0, LAYOUT.size)
            finally:
                self.k.CloseHandle(c.c_void_p(handle))
            if not self.address:
                return None
        seq = c.c_uint32.from_address(self.address)
        for _ in range(3):
            first = seq.value
            if first & 1:
                continue
            raw = c.string_at(self.address, LAYOUT.size)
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
