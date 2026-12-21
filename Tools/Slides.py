"""Build the slide layers from the local step recordings using NumPy, SciPy and SoundFile."""
from pathlib import Path
from functools import lru_cache
import argparse
import numpy as np
import soundfile as sf
from scipy import signal

RATE = 44100
T = np.arange(round(.875 * RATE)) / RATE
SPEED = 1 - .53 * T / .85
FLOORS = ("paving", "wood", "grass")
SHOES = ("heel", "loafer", "sock")
parser = argparse.ArgumentParser()
parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1] / "Art/Sound")
parser.add_argument("--out", type=Path)
args = parser.parse_args()
out = args.out or args.source
out.mkdir(parents=True, exist_ok=True)


@lru_cache(None)
def recording(name, take):
    wave, rate = sf.read(args.source / f"step_{name}_{take}.wav")
    if rate != RATE or wave.ndim != 1 or len(wave) < .16*RATE:
        raise ValueError((name, take))
    return wave


def unit(y):
    return y / max(1e-9, np.sqrt(np.mean(y*y)))


def band(y, lo, hi):
    b = signal.butter(2, (lo, hi), fs=RATE, btype="bandpass", output="sos")
    return unit(signal.sosfilt(b, y))


def ramp(t):
    return np.sin(np.clip(t, 0, 1) * np.pi / 2)**2


def grains(name, rng, duration, gap, lo, hi):
    y = np.zeros_like(T)
    start = 0
    while start < len(T):
        speed = SPEED[start]
        source = recording(name, rng.integers(4))
        width = round(RATE * duration * rng.uniform(.68, 1.38))
        rate = rng.uniform(.81, 1.23) * (.38 + .62*speed)
        offset = rng.uniform(.008, .079) * RATE
        part = np.interp(offset+np.arange(width)*rate, np.arange(len(source)), source, right=0.)
        part = np.tanh(.64*unit(part))*np.hanning(width)*rng.uniform(.48, 1.)
        n = min(width, len(y)-start)
        y[start:start+n] += part[:n]
        start += max(1, round(RATE * gap * rng.uniform(.37, 1.57) / speed))
    return band(y, lo, hi)


def insert(y, source, delay, strength):
    j = round(delay*RATE)
    n = min(len(source), len(y)-j)
    y[j:j+n] += strength*source[:n]


def friction(shoe, floor, take, rng):
    name = shoe + "_run" + ("" if floor=="paving" else "_"+floor)
    strike = recording(name, take+1)
    cloth = grains("sock_walk", rng, .059, .009, 360, 4100)
    if shoe=="heel":
        sole = grains("heel_run", rng, .019, .0037, 1100, 10600)
        sole += .39*grains("heel_walk", rng, .008, .021, 1900, 8800)
    elif shoe=="loafer":
        sole = grains("loafer_run", rng, .037, .006, 240, 4200)
        sweep = 445 + 471*SPEED + 22*np.sin(T*82) + 7*np.sin(T*416)
        grab = np.exp(-((T-.147)/.045)**2) + .58*np.exp(-((T-.517)/.066)**2)
        sole += .31*np.sin(np.cumsum(sweep)*2*np.pi/RATE)*grab
    else:
        sole = .77*cloth + .37*grains("sock_run", rng, .036, .005, 560, 2800)
    if floor=="grass":
        blades = grains("sock_run_grass", rng, .032, .006, 880, 8400)
        leaves = grains("loafer_walk_grass", rng, .063, .039, 460, 5500)
        track = .44*band(sole, 300, 4100) + .84*blades + .52*leaves
    elif floor=="wood":
        board = grains("loafer_run_wood", rng, .052, .011, 190, 1420)
        track = .69*sole + (.19 if shoe=="sock" else .47)*board + .4*cloth
        insert(track, track.copy(), .015, .16)
        insert(track, track.copy(), .028, -.092)
    else:
        grit = grains("heel_walk", rng, .007, .0021, 1650, 12300)
        track = .82*sole + (.16 if shoe=="sock" else .42)*grit + .29*cloth
    track = band(track, 320 if shoe=="sock" else 140, 5850 if shoe=="sock" else 13700)
    y = track * ramp(T/.057) * (.78+.22*SPEED)
    insert(y, unit(strike), .004, .62 if shoe=="heel" else .46)
    insert(y, unit(recording(name, 3-take)), .697, .25 if shoe=="sock" else .31)
    return y


def spray(floor, take, rng):
    mist = grains("water", rng, .022, .0025, 1200, 12500)
    drops = grains("water", rng, .039, .012, 490, 7000)
    y = .67*mist + .74*drops
    if floor=="grass":
        y = .73*band(y, 410, 4600) + .61*grains("sock_walk_grass", rng, .05, .015, 640, 6100)
    elif floor=="wood":
        y = band(y, 600, 7800)
    for i, at in enumerate((.011, .093, .214, .455, .674)):
        insert(y, unit(recording("water", (take+i)%4)), at+rng.uniform(0, .017), .55*SPEED[round(at*RATE)])
    return y


for f, floor in enumerate(FLOORS):
    for i, name in enumerate((*SHOES, "water")):
        for take in range(2):
            rng = np.random.default_rng(7403 + 100*f + 10*i + take)
            y = spray(floor, take, rng) if name=="water" else friction(name, floor, take, rng)
            y *= ramp(T/.012)*ramp((.875-T)/.167)*SPEED**.73
            peak = np.sqrt(signal.fftconvolve(y*y, np.ones(1102)/1102, mode="valid").max())
            y *= min(.076/peak, .342/np.max(np.abs(y)))
            assert np.isfinite(y).all() and abs(y[0])+abs(y[-1])<.00001
            sf.write(out / f"slide_{name}_{floor}_{take}.wav", y, RATE, subtype="PCM_16")
