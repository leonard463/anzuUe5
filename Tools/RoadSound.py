"""Render MIT Engine Sound Synth with the project's engine layouts. Requires NumPy and Node 24."""
import argparse
import json
import shutil
import struct
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

RATE = 24000


def colour(signal, rate, low, high):
    freq = np.fft.rfftfreq(len(signal), 1 / rate)
    bass = 1 / np.sqrt(1 + (low / np.maximum(.01, freq))**6)
    treble = 1 / np.sqrt(1 + (freq / high)**16)
    detail = np.interp(freq, [0, 60, 160, 410, 1100, 3100, 6700, 12000],
                       [.71, .72, .97, 1.37, 1.88, 1.58, 1.12, .8])
    band = np.fft.rfft(signal)
    band[0] = 0
    return np.fft.irfft(band * bass * treble * detail, len(signal))


def periodic(x, frames):
    overlap = min(round(.21 * RATE), frames // 5)
    a, b = x[:overlap], x[frames:frames + overlap]
    f = .5 - .5 * np.cos(np.linspace(0., np.pi, overlap))
    corr = np.clip(np.dot(a, b) / np.sqrt((a @ a) * (b @ b) + 1e-15), -.25, 1.)
    gain = np.sqrt(1 - 2 * f * (1 - f) * (1 - corr))
    loop = x[:frames].copy()
    loop[:overlap] = (a * f + b * (1 - f)) / gain
    return (loop - loop.mean()) / (loop.std() + 1.e-12)


def align(signal, count, reference):
    # Register crank angle across the two loads and neighbouring speeds.
    t = (np.arange(512)[None, :] / 512 + np.arange(count)[:, None]) * (len(signal) / count)
    mean = np.interp(t, np.arange(len(signal)), signal, period=len(signal)).mean(axis=0)
    if reference is not None:
        corr = np.fft.irfft(np.fft.rfft(mean) * np.fft.rfft(reference).conjugate())
        shift = corr.argmax()
        signal = np.roll(signal, -round(shift * len(signal) / (512 * count)))
        mean = np.roll(mean, -shift)
    return signal, mean


def effects():
    rng = np.random.default_rng(774)
    def strike(at, pitch, decay, level):
        t = np.maximum(0., time - at)
        return level * (-np.expm1(-2200*t)) * np.exp(-t/decay) * (
            np.sin(2*np.pi*pitch*t) + .43*np.sin(2*np.pi*1.59*pitch*t)
            + .24*np.sin(2*np.pi*2.33*pitch*t) + .17*rng.normal(size=len(t))*np.exp(-140*t))
    time = np.arange(round(RATE*.36)) / RATE
    latch = strike(.007, 427, .018, .64) + strike(.057, 182, .032, .94) + strike(.087, 631, .018, .3)
    shut = strike(.004, 215, .03, .65) + strike(.021, 68, .062, 1.6) + strike(.033, 104, .053, .9) + strike(.036, 473, .025, .44)
    for x in (latch, shut):
        y = colour(x, RATE, 42, 4100)
        y *= np.minimum(1., np.minimum(time, time[-1]-time)*200)
        yield y * .60 / max(abs(y))
    time = np.arange(round(RATE*.74)) / RATE
    turn = 2*np.pi*(4.2*time+9.4*time*time)
    motion = 2*np.pi*(183*time+226*time*time) + 2.4*np.sin(turn)
    y = (.08*np.sin(motion)+.032*np.sin(2.02*motion)+.13*np.sin(turn*8))*(.68+.32*np.sin(turn))
    y *= np.minimum(1.,time*45) * np.clip((.49-time)*7, 0., 1.)
    yield y + strike(.004, 255, .024, .23)+strike(.313, 91, .056, .39)+strike(.389, 84, .059, .3)
    time = np.arange(2*RATE)/RATE
    phase = 2*np.pi*188*time + .45*np.sin(10*np.pi*time)
    yield .144*np.sin(phase)+.07*np.sin(2*phase)+.034*np.sin(phase*5)+.018*np.sin(phase*9)


def write_pcm(stream, x):
    if not np.all(np.isfinite(x)) or x.std() < .004 or abs(x).max() > 1:
        raise ValueError('Invalid note')
    stream.write(np.rint(30000*x).astype('<i2').tobytes())


def convert(source, out):
    groups = json.loads((source / 'notes.json').read_text())
    if [g['id'] for g in groups] != ['Kei','Hybrid','Grand','Touring','Supra','GTB','SF26','RB22']:
        raise ValueError('Unexpected engine order')
    out.mkdir(parents=True, exist_ok=True)
    with (out / 'Motors.bank').open('wb') as stream:
        stream.write(b'ANZ2')
        for curve in effects():
            stream.write(struct.pack('<i', len(curve)))
            write_pcm(stream, curve)
        for g in groups:
            assert len(g['rows']) == 8
            previous = None
            for j, note in enumerate(g['rows']):
                size = note['size']
                count = note['cycles']
                stream.write(struct.pack('<iii', note['rpm'], count, size))
                for layer in (0, 1):
                    x = np.fromfile(source / f"{g['id']}-{j}-{layer}.f32", '<f4')
                    y = colour(x, RATE*2, 28, 6900 if g['limit'] > 7500 else 5600)[::2]
                    wave = periodic(y[int(.43*RATE):], size)
                    wave, template = align(wave, count, previous)
                    if not layer:
                        previous = template
                    clip = np.tanh(wave * .182)
                    if abs(clip[0] - clip[-1]) > np.max(abs(np.diff(clip))) + 1e-5:
                        raise ValueError('Non-periodic note')
                    write_pcm(stream, clip)
    print('Motor bank:', (out / 'Motors.bank').stat().st_size, 'bytes')


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--source', type=Path)
    p.add_argument('--out', type=Path, default=Path(__file__).resolve().parents[1] / 'Content/AnzuData/Engines')
    args = p.parse_args()
    if args.source:
        convert(args.source, args.out)
    else:
        base = Path(__file__).resolve().parent / 'EngineSynth'
        with TemporaryDirectory() as temp:
            subprocess.run([shutil.which('node') or 'node', '--permission', '--allow-fs-read=.',
                            '--allow-fs-write=' + temp, 'Render.mjs', temp], cwd=base, check=True)
            convert(Path(temp), args.out)
