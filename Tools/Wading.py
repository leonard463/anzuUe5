"""Bake shallow splashes and deeper strides from the same water recording as Footsteps.py.
Usage: python Tools/Wading.py <sound-folder> [--out Art/Sound]
"""
from pathlib import Path
import argparse

import numpy as np
from scipy import signal
import soundfile as sf

parser = argparse.ArgumentParser()
parser.add_argument("sound", type=Path)
parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[1] / "Art/Sound")
args = parser.parse_args()
args.out.mkdir(exist_ok=True, parents=True)
audio, rate = sf.read(args.sound / "tl013.ogg", always_2d=True)
if rate != 44100:
    raise ValueError(rate)
water = audio.mean(axis=1)


def cut(at, length, speed, low, high):
    t = np.arange(round(length * rate)) / rate
    raw = np.interp((at + speed * t) * rate, np.arange(len(water)), water)
    band = signal.butter(2, [low, high], fs=rate, btype="bandpass", output="sos")
    part = signal.sosfilt(band, raw)
    part *= np.minimum(1, t / .004) * np.minimum(1, t[::-1] / .057)
    return part / np.std(part)


def stride(take, deep):
    # Let the foot push a low surge ahead of the brighter breaking surface.
    duration = .49 if deep else .356
    t = np.arange(round(duration * rate)) / rate
    y = np.zeros_like(t)

    def layer(delay, sound, gain):
        start = round(delay * rate)
        y[start:start+len(sound)] += gain * sound

    push = [1.423, 2.347, 1.871, 2.158][take]
    attack = [.274, .632, 2.162, 1.896][take]
    rate_scale = [.96, 1.04, .92, 1.01][take]
    layer(0, cut(push, .26 if deep else .16, (.74 if deep else .98)*rate_scale, 115, 1250),
          .85 if deep else .38)
    layer(.012 if deep else .002, cut(attack, .155, rate_scale, 510, 11200), .46 if deep else .87)
    # Stagger the trailing wash and small returning droplets between strides.
    layer(.074 + take*.006, cut([.7, 1.53, 2.44, .36][take], duration-.11,
                                 (.79 if deep else 1.07)*rate_scale, 220, 5200), .46 if deep else .29)
    layer(.167 + take*.013, cut([1.008, 2.165, .278, .623][take], .132, 1.13, 1200, 9600), .19)
    y *= np.exp(-t*(3.8 if deep else 5.2)) * np.minimum(1, t[::-1]/.06)
    # Match short-term level across takes while leaving space for overlapping tails.
    window = round(.025 * rate)
    peak = np.sqrt(signal.fftconvolve(y*y, np.ones(window)/window, mode="valid").max())
    y *= min(.085 / peak, .34 / np.abs(y).max())
    name = "deep" if deep else "shallow"
    sf.write(args.out / f"wade_{name}_{take}.wav", y, rate, subtype="PCM_16")


for i in range(4):
    stride(i, False)
    stride(i, True)
