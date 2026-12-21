"""Cut single contacts from the local sound library. No music or voices.
Usage: python Tools/Footsteps.py <sound-folder> [--out Art/Sound]
Requires NumPy, SciPy and soundfile. Playback gain is handled by FAnzuMedia.
"""
from pathlib import Path
from functools import lru_cache
import argparse

import numpy as np
import soundfile as sf
from scipy import signal

RATE = 44100
parser = argparse.ArgumentParser()
parser.add_argument("sound", type=Path)
parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[1]/"Art/Sound")
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)


@lru_cache(None)
def load(name):
    a, rate = sf.read(args.sound / (name+".ogg"), always_2d=True)
    if rate != RATE:
        raise ValueError((name, rate))
    return a.mean(axis=1)


def cut(name, peak, duration, low=64, high=14500, lead=.016):
    start = round(RATE*(peak-lead))
    y = load(name)[start:start+round(RATE*duration)].copy()
    y = signal.sosfilt(signal.butter(2, (low, high), btype="band", fs=RATE, output="sos"), y)
    ramp = np.clip(np.arange(len(y))/(RATE*.003), 0, 1)
    fade = np.clip(np.arange(len(y))[::-1]/(RATE*.064), 0, 1)
    y *= np.sin(ramp*np.pi*.5)**2*np.sin(fade*np.pi*.5)**2
    return y / np.max(abs(y))


def layer(a, b, seconds, level):
    start = round(RATE*seconds)
    n = min(len(b), len(a)-start)
    a[start:start+n] += level*b[:n]
    return a


def save(name, index, y):
    # Break up low-end buildup in rapid strides. The shoeless transient
    # is skin and cloth, without the thick bass of a rubber sole.
    if name.startswith("sock"):
        y = signal.sosfilt(signal.butter(2, 285, btype="highpass", fs=RATE, output="sos"), y)
    elif name != "water":
        y = signal.sosfilt(signal.butter(2, 115, btype="highpass", fs=RATE, output="sos"), y)
    # Match the loudest 25 ms, while leaving headroom for overlapping tails.
    env = signal.fftconvolve(y*y, np.ones(1102)/1102, mode="valid")
    y *= min(.097/np.sqrt(env.max()), .39/np.max(abs(y)))
    sf.write(args.out / f"step_{name}_{index}.wav", y, RATE, subtype="PCM_16")


for i in range(4):
    for run in (0, 1):
        suffix = "run" if run else "walk"
        span = .192 if run else .238
        tap = cut("tl010" if run else "tl009",
                  ([.709, 2.145, 2.903, 4.393], [.413, 1.16, 1.53, 2.307])[run][i], span, 135)
        hard = cut("tl002" if run else "tl001",
                   ([.81, 1.665, 3.348, 4.21], [.303, .584, 1.173, 1.774])[run][i], span, 255, 13000)
        sole = cut("tl004" if run else "tl003",
                   ([.872, 1.716, 2.615, 3.458], [.398, .795, 1.583, 2.38])[run][i], span, 69, 5600)
        soft = cut("cld004" if run else "cld003",
                   ([.631, 1.078, 1.966, 2.395], [.39, .93, 1.46, 1.992])[run][i], span, 87, 2850, .064)
        # Heel strikes first, then the ball of the foot. Shorten roll on the run.
        # Keep the tip's narrow attack separate from the softer sole.
        tip = signal.resample_poly(tap, 5, 7)
        tip = signal.sosfilt(signal.butter(1, 950, btype="highpass", fs=RATE, output="sos"), tip)
        heel = layer(np.zeros_like(tap), tip/np.max(abs(tip)), .002, .79)
        layer(heel, tap, .001, .28)
        layer(heel, hard, .002, .31)
        layer(heel, sole, (.041 if run else .063)+i*.002, .26)
        loafer = layer(sole.copy(), hard, .006, .16)
        layer(loafer, soft, .005, .30)
        # Shoeless contact: the heel cushions first, the broad forefoot
        # pats down slightly later, then the cloth slides a few millimetres.
        skin = cut("cld006" if run else "cld002",
                   ([.728, 1.334, 1.916, 2.529], [.44, .724, 1.007, 1.55])[run][i], span, 95, 3650, .024)
        heel_pad = signal.sosfilt(signal.butter(2, 640, fs=RATE, output="sos"), skin)
        palm = signal.sosfilt(signal.butter(1, (350, 4600), btype="band", fs=RATE, output="sos"), skin)
        palm *= np.exp(-np.maximum(0, np.arange(len(skin))/RATE-.024)*34)
        bare = layer(.28*heel_pad, palm/np.max(abs(palm)), (.023 if run else .042)+.002*i, .49)
        layer(bare, soft, .002, .60)
        # A short wooden board impulse, plus soft blade contact and soil
        # on lawns. Keep footwear transients recognisable on each surface.
        blades = cut("tl008" if run else "tl007",
                     ([1.036, 1.876, 2.732, 3.589], [.36, .666, 1.201, 1.513])[run][i],
                     span, 550, 8800, .027)
        earth = cut("tl006", [.338, 1.039, 1.749, 2.444][i], span, 150, 2800)
        board = cut("to004", [.398, 1.189, 1.978, 2.778][i], span, 185, 2400)
        for shoe, y in (("heel", heel), ("loafer", loafer), ("sock", bare)):
            name = shoe+"_"+suffix
            save(name, i, y.copy())
            wood = signal.sosfilt(signal.butter(1, 4650, fs=RATE, output="sos"), y)
            layer(wood, board, .009, .12 if shoe == "sock" else .53)
            layer(wood, wood.copy(), .017+i*.0007, .16)
            layer(wood, wood.copy(), .032, -.075)
            save(name+"_wood", i, wood)
            grass = signal.sosfilt(signal.butter(2, 1900, fs=RATE, output="sos"), y)
            layer(grass, earth, .006, .17 if shoe=="sock" else .44)
            layer(grass, blades, .003, .37 if shoe=="sock" else .59)
            save(name+"_grass", i, grass)
    drops = cut("tl013", [.292, .649, 1.442, 2.366][i], .184, 490, 12500)
    t = np.arange(len(drops))/RATE
    save("water", i, drops*np.exp(-12*t))
