"""Bake original tileable surface fields for the Anzu UE import. Requires NumPy only."""
from pathlib import Path
import argparse
import shutil
import struct
import zlib

import numpy as np

ROOT = Path(__file__).resolve().parents[1] / 'Art' / 'Surfaces'
N = 2048
TAU = np.float32(2 * np.pi)
U = np.arange(N, dtype=np.float32)[None, :] / N
V = U.T


def write(name, *channels):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))

    b = np.empty((N, N, len(channels)), dtype=np.uint8)
    for i, channel in enumerate(channels):
        b[:, :, i] = np.rint(np.clip(channel, 0, 1) * 255)
    rows = np.zeros((N, 1 + N * len(channels)), dtype=np.uint8)
    rows[:, 1:] = b.reshape(N, -1)
    header = struct.pack('>2I5B', N, N, 8, 2 if len(channels) == 3 else 6, 0, 0, 0)
    file = ROOT / (name + '.png')
    file.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(rows.tobytes(), 2)) + chunk(b'IEND', b''))
    print(f'{name:16s} {N}x{N}  {file.stat().st_size / (1<<20):.2f} MiB', flush=True)


def noise(rng, x, y=None):
    y = y or x
    def axis(n):
        t = np.arange(N, dtype=np.float32) * (n / N)
        a = t.astype(np.int32)
        t -= a
        return a, (a + 1) % n, t*t*(3 - 2*t)
    a, b, k = axis(x)
    c, d, q = axis(y)
    base = rng.standard_normal((y, x), dtype=np.float32)
    cols = base[:, a] * (1-k) + base[:, b] * k
    return cols[c] * (1-q[:, None]) + cols[d] * q[:, None]


def derivatives(h):
    return tuple((np.roll(h, 1, axis) - np.roll(h, -1, axis)) * .5 for axis in (1, 0))


def normal(name, h):
    x, y = derivatives(h)
    d = .5 / np.sqrt(1 + x*x + y*y)
    write(name, .5 + d*x, .5 - d*y, .5 + d)
    return x*d, -y*d


def fabric():
    rng = np.random.default_rng(341)
    warp = TAU * U * 112 + .23 * noise(rng, 78, 9)
    weft = TAU * V * 96 + .24 * noise(rng, 12, 68)
    a, b = np.cos(warp), np.cos(weft)
    cross = np.sin(.5*warp) * np.sin(.5*weft)
    tuft = .07 * (noise(rng, 40, 875) + noise(rng, 1001, 54))
    h = .53*(a + b) + .55*cross + tuft + .032*noise(rng, 1071)
    nx, ny = normal('0025', h * 1.42)
    write('0026', .5 + .17*h, .5 + ny, .5 - .11*h, .5 + nx)
    trowel = .42*noise(rng, 13, 7) + .22*noise(rng, 95, 30)
    fine = noise(rng, 490) + .75*noise(rng, 1000)
    pit = np.maximum(noise(rng, 318) - 1.5, 0)
    lime = .81*trowel + .28*fine - .85*pit
    nx, ny = normal('0036', lime * 1.06)
    write('0037', .5 + lime*.16, .5 + ny, .5 - .108*lime, .5 + nx)


def finish(name, h, tone, roughness):
    x, y = derivatives(h)
    write(name, .5 + x, .5 + y, .5 + roughness, .5 + tone)


def surfaces():
    rng = np.random.default_rng(84052)
    grain = noise(rng, 900)
    speck = noise(rng, 383)
    cloud = noise(rng, 19)
    pores = np.maximum(noise(rng, 215) - 1.27, 0) + .51*np.maximum(speck - 1.6, 0)
    aggregate = .48*speck + .32*grain - 1.55*pores
    finish('Mineral', aggregate*.55, .13*aggregate + .048*cloud, .144*speck + .12*pores)
    nap = .20*noise(rng, 205) + .39*speck + .24*grain
    finish('Glaze', nap*.48, .054*nap + .042*cloud, .157*nap + .058*noise(rng, 36, 14))
    satin = noise(rng, 13, 790)
    scratches = np.maximum(noise(rng, 21, 421) - 1.65, 0)
    scuff = .27*satin - scratches + .09*grain
    finish('Satin', scuff*.82, scuff*.145, satin*.165 + scratches*.28 + .082*noise(rng, 16))
    wake = .28*noise(rng, 10, 31) + .077*noise(rng, 19, 86)
    ray = np.sin(TAU*V*226 + wake * 4)
    fibre = noise(rng, 81, 924) + .32*ray
    h = .18*fibre - .43*np.maximum(noise(rng, 65, 468) - 1.18, 0) + .045*grain
    finish('Timber', h*1.18, h*.31 - .067*wake, h*.24 + .067*noise(rng, 31, 190))
    leaf = .32*noise(rng, 84, 154) + .11*speck - .18*pores
    normal('LeafFilm', leaf * 1.33)


def ripples():
    rng = np.random.default_rng(65413)
    phase = noise(rng, 6, 4)
    h = 3.53 * noise(rng, 14, 24) + 1.68 * noise(rng, 46, 23)
    for x, y, amplitude in ((19, 34, .80), (63, -31, .49), (124, 77, .19), (-38, 146, .093)):
        h += amplitude*np.sin((x*U+y*V)*TAU+phase*2.8+.85*noise(rng, 12))
    h += .24*noise(rng, 92, 107) + .069*noise(rng, 349)
    normal('Ripple', h * 2.95)


def nylon(rng=None):
    if rng is None:
        rng = np.random.default_rng(809)
    u = 100*U+.026*noise(rng,126,21)+.011*noise(rng,249)
    v = 120*V+.027*noise(rng,18,120)+.012*noise(rng,219)
    twist = .61*noise(rng,1355,212)+.22*noise(rng,1821)+.28*np.sin(TAU*(3*u+v))
    leg = np.abs(u-np.rint(u))-(.235-.105*np.cos(TAU*(v+.12)))
    loop = np.exp(-np.square(leg/.137))
    neck = np.cos(TAU*(v+.12))*.5+.5
    stitch = loop*(.76+.21*neck)+.075*np.cos(TAU*u)+.039*np.sin(TAU*(2*v+.31*np.cos(TAU*u)))
    variation = noise(rng,95,15)+.42*noise(rng,18,18)
    dx,dy = derivatives(3.8*stitch+.15*twist)
    glint_rng = np.random.default_rng(12613)
    dots = noise(glint_rng,75,87)+.18*noise(glint_rng,174,161)
    luster = np.clip((dots-1.12)*1.8,0,1)**2
    cover = .5+.70*(stitch-stitch.mean())+.032*variation+.028*twist
    write('AnzuJersey',.5+dx*.42,.5+dy*.42,cover,luster)


def textiles():
    rng = np.random.default_rng(809)
    def bake(name, yarn, fibre, dye):
        dx, dy = derivatives(6.4*yarn + .41*fibre)
        write(name, .5+dx*.56, .5+dy*.56, .5+.52*(yarn-yarn.mean())+.10*dye+.049*fibre,
              .5-.25*(yarn-yarn.mean())+.09*dye+.108*fibre)
    nylon(rng)
    u = 144*U+.023*noise(rng,157,21)
    v = 144*V+.022*noise(rng,25,171)
    warp = np.cos(TAU*u)
    weft = np.cos(TAU*v)
    fibre = .48*noise(rng,1491,187)+.46*noise(rng,186,1319)+.33*noise(rng,1941)
    dye = noise(rng,43,41)+.52*noise(rng,9,168)
    for name,over in [('AnzuPoplin',np.cos(.5*TAU*u)*np.cos(.5*TAU*v)),
                      ('AnzuTwill',np.sin(TAU*(u-v+.5)/4))]:
        face = np.tanh(4*over)
        relief = .25*(warp+weft+(warp-weft)*face)+.17*np.abs(over)
        bake(name,relief,fibre,dye)


def prepare(unity):
    ROOT.mkdir(parents=True, exist_ok=True)
    if unity:
        source = unity / 'Assets' / 'Resources' / 'Local'
        for suffix in ('.jpg', '-normal.jpg', '-mask.png'):
            name = 'wood_table_001' + suffix
            shutil.copyfile(source / name, ROOT / name)
    fabric()
    textiles()
    surfaces()
    ripples()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--unity', type=Path, help='Original Unity project. Omit to keep existing local scans.')
    prepare(parser.parse_args().unity)
