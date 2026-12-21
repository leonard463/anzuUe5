// Digital waveguide network (DWG) for the exhaust system.
//
// Every duct section is a pair of fractional delay lines carrying the right-
// and left-going pressure waves. Sections meet at scattering junctions where
// pressure is continuous and volume flow is conserved; each port's admittance
// is Y = A / (ρc), so only area ratios matter. Ends are a cylinder valve
// (closed: rigid, open: partly absorbing, source of the exhaust pulses) and
// the open tailpipe (frequency-dependent reflection, radiation filter).
//
// Everything is allocated in build(); process() allocates nothing.

const TAU = Math.PI * 2;
const clamp = (x, a, b) => (x < a ? a : x > b ? b : x);

class Tube {
  constructor(sr, length, area, maxLength) {
    this.len = length; this.area = area;
    this.n = Math.ceil(maxLength / 250 * sr) + 4; // ≥ length at the slowest sound speed
    this.fw = new Float32Array(this.n); this.bw = new Float32Array(this.n);
    this.w = 0; this.dF = 4; this.dB = 4; this.tF = 4; this.tB = 4;
    this.fOut = 0; this.bOut = 0; this.fIn = 0; this.bIn = 0;
    this.lpF = 0; this.lpB = 0; this.g = 1; this.k = 1; this.lossy = 0;
  }
  // Waves travel at c + U downstream and c - U upstream.
  setSpeed(c, u, sr, maxStep) {
    this.tF = clamp(this.len / (c + u) * sr, 2, this.n - 3);
    this.tB = clamp(this.len / Math.max(50, c - u) * sr, 2, this.n - 3);
    // Wall friction and heat conduction: loss grows with length and frequency
    // and falls with diameter.
    const d = Math.sqrt(this.area / Math.PI) * 2;
    const fc = clamp(5200 * d / 0.05 / Math.sqrt(1 + this.len), 500, sr * 0.45);
    this.k = 1 - Math.exp(-TAU * fc * (this.lossy ? 1 - this.lossy : 1) / sr);
    this.g = Math.exp(-0.035 * this.len / d * 0.05);
    this.maxStep = maxStep;
  }
  read() {
    // Rate-limited delay change: no zipper, no pitch jumps.
    this.dF += clamp(this.tF - this.dF, -this.maxStep, this.maxStep);
    this.dB += clamp(this.tB - this.dB, -this.maxStep, this.maxStep);
    const n = this.n;
    let r = this.w - this.dF; if (r < 0) r += n;
    let i = r | 0, f = r - i, j = i + 1 < n ? i + 1 : 0;
    const a = this.fw[i] + (this.fw[j] - this.fw[i]) * f;
    r = this.w - this.dB; if (r < 0) r += n;
    i = r | 0; f = r - i; j = i + 1 < n ? i + 1 : 0;
    const b = this.bw[i] + (this.bw[j] - this.bw[i]) * f;
    this.lpF += (a - this.lpF) * this.k; this.lpB += (b - this.lpB) * this.k;
    this.fOut = this.lpF * this.g; this.bOut = this.lpB * this.g;
  }
  write() {
    this.fw[this.w] = this.fIn + 1e-20; this.bw[this.w] = this.bIn + 1e-20;
    this.w = this.w + 1 < this.n ? this.w + 1 : 0;
  }
}

// N-port junction. ports: [tube, end] with end 0 = left end (wave enters the
// tube going right), 1 = right end. An optional source pressure is injected.
class Junction {
  constructor(ports) {
    this.tubes = ports.map(p => p[0]); this.ends = new Int8Array(ports.map(p => p[1]));
    this.y = new Float64Array(this.tubes.length); this.src = 0;
    this.update();
  }
  update() { let s = 0; for (let i = 0; i < this.tubes.length; i++) { this.y[i] = this.tubes[i].area; s += this.y[i]; } this.ysum = s; }
  run() {
    const t = this.tubes, e = this.ends, y = this.y;
    let acc = 0;
    for (let i = 0; i < t.length; i++) acc += y[i] * (e[i] ? t[i].fOut : t[i].bOut);
    const p = 2 * acc / this.ysum + this.src;
    for (let i = 0; i < t.length; i++) {
      if (e[i]) t[i].bIn = p - t[i].fOut; else t[i].fIn = p - t[i].bOut;
    }
    this.p = p;
  }
}

// Muffler layouts: sections [length m, area ratio, extra loss] in series.
// Expansion chambers reflect at their area steps and give the transmission
// loss pattern of a real chamber muffler.
const MUFFLERS = {
  stock: [[0.12, 1, 0], [0.32, 9, 0.25], [0.08, 1, 0], [0.24, 7, 0.25], [0.1, 1, 0]],
  sport: [[0.15, 1, 0], [0.38, 4, 0.35], [0.12, 1, 0]],
  straight: [[0.5, 1.3, 0.55]],
  race: [[0.2, 1, 0]],
  // two-stroke expansion chamber: diffuser cones, belly, baffle cone, stinger; its
  // reflected suction and plug waves are what make a tuned 2T scream on the pipe
  expansion: [[0.18, 1.6, 0], [0.16, 3.2, 0], [0.22, 5.5, 0], [0.14, 3, 0], [0.1, 1.4, 0], [0.22, 0.45, 0], [0.18, 1.5, 0.3]],
  valved: 'valved',
};

export class ExhaustNetwork {
  /*
   * cfg: { sr, cylinders: [{ cyl, bank, len }], primaryD, collectorLen, pipeLen, pipeD,
   *        dual, cross: 'none'|'x'|'h', resonator: { len } | null, helmholtz: { f } | null,
   *        muffler: key of MUFFLERS, tailLen, tailD }
   */
  constructor(cfg) {
    const sr = cfg.sr;
    this.sr = sr;
    const A = d => Math.PI * d * d / 4;
    const maxL = 4;
    const tube = (l, a) => { const t = new Tube(sr, l, a, Math.max(l * 1.6, 0.05)); this.tubes.push(t); return t; };
    this.tubes = []; this.junctions = [];
    const aP = A(cfg.primaryD), aPipe = A(cfg.pipeD), aTail = A(cfg.tailD);
    const nb = cfg.dual ? 2 : 1;
    // primaries, one per cylinder; left end = exhaust valve
    this.prim = new Map();
    const banks = Array.from({ length: nb }, () => []);
    for (const c of cfg.cylinders) {
      const t = tube(clamp(c.len, 0.1, maxL), aP);
      this.prim.set(c.cyl, t);
      banks[cfg.dual ? c.bank : 0].push(t);
    }
    this.valveTubes = [...this.prim.values()]; this.valveCyl = Int32Array.from(this.prim.keys());
    this.primByCyl = []; for (const [c, t] of this.prim) this.primByCyl[c] = t;
    this.valveR = new Float64Array(64); this.valveSrc = new Float64Array(64);
    // collector → mid pipe per bank
    const mids = banks.map(b => {
      const coll = tube(cfg.collectorLen, aP * Math.max(1, b.length) * 0.55);
      this.junctions.push(new Junction([...b.map(t => [t, 1]), [coll, 0]]));
      this.collJ = this.collJ || []; this.collJ.push(this.junctions[this.junctions.length - 1]);
      let up = coll;
      if (cfg.turbine) {
        // Turbine housing: a narrow, lossy passage that smooths sharp pulses.
        const tb = tube(0.18, aPipe * 0.3);
        tb.lossy = 0.55;
        this.junctions.push(new Junction([[coll, 1], [tb, 0]]));
        up = tb;
      }
      const pipe = tube(cfg.pipeLen * 0.5, aPipe);
      this.junctions.push(new Junction([[up, 1], [pipe, 0]]));
      return pipe;
    });
    // crossover between banks
    let ends = mids;
    if (nb === 2 && cfg.cross === 'x') {
      const a = tube(cfg.pipeLen * 0.5, aPipe), b = tube(cfg.pipeLen * 0.5 * 1.03, aPipe);
      this.junctions.push(new Junction([[mids[0], 1], [mids[1], 1], [a, 0], [b, 0]]));
      ends = [a, b];
    } else if (nb === 2 && cfg.cross === 'h') {
      const a = tube(cfg.pipeLen * 0.5, aPipe), b = tube(cfg.pipeLen * 0.5 * 1.03, aPipe);
      const bal = tube(0.28, aPipe * 0.8);
      this.junctions.push(new Junction([[mids[0], 1], [a, 0], [bal, 0]]));
      this.junctions.push(new Junction([[mids[1], 1], [b, 0], [bal, 1]]));
      ends = [a, b];
    } else if (nb === 2) {
      const a = tube(cfg.pipeLen * 0.5, aPipe), b = tube(cfg.pipeLen * 0.5 * 1.03, aPipe);
      this.junctions.push(new Junction([[mids[0], 1], [a, 0]]), new Junction([[mids[1], 1], [b, 0]]));
      ends = [a, b];
    }
    // resonator (quarter-wave side branch, closed end) and Helmholtz resonator
    // (neck + cavity), then the muffler and the tailpipe, per exit
    this.closed = []; this.tails = []; this.valved = [];
    ends.forEach((pipe, k) => {
      let cur = pipe;
      if (cfg.resonator && cfg.resonator.len > 0) {
        const nxt = tube(0.25, aPipe), br = tube(cfg.resonator.len, aPipe * 0.7);
        this.junctions.push(new Junction([[cur, 1], [nxt, 0], [br, 0]]));
        this.closed.push(br); cur = nxt;
      }
      if (cfg.helmholtz && cfg.helmholtz.f > 0) {
        // f = c/(2π) √(An / (V Ln)), with a 6 cm neck of 0.3·A and V = Ac·Lc
        const c = 520, an = aPipe * 0.3, ln = 0.06, ac = aPipe * 6;
        const lc = clamp(an / (ln * ac) * Math.pow(c / (TAU * cfg.helmholtz.f), 2), 0.03, 1.2);
        const nxt = tube(0.2, aPipe), neck = tube(ln, an), cav = tube(lc, ac);
        this.junctions.push(new Junction([[cur, 1], [nxt, 0], [neck, 0]]));
        this.junctions.push(new Junction([[neck, 1], [cav, 0]]));
        this.closed.push(cav); cur = nxt;
      }
      const layout = MUFFLERS[cfg.muffler] || MUFFLERS.sport;
      if (layout === 'valved') {
        // chamber path and a straight bypass behind a flap: the flap opening
        // scales the bypass area seen by the split and merge junctions
        const ch1 = tube(0.1, aPipe), ch = tube(0.4, aPipe * 6), ch2 = tube(0.1, aPipe);
        const by = tube(0.6, aPipe), out = tube(0.12, aPipe);
        this.junctions.push(new Junction([[cur, 1], [ch1, 0], [by, 0]]));
        this.junctions.push(new Junction([[ch1, 1], [ch, 0]]), new Junction([[ch, 1], [ch2, 0]]));
        this.junctions.push(new Junction([[ch2, 1], [by, 1], [out, 0]]));
        this.valved.push({ by, area: aPipe, js: [this.junctions[this.junctions.length - 4], this.junctions[this.junctions.length - 1]] });
        cur = out;
      } else {
        for (const [len, ratio] of layout) {
          const t = tube(len, aPipe * ratio);
          this.junctions.push(new Junction([[cur, 1], [t, 0]]));
          cur = t;
        }
      }
      const tail = tube(cfg.tailLen, aTail);
      this.junctions.push(new Junction([[cur, 1], [tail, 0]]));
      this.tails.push({ t: tail, lp: 0, prevU: 0, out: 0 });
    });
    this.tailK = 1 - Math.exp(-TAU * clamp(0.45 * 520 / (Math.PI * cfg.tailD), 400, sr * 0.45) / sr);
    this.rad = cfg.radiation ?? 0.86; // leaky differentiator: far-field pressure ∝ ω at low frequencies
    this.setState(520, 20, 1);
  }

  // c: speed of sound (m/s), u: mean flow speed (m/s), flap: valved-muffler flap 0..1
  setState(c, u, flap) {
    const step = 0.02; // samples of delay change per sample: bounded rate
    for (let i = 0; i < this.tubes.length; i++) { const t = this.tubes[i]; t.setSpeed(c, u * Math.min(1, 0.0012 / t.area), this.sr, step); }
    for (let i = 0; i < this.valved.length; i++) {
      const v = this.valved[i];
      v.by.area = v.area * (0.02 + 0.98 * flap);
      v.js[0].update(); v.js[1].update();
    }
  }

  // Valve end reflection for one cylinder: open area ratio a (0 closed .. ~1).
  setValve(cyl, a) { this.valveR[cyl] = (1 - a) / (1 + a); }
  inject(cyl, p) { this.valveSrc[cyl] += p; }

  // One sample. Returns nothing; read this.tails[k].out.
  process(collectorNoise, otherNoise = collectorNoise) {
    const tubes = this.tubes;
    for (let i = 0; i < tubes.length; i++) tubes[i].read();
    const vt = this.valveTubes, vc = this.valveCyl;
    for (let i = 0; i < vt.length; i++) {
      const t = vt[i], cyl = vc[i];
      t.fIn = this.valveR[cyl] * t.bOut + this.valveSrc[cyl];
      this.valveSrc[cyl] = 0;
    }
    this.collJ[0].src = collectorNoise;
    if (this.collJ.length > 1) this.collJ[1].src = otherNoise;
    const js = this.junctions;
    for (let i = 0; i < js.length; i++) js[i].run();
    for (let i = 0; i < this.closed.length; i++) this.closed[i].bIn = this.closed[i].fOut; // rigid end
    for (let i = 0; i < this.tails.length; i++) {
      const tl = this.tails[i];
      const t = tl.t;
      // Open end: low frequencies reflect inverted, high frequencies radiate.
      tl.lp += (t.fOut - tl.lp) * this.tailK;
      t.bIn = -0.96 * tl.lp;
      // Far-field pressure ∝ d/dt of the end volume velocity.
      const u = t.fOut - t.bIn;
      tl.out = u - this.rad * tl.prevU; tl.prevU = u;
    }
    for (let i = 0; i < tubes.length; i++) tubes[i].write();
  }
}

export const MUFFLER_TYPES = Object.keys(MUFFLERS);
