"""Adds sounds to data/sound/sounds.bin and sounds_lo.bin.

    python tools/add_sounds.py <wav dir>

Each wav is named "<sound name>__<n>.wav" (e.g. mob.wolf.bark__0.wav); every
file becomes one variant of that sound. The packs hold 8-bit signed mono PCM,
the full one at 22050 Hz and the low-memory one at 11025 Hz, with the index
sorted by name (the game looks names up with a binary search).

The packs as shipped are kept in tools/sounds_orig_backup.bin and
tools/sounds_lo_orig_backup.bin, and every run starts from them, so running
it again replaces the added sounds instead of doubling them.
"""
import os, sys, struct, wave, shutil
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAGIC = 0x4753434D
PACKS = (('sounds.bin', 'sounds_orig_backup.bin', 22050),
         ('sounds_lo.bin', 'sounds_lo_orig_backup.bin', 11025))
MAX_SEC = {'mob.enderdragon.end': 5.0, 'mob.enderdragon.growl': 3.0,
           'mob.ghast.death': 3.0, 'mob.wither.idle': 2.5}
DEFAULT_MAX = 2.0


def read_pack(path):
    d = open(path, 'rb').read()
    magic, count, pcm_bytes, rate = struct.unpack('<4I', d[:16])
    assert magic == MAGIC
    pcm = d[16 + count * 32:]
    out = []
    for i in range(count):
        e = d[16 + i * 32:16 + i * 32 + 32]
        name = e[:24].split(b'\0')[0].decode()
        off, frames = struct.unpack('<2I', e[24:])
        out.append((name, pcm[off:off + frames]))
    return out, rate


def write_pack(path, entries, rate):
    entries = sorted(entries, key=lambda e: e[0].encode())
    index, pcm = b'', b''
    for name, data in entries:
        assert len(name) < 24, name
        index += name.encode().ljust(24, b'\0') + struct.pack('<2I', len(pcm), len(data))
        pcm += data
    with open(path, 'wb') as f:
        f.write(struct.pack('<4I', MAGIC, len(entries), len(pcm), rate) + index + pcm)


def load_wav(path, name, rate):
    with wave.open(path) as w:
        assert w.getsampwidth() == 2 and w.getnchannels() == 1
        src_rate = w.getframerate()
        a = np.frombuffer(w.readframes(w.getnframes()), dtype='<i2').astype(np.float32)
    nz = np.nonzero(np.abs(a) > 300)[0]          # trim silence at both ends
    if len(nz):
        a = a[max(0, nz[0] - 50):nz[-1] + 200]
    a = a[:int(MAX_SEC.get(name, DEFAULT_MAX) * src_rate)]
    fade = min(len(a), src_rate // 50)            # 20 ms fade out after a cut
    if fade:
        a[-fade:] *= np.linspace(1, 0, fade)
    if rate != src_rate:
        n = int(len(a) * rate / src_rate)
        a = np.interp(np.linspace(0, len(a) - 1, n), np.arange(len(a)), a)
    return np.clip(np.round(a / 256.0), -128, 127).astype(np.int8).tobytes()


def main():
    wav_dir = sys.argv[1]
    files = sorted(f for f in os.listdir(wav_dir) if f.endswith('.wav') and '__' in f)
    for pack, backup, rate in PACKS:
        p = os.path.join(ROOT, 'data', 'sound', pack)
        b = os.path.join(ROOT, 'tools', backup)
        if not os.path.exists(b):
            shutil.copyfile(p, b)
        entries, r = read_pack(b)
        assert r == rate
        have = {n for n, _ in entries}
        added = set()
        for f in files:
            name = f.split('__')[0]
            if name in have:
                continue          # never replace a sound the game already had
            entries.append((name, load_wav(os.path.join(wav_dir, f), name, rate)))
            added.add(name)
        write_pack(p, entries, rate)
        print(pack, len(entries), 'entries,', len(added), 'new names,',
              os.path.getsize(p) // 1024, 'KB')


if __name__ == '__main__':
    main()
