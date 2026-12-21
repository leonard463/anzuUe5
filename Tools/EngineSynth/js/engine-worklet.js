/*
 * Engine Sound Synth — AudioWorklet DSP core.
 *
 * The engine is NOT built from recordings. Every combustion event is a short
 * pressure pulse with a pitched body and a turbulent attack.
 * Events are scheduled on the audio clock from a continuous cycle
 * phase, in firing order, with per-bank pitch, per-cylinder header delays and
 * random jitter. The pulse trains then run through an exhaust waveguide
 * (comb), oversampled tanh distortion and rpm-driven EQ. Separate stems are
 * produced for engine block, exhaust, intake, turbo, supercharger,
 * transmission and pops/backfire.
 *
 * The same file runs in realtime (AudioContext) and offline export
 * (OfflineAudioContext). It also loads in Node for tests (no registerProcessor).
 */
import { ExhaustNetwork } from './dsp/waveguide.js';
import { CylinderBank } from './dsp/cylinder.js';
import { applyCharacter } from './profiles/character.js';

const TAU = Math.PI * 2;
// Engine orders measured during acceleration, idle and lift (docs/calibration.md).
// Columns are multiples of crank frequency. Rows are relative amplitudes,
// interpolated by RPM. Phase offsets are synthetic, shared between rows.
const TONE_PROFILES = {
  coyote: {
    layout: 'V8cross', rpm: [4100, 4800, 5500, 6300],
    idle: [[2.5, 3, 3.5, 4, 6.5, 7, 7.5, 8, 10.5, 11, 12, 17],
           [9, 12, 21, 86, 11, 14, 14, 25, 12, 10, 9, 7]],
    coast: [[1, 1.5, 2.5, 3, 3.5, 5, 7, 7.5, 8, 10, 12],
            [15, 54, 46, 26, 18, 12, 19, 34, 20, 12, 11]],
    valveGain: 0.14, idleGain: 0.30, coastGain: 0.52, idleLP: 320, coastLP: 1550, detail: 0.13,
    idleFlow: [280, 0.19], coastFlow: [1040, 0.41],
    idleMode: [310, 2.7, 0.32],
    // Collector frequency, Q and residual gains at idle / drive / coast.
    rumble: [245, 1.65, 0.49, 2.1, 4.7],
    rasp: [1560, 0.46],
    jet: 0.6, // share of tailpipe-jet flow noise vs port/collector flow noise
    orders: [1.5, 2.5, 3, 3.5, 5, 6, 6.5, 7, 7.5, 8, 8.5, 9, 10, 12],
    levels: [[21,72,17,25,6,7,8,19,26,15,9,12,10,7], [29,66,15,12,13,10,18,14,20,15,15,19,11,6],
             [36,58,6,8,12,14,21,14,16,23,21,21,18,7], [36,51,9,11,16,17,20,17,17,30,26,15,10,5]],
  },
  f136: {
    layout: 'V8flat', rpm: [1800, 2800, 4100, 5600],
    idle: [[4, 8, 12, 16, 20, 24, 28, 32, 36, 40],
           [12, 24, 60, 16, 21, 25, 10, 11, 8, 6]],
    coast: [[2, 3, 4, 5, 6, 8, 10, 12], [39, 11, 44, 13, 31, 18, 13, 12]],
    valveGain: 1.75, idleGain: 0.145, coastGain: 0.34, idleLP: 4800, coastLP: 4600, detail: 1.4,
    idleFlow: [2600, 0.155], coastFlow: [1830, 0.30],
    idleMode: [980, 4, 0.22],
    rumble: [740, 1.8, 0.24, 1.25, 1.75],
    rasp: [1860, 0.7],
    jet: 0.15,
    flap: true,
    orders: [4, 6, 8, 10, 12],
    levels: [[24,23,81,16,23], [63,11,64,12,17], [59,8,68,8,14], [43,27,66,6,20]],
  },
  ej257: {
    layout: 'B4', rpm: [2900, 3400, 4100, 4900],
    idle: [[2, 4, 6, 8, 9, 10, 11, 12, 13, 14],
           [6, 9, 32, 15, 11, 70, 18, 51, 19, 6]],
    coast: [[1, 1.5, 2, 2.5, 3, 4, 6, 8], [5, 9, 88, 10, 17, 23, 6, 4]],
    valveGain: 0.87, idleGain: 0.153, coastGain: 0.50, idleLP: 380, coastLP: 1200, detail: 0.28,
    idleMode: [153, 13, 3.65],
    rumble: [155, 2, 0.33, 0.85, 3.75],
    rasp: [1560, 0.58],
    jet: 0.5,
    idleFlow: [1610, 0.072], coastFlow: [1420, 0.26],
    orders: [2, 2.5, 3, 4, 6, 8, 10, 12, 18, 20],
    levels: [[75,16,11,51,18,12,14,8,4,4], [94,7,12,17,12,7,8,6,4,4],
             [85,11,6,20,23,16,16,8,7,8], [95,4,3,13,8,8,6,6,9,10]],
  },
};

function cycleTable(orders, levels) {
  const table = new Float32Array(1025);
  for (let j = 0; j < levels.length; j++) {
    const order = orders[j];
    for (let i = 0; i < 1024; i++) {
      table[i] += levels[j] * 0.01 * Math.sin(TAU * order * i / 512 + order * order * 0.73);
    }
  }
  table[1024] = table[0];
  return table;
}

// Harmonic groups. Low orders follow the crank rigidly (phase-locked, slow
// level changes); mid and high orders carry more of the cycle-to-cycle
// scatter of combustion and gas flow. [max order, amp sigma (ln), phase sigma (rad),
// cycles per variant crossfade]
const GROUPS = [[4.01, 0.06, 0.05, 3], [9.01, 0.2, 0.42, 1], [99, 0.34, 1.0, 0.5]];
const VARIANTS = 6;

// Deterministic set of working-cycle variants per group. The order levels were
// measured as mean dB, so each order keeps its geometric-mean amplitude over the
// set: the long-term dB spectrum stays calibrated while successive cycles differ.
function variantBank(orders, levels, seed) {
  let s = seed >>> 0 || 1;
  const uni = () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return (s + 0.5) / 4294967296; };
  const gauss = () => Math.sqrt(-2 * Math.log(uni())) * Math.cos(TAU * uni());
  const bank = GROUPS.map(() => Array.from({ length: VARIANTS }, () => new Float32Array(1025)));
  for (let j = 0; j < orders.length; j++) {
    const order = orders[j];
    const g = GROUPS.findIndex(x => order < x[0]);
    const [, aS, pS] = GROUPS[g];
    const amps = Array.from({ length: VARIANTS }, () => Math.exp(aS * gauss()));
    const norm = Math.exp(amps.reduce((a, x) => a + Math.log(x), 0) / VARIANTS);
    for (let v = 0; v < VARIANTS; v++) {
      const amp = levels[j] * 0.01 * amps[v] / norm;
      const ph = order * order * 0.73 + pS * gauss();
      const table = bank[g][v];
      for (let i = 0; i < 1024; i++) table[i] += amp * Math.sin(TAU * order * i / 512 + ph);
    }
  }
  for (const group of bank) for (const table of group) table[1024] = table[0];
  return bank;
}

// Build once at module load, outside the audio callback.
for (const [key, profile] of Object.entries(TONE_PROFILES)) {
  profile.tables = profile.levels.map(row => cycleTable(profile.orders, row));
  profile.idleTable = cycleTable(...profile.idle);
  profile.coastTable = cycleTable(...profile.coast);
  const seed = key.length * 7919;
  profile.banks = profile.levels.map((row, i) => variantBank(profile.orders, row, seed + i * 101));
  profile.idleBank = variantBank(...profile.idle, seed + 17);
  profile.coastBank = variantBank(...profile.coast, seed + 29);
}

// Expected correlation between two variants of a group (phase scatter only).
const GROUP_RHO = GROUPS.map(g => Math.exp(-g[2] * g[2]));
// Sum of all groups, each crossfading between its current and next variant.
// `gain` already contains the power-preserving crossfade normalization.
function sampleBank(bank, phase, cur, nxt, w, gain) {
  let y = 0;
  for (let g = 0; g < 3; g++) {
    const a = sampleCycle(bank[g][cur[g]], phase);
    y += gain[g] * (a + w[g] * (sampleCycle(bank[g][nxt[g]], phase) - a));
  }
  return y;
}

// Idle collector mode [Hz, Q, pulse gain, turbulence gain, burn scatter].
// Tuned for the firing cadence and runner layout, not a resampled engine note.
const IDLE_VOICING = {
  I4: [122, 1.6, 0.48, 0.42, 1.35], I5: [128, 1.5, 0.53, 0.34, 1.25],
  I6: [142, 1.8, 0.46, 0.4, 1.15], B4: [155, 1.7, 0.24, 0.68, 1.15],
  B6: [148, 1.6, 0.45, 0.35, 1.2], V8cross: [104, 1.3, 0.58, 0.27, 1.3],
  V8flat: [206, 1.7, 0.28, 0.72, 1.12], V10: [172, 1.8, 0.46, 0.32, 1.16],
  V12: [164, 1.6, 0.49, 0.29, 1.1], VT45: [89, 1.1, 0.5, 0.48, 1.12],
  R2: [112, 1.25, 0.65, 0.4, 1.5], R4: [194, 1.5, 0.52, 0.36, 1.42],
  S1T2: [187, 1.55, 0.53, 0.55, 1.18],
};

// Idle speed governor modes: [disturbance (rpm), damping, natural freq (Hz), idle offset (rpm), burn scatter ×]
const IDLE_MODES = {
  stock: [7, 0.45, 1.1, 0, 1],
  warm: [3.5, 0.6, 1.3, 0, 0.8],
  rough: [16, 0.3, 0.9, 0, 1.45],
  cam: [26, 0.22, 0.62, 120, 1.9],
  cold: [11, 0.4, 1.0, 260, 1.25],
};

function sampleCycle(table, phase) {
  const i = phase | 0;
  return table[i] + (phase - i) * (table[i + 1] - table[i]);
}
const OUT = 0.55; // output headroom
const STEMS = ['engine', 'exhaust', 'intake', 'turbo', 'supercharger', 'transmission', 'pops', 'chassis'];

const clamp = (x, a, b) => (x < a ? a : x > b ? b : x);
const strengthOf = (cv) => clamp(cv, 0, 1.5);
const smoothstep = (a, b, x) => { const t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
const dbToGain = (d) => Math.pow(10, d / 20);
const parseNums = (s) => String(s == null ? '' : s).split(/[^0-9.+-]+/).filter(Boolean).map(Number).filter((x) => Number.isFinite(x));

function curve(t, type, k, table) {
  t = clamp(t, 0, 1);
  switch (type) {
    case 'pow': return Math.pow(t, k > 0 ? k : 1);
    case 'smooth': return t * t * (3 - 2 * t);
    case 'smoother': return t * t * t * (t * (t * 6 - 15) + 10);
    case 'exp': { const kk = k || 1; return (Math.exp(kk * t) - 1) / (Math.exp(kk) - 1); }
    case 'table': {
      const tb = table && table.length > 1 ? table : [0, 1];
      const x = t * (tb.length - 1); const i = Math.min(tb.length - 2, x | 0); const f = x - i;
      return tb[i] + (tb[i + 1] - tb[i]) * f;
    }
    default: return t;
  }
}

class Rng {
  constructor(seed) { this.s = (seed >>> 0) || 0x9e3779b9; }
  next() { let x = this.s; x ^= x << 13; x >>>= 0; x ^= x >>> 17; x ^= x << 5; x >>>= 0; this.s = x; return x / 4294967296; }
  bi() { return this.next() * 2 - 1; }
}

class Biquad {
  constructor() { this.b0 = 1; this.b1 = 0; this.b2 = 0; this.a1 = 0; this.a2 = 0; this.z1 = 0; this.z2 = 0; }
  set(type, f, q, gainDb, sr) {
    f = clamp(f, 10, sr * 0.45); q = Math.max(0.05, q || 0.707);
    const w = TAU * f / sr, cw = Math.cos(w), sw = Math.sin(w), A = Math.pow(10, (gainDb || 0) / 40), al = sw / (2 * q);
    let b0, b1, b2, a0, a1, a2;
    switch (type) {
      case 'lp': b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      case 'hp': b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      case 'bp': b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      case 'peak': b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break;
      case 'lowshelf': { const s = 2 * Math.sqrt(A) * al;
        b0 = A * ((A + 1) - (A - 1) * cw + s); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - s);
        a0 = (A + 1) + (A - 1) * cw + s; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - s; break; }
      case 'highshelf': { const s = 2 * Math.sqrt(A) * al;
        b0 = A * ((A + 1) + (A - 1) * cw + s); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - s);
        a0 = (A + 1) - (A - 1) * cw + s; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - s; break; }
      default: b0 = 1; b1 = 0; b2 = 0; a0 = 1; a1 = 0; a2 = 0;
    }
    this.b0 = b0 / a0; this.b1 = b1 / a0; this.b2 = b2 / a0; this.a1 = a1 / a0; this.a2 = a2 / a0;
    return this;
  }
  run(x) {
    const y = this.b0 * x + this.z1;
    this.z1 = this.b1 * x - this.a1 * y + this.z2;
    this.z2 = this.b2 * x - this.a2 * y;
    return y;
  }
  reset() { this.z1 = this.z2 = 0; }
}

/* Feedback comb with fractional delay + one-pole damping in the loop:
 * a crude exhaust-pipe waveguide (round trip = 2L / c). */
class Comb {
  constructor(len) { this.buf = new Float32Array(len); this.w = 0; this.lp = 0; this.d = 100; }
  run(x, dTarget, fb, lpc) {
    this.d += (dTarget - this.d) * 0.002;
    const L = this.buf.length;
    let rp = this.w - this.d; while (rp < 0) rp += L;
    const i = rp | 0, fr = rp - i;
    const a = this.buf[i], b = this.buf[i + 1 < L ? i + 1 : 0];
    this.lp += (a + (b - a) * fr - this.lp) * lpc;
    const y = x + fb * this.lp + 1e-20;
    this.buf[this.w] = y; this.w = this.w + 1 < L ? this.w + 1 : 0;
    return y;
  }
}

/* tanh waveshaper with linear-interpolated oversampling + 4th-order Butterworth decimation filter. */
class Shaper {
  constructor() { this.prev = 0; this.l1 = new Biquad(); this.l2 = new Biquad(); this.F = 1; }
  setup(F, sr) {
    this.F = F | 0 || 1;
    const fs = sr * this.F;
    this.l1.set('lp', sr * 0.43, 0.5412, 0, fs);
    this.l2.set('lp', sr * 0.43, 1.3066, 0, fs);
  }
  run(x, drive, asym) {
    const ta = Math.tanh(asym), F = this.F;
    if (F === 1) return Math.tanh(drive * x + asym) - ta;
    let y = 0; const p = this.prev, dx = (x - p) / F;
    for (let j = 1; j <= F; j++) y = this.l2.run(this.l1.run(Math.tanh(drive * (p + dx * j) + asym) - ta));
    this.prev = x;
    return y;
  }
}

class Voice {
  constructor() { this.active = false; this.t = 0; this.ph = 0; this.f0 = 50; this.fd = 0; this.sm = 0; this.env = 1; this.dm = 0; this.amp = 1; this.len = 0; this.fade = 1; this.att = 1; this.bank = 0; this.clk = 0; this.cm = 0; }
}
class Burst { // one pop: a pressure pulse (unburnt fuel igniting in the pipe) + a sharp broadband crack
  constructor() { this.active = false; this.t = 0; this.delay = 0; this.kind = 0; this.amp = 0; this.D = 1; this.low = 1; this.crack = 0; this.cm = 0; this.len = 0; this.side = 0; }
}

class EngineDSP {
  constructor(sr, opts = {}) {
    this.sr = sr; this.invSr = 1 / sr;
    this.P = {};
    this.rng = new Rng(opts.seed || 1234567);
    // Per-voice noise consumption varies with header delay and overlap.
    // Keep that randomness out of ignition timing and the other stems.
    this.pipeRng = new Rng((opts.seed || 1234567) ^ 0x5ca1ab1e);
    // Texture randomness (cycle variants, group levels, governor) has its own stream.
    this.texRng = new Rng((opts.seed || 1234567) ^ 0x7e57c0de);
    this.vCur = new Int32Array([0, 1, 2]); this.vNxt = new Int32Array([3, 4, 5]); this.vW = new Float64Array(3);
    this.gGain = new Float64Array([1, 1, 1]); this.gTarget = new Float64Array([1, 1, 1]);
    this.gSlow = new Float64Array(3); this.gFast = new Float64Array(3);
    this.slotQ = new Float64Array(17).fill(1); this.resid = new Float64Array(33);
    this.charge = new Float64Array(33);
    this.chargeRng = new Rng((opts.seed || 1234567) ^ 0x37a25b9);
    this.crankVel = 0;
    this.flowPulse = 0;
    this.flowEnv = 0;
    this.govX = 0; this.govV = 0; this.govD = 0;
    this.voices = Array.from({ length: 64 }, () => new Voice());
    this.bursts = Array.from({ length: 24 }, () => new Burst());
    this.rpmS = opts.rpm || 800; this.thrS = opts.throttle || 0; this.prevThrT = this.thrS;
    this.slowLoad = this.thrS; this.extLoad = null; this.mapP = 0.3 + 0.7 * this.thrS;
    this.ph = 0; this.nextEv = 0;
    this.blockHit = 0; this.rock = 0; this.draw = 0; this.drawLP = 0;
    this.orderMotion = 0;
    this.orderLevel = 0;
    this.orderEnvelope = 0;
    this.burnDrift = 0; this.crankRipple = 0; this.release = 0; this.flap = 0;
    this.pulseShape = 0; this.shapeTarget = 0; this.pressureDrift = 0;
    this.frame = 0;
    this.timeline = (opts.timeline || []).slice().sort((a, b) => a.time - b.time); this.tl = 0;
    this.gear = opts.gear == null ? 0 : opts.gear;
    this.boost = 0; this.bovEnv = 0; this.bovAtt = 0; this.bovAmp = 0; this.flPh = 0; this.flRate = 18;
    this.clunk = 0; this.clPh = 0;
    this.lashLevel = 0; this.popPan = 0;
    this.limPh = 0; this.trem = 1; this.wasCut = false;
    this.liftArm = 0; this.mechEnv = 0; this.knockImp = 0;
    this.injLift = 0;
    this.valveEnv = 0;
    this.idleWeight = 0;
    this.idlePower = 0; this.idleMean = 0;
    this.bitePower = 0; this.exPower = 0;
    // Combustion state (1 = firing, ~0 = fuel cut), wall-film fuel, unburnt
    // fuel in the exhaust and exhaust gas temperature (0..1 ≈ 300..900 °C).
    this.microEnv = 0; this.microSide = 0; this.comb = 1; this.cutT = 0; this.cutting = false; this.film = 0.3; this.fuelAcc = 0; this.egt = 0.35;
    this.cq = 0; this.popRing = 0; this.injEnv = 0; this.rattleEnv = 0; this.rattleKick = 0; this.hangImp = 0; this.beltEnv = 0; this.prevBlockRpm = this.rpmS;
    this.altPh = 0; this.chPh = 0; this.fpPh = 0; this.fpPh2 = 0; this.beltPh = 0; this.beltFm = 0;
    this.scrPh = 0; this.tPh = 0; this.tPh2 = 0; this.scPh = 0; this.trPh = 0; this.trPh2 = 0;
    this.status = { rpm: 0, boost: 0, t: 0, lim: false };
    const combLen = Math.ceil(sr * 0.06) + 4;
    this.combA = new Comb(combLen); this.combB = new Comb(combLen); this.combP = new Comb(combLen);
    this.runnerA = new Comb(combLen); this.runnerB = new Comb(combLen);
    this.combA2 = new Comb(combLen * 2); this.combB2 = new Comb(combLen * 2); this.exW = 0; this.exWT = 0; this.exWTarget = 0;
    this.popChain = 0;
    this.shA = new Shaper(); this.shB = new Shaper();
    const bq = () => new Biquad();
    this.f = {
      blockDC: bq(), mounts: bq(), preA: bq(), preB: bq(),
      blockRise: bq(), drawRise: bq(), portLP_A: bq(), portLP_B: bq(),
      knockLP: bq(), caseLP: bq(), intakeLP: bq(),
      idlePortA: bq(), idlePortB: bq(), idleTailA: bq(), idleTailB: bq(),
      biteL: bq(), biteR: bq(),
      closedA: bq(), closedB: bq(), breath: bq(), breathLP: bq(), grain: bq(), grainT: bq(), micro: bq(), idleMode: bq(), idleLP: bq(),
      rumble: bq(), rumbleLP: bq(), ringA: bq(), ringB: bq(),
      rasp: bq(), raspLP: bq(), outletA: bq(), outletB: bq(),
      portA: bq(), portB: bq(), flowA: bq(), flowB: bq(), airbox: bq(), blockMode: bq(),
      clkA: bq(), clkB: bq(), engLP: bq(), engLP2: bq(), mech: bq(), knock: bq(),
      nzA: bq(), nzB: bq(), pkA: bq(), pkB: bq(), loA: bq(), loB: bq(), mufA: bq(), mufB: bq(), mufA2: bq(), mufB2: bq(),
      resA: bq(), resB: bq(), hsA: bq(), hsB: bq(), expA: bq(), expB: bq(), dcA: bq(), dcB: bq(),
      intN: bq(), intH: bq(), intLP: bq(), whoosh: bq(), bov: bq(), bovHP: bq(), sc: bq(), popBP: bq(), popHP: bq(), bangLP: bq(), popMuf: bq(), popLow: bq(), clunkLP: bq(), bodyA: bq(), bodyB: bq(), scrBP: bq(),
      inj: bq(), chain: bq(), rattle: bq(), rattle2: bq(), hang: bq(), hang2: bq(), pump: bq(), belt: bq(),
    };
    this.setParams(opts.params || {});
    if (opts.boost != null) this.boost = opts.boost;
  }

  // raw: parameters as set; P: after the character section (identical when it is neutral)
  setParams(obj) { this.raw = Object.assign(this.raw || {}, obj); this.P = applyCharacter(this.raw); this.dirty = true; }

  num(key, def) { const v = this.P[key]; const n = typeof v === 'number' ? v : parseFloat(v); return Number.isFinite(n) ? n : def; }
  bool(key) { const v = this.P[key]; return v === true || v === 'true' || v === 1; }

  rebuild() {
    this.dirty = false;
    const P = this.P, sr = this.sr;
    const rotary = this.bool('engine.rotary');
    const strokes = this.num('engine.strokes', 4) === 2 ? 2 : 4;
    let cyl = Math.max(1, Math.round(this.num('engine.cylinders', 8)));
    // A dash separates cylinder IDs. Other lists can contain signed values.
    let order = parseNums(String(P['engine.firingOrder'] || '').replace(/-/g, ' ')).map(Math.round).filter(x => x >= 1);
    if (!order.length) order = Array.from({ length: cyl }, (_, i) => i + 1);
    const n = order.length;
    cyl = Math.max(cyl, ...order);
    const cycleDeg = rotary || strokes === 2 ? 360 : 720;
    let ints = parseNums(P['engine.intervals']).filter((x) => x > 0);
    if (ints.length !== n) ints = new Array(n).fill(cycleDeg / n);
    const sum = ints.reduce((a, b) => a + b, 0);
    ints = ints.map((x) => x * cycleDeg / sum);
    const orderKey = order.join() + ':' + ints.join() + ':' + cycleDeg;
    const changed = this.orderKey !== orderKey;
    this.orderKey = orderKey;
    this.n = n; this.revsPerCycle = cycleDeg / 360;
    const profile = TONE_PROFILES[P['exhaust.profile']];
    this.profile = profile && profile.layout === P['engine.layout'] && cycleDeg === 720 &&
      n === (profile.layout === 'B4' ? 4 : 8) ? profile : null;
    if (this.profile) {
      this.tables = this.profile.tables;
      const [hz, q] = this.profile.idleMode;
      this.f.idleMode.set('bp', hz, q, 0, sr);
      this.f.idleLP.set('lp', hz * 1.45, 0.707, 0, sr);
    }
    this.evPhase = new Float64Array(n + 1); this.evCyl = new Int32Array(n); this.evBank = new Int32Array(n);
    const bankA = new Set(parseNums(P['engine.bankA']).map(Math.round));
    let acc = 0;
    for (let i = 0; i < n; i++) {
      this.evPhase[i] = acc / cycleDeg; acc += ints[i];
      this.evCyl[i] = order[i];
      this.evBank[i] = bankA.size === 0 || bankA.has(order[i]) ? 0 : 1;
    }
    this.evPhase[n] = 1;
    this.dual = Array.prototype.some.call(this.evBank, (b) => b === 1) && Array.prototype.some.call(this.evBank, (b) => b === 0);
    this.buildPhysical(cycleDeg, rotary);
    // per-cylinder header delay (ms) and level variance — deterministic
    const hd = parseNums(P['engine.headerDelays']);
    const spread = this.num('engine.headerSpread', 0);
    const variance = this.num('engine.cylVariance', 0);
    const cl = parseNums(P['engine.cylLevels']);
    const r2 = new Rng(4242);
    this.hdel = new Float64Array(cyl + 1); this.clev = new Float64Array(cyl + 1); this.cpit = new Float64Array(cyl + 1);
    const cylPitch = this.num('engine.cylPitch', 0.3);
    for (let c = 1; c <= cyl; c++) {
      const rv = r2.next(), rl = r2.bi();
      this.hdel[c] = (hd.length >= c ? hd[c - 1] : rv * spread) * 0.001 * sr;
      this.clev[c] = (cl.length >= c ? clamp(cl[c - 1], 0, 3) : 1) * (1 + variance * rl);
      this.cpit[c] = cylPitch * r2.bi();
    }
    if (changed) {
      // Independent crank clock for the intake stroke. It keeps pumping
      // through ignition cuts and never inherits exhaust header delays.
      this.ph = 0; this.nextEv = 0;
      this.charge.fill(0);
      this.idlePower = this.idleMean = 0;
      this.intPhase = 1 - (cycleDeg === 720 ? 405 : 235) / cycleDeg;
      this.intEv = 0;
      while (this.intEv < n && this.evPhase[this.intEv] < this.intPhase) this.intEv++;
      if (this.intEv === n) { this.intPhase--; this.intEv = 0; }
    }
    // exhaust waveguide
    const c = 480; // m/s hot exhaust gas
    const len = clamp(this.num('exhaust.length', 2), 0.2, 6);
    this.dA = clamp(2 * len / c * sr, 2, this.combA.buf.length - 3);
    this.dB = clamp(this.dA * (1 + this.num('exhaust.bankLength', 0) / 100), 2, this.combB.buf.length - 3);
    const diam = clamp(this.num('exhaust.diameter', 60), 25, 130);
    const damp = clamp(this.num('exhaust.damping', 0.4), 0, 1);
    const fcLoop = clamp((900 + 9000 * (1 - damp)) * (diam / 60), 300, sr * 0.45);
    this.lpc = 1 - Math.exp(-TAU * fcLoop / sr);
    const straight = this.bool('exhaust.straight');
    this.fb = -clamp(this.num('exhaust.feedback', 0.5) * (straight ? 1.12 : 1), 0, 0.97);
    this.combNorm = (1 - Math.abs(this.fb) * 0.6) * Math.sqrt(diam / 60);
    this.exNorm = 1;
    const F = this.num('dist.oversample', 4) | 0;
    this.shA.setup(F >= 4 ? 4 : F >= 2 ? 2 : 1, sr); this.shB.setup(this.shA.F, sr);
    const f = this.f;
    // Primary runners and intake cavity have their own dimensions. Their modes
    // stay roughly stationary while successive engine orders sweep through them.
    const size = clamp(Math.sqrt(55 / this.num('engine.basePitch', 55)), 0.62, 1.55);
    const voice = this.idleVoice = IDLE_VOICING[P['engine.layout']] || IDLE_VOICING.I4;
    const portHz = voice[0] * clamp(Math.sqrt(90 / this.num('engine.bore', 90)), 0.8, 1.2);
    f.idlePortA.set('bp', portHz, voice[1], 0, sr);
    f.idlePortB.set('bp', portHz * 1.045, voice[1], 0, sr);
    f.idleTailA.set('lp', portHz * 2.3, 0.68, 0, sr);
    f.idleTailB.set('lp', portHz * 2.3, 0.68, 0, sr);
    // Keep the calibrated collector band and the rising flat-plane
    // harmonics below it. Target the narrower edge above those orders.
    const biteHz = this.profile ? 3250 : clamp(2400 / size, 1850, 3300);
    const biteQ = this.profile ? 1.35 : 0.95;
    f.biteL.set('bp', biteHz, biteQ, 0, sr);
    f.biteR.set('bp', biteHz, biteQ, 0, sr);
    this.runnerDelay = sr * 2 * 0.68 * size / c;
    this.runnerLP = 1 - Math.exp(-TAU * 2200 / sr);
    f.portA.set('bp', 490 / size, 1.9, 0, sr);
    f.portB.set('bp', 515 / size, 1.9, 0, sr);
    f.grain.set('bp', 415 / size, 0.82, 0, sr);
    f.flowA.set('bp', 365 / size, 0.85, 0, sr);
    f.flowB.set('bp', 392 / size, 0.85, 0, sr);
    f.blockMode.set('bp', 780 / size, 2.8, 0, sr);
    // Finite pressure rise in the block and plenum. Keep the low orders
    // while removing the harmonic comb of a discontinuous impulse train.
    f.blockRise.set('lp', 520 / size, 0.65, 0, sr);
    f.drawRise.set('lp', 720 / size, 0.7, 0, sr);
    f.caseLP.set('lp', 4500 / size, 0.66, 0, sr);
    f.intakeLP.set('lp', 4900 / size, 0.65, 0, sr);
    f.portLP_A.set('lp', 440 / size, 0.68, 0, sr);
    f.portLP_B.set('lp', 440 / size, 0.68, 0, sr);
    if (!this.profile) {
      f.rasp.set('bp', 1220 / size, 1.6, 0, sr);
      f.raspLP.set('lp', 2150 / size, 0.68, 0, sr);
    }
    f.mounts.set('bp', 145 / size, 1.15, 0, sr);
    f.airbox.set('bp', this.num('intake.tone', 900) * 0.32, 2.2, 0, sr);
    // Shortened pulses at high rpm can carry a large positive bias into saturation.
    f.preA.set('hp', 25, 0.65, 0, sr); f.preB.set('hp', 25, 0.65, 0, sr);
    f.blockDC.set('hp', 22, 0.707, 0, sr);
    const ct = this.num('engine.clickTone', 2500);
    f.clkA.set('hp', ct, 0.7, 0, sr); f.clkB.set('hp', ct, 0.7, 0, sr);
    f.engLP.set('lp', 1100, 0.7, 0, sr); f.engLP2.set('lp', 2400, 0.6, 0, sr);
    f.mech.set('bp', 5200, 1.4, 0, sr);
    f.knock.set('bp', this.num('engine.knockFreq', 3200), 9, 0, sr);
    f.knockLP.set('lp', 1.65 * this.num('engine.knockFreq', 3200), 0.7, 0, sr);
    const nc = this.num('exhaust.noiseColor', 1800);
    f.nzA.set('bp', nc, 0.8, 0, sr); f.nzB.set('bp', nc * 1.07, 0.8, 0, sr);
    const muf = clamp(this.num('exhaust.muffler', 0.3), 0, 1);
    const mfc = straight ? 16000 : 14000 * Math.pow(0.07, muf);
    f.mufA.set('lp', mfc, 0.6, 0, sr); f.mufB.set('lp', mfc, 0.6, 0, sr);
    f.mufA2.set('peak', 420, 0.8, straight ? 0 : -6 * muf, sr); f.mufB2.set('peak', 420, 0.8, straight ? 0 : -6 * muf, sr);
    this.mufGain = straight ? 1.15 : 1 - 0.45 * muf;
    const rf = this.num('exhaust.resonatorFreq', 180), rg = this.num('exhaust.resonatorGain', 0);
    f.resA.set('peak', rf, 1.6, rg, sr); f.resB.set('peak', rf * 1.03, 1.6, rg, sr);
    f.hsA.set('highshelf', 4500, 0.707, straight ? 4 : 0, sr); f.hsB.set('highshelf', 4500, 0.707, straight ? 4 : 0, sr);
    f.dcA.set('hp', 22, 0.707, 0, sr); f.dcB.set('hp', 22, 0.707, 0, sr);
    f.whoosh.set('bp', 900, 1.2, 0, sr);
    f.bov.set('bp', this.num('turbo.bovTone', 2500), 1.3, 0, sr); f.bovHP.set('hp', 500, 0.7, 0, sr);
    const pt = this.num('pops.tone', 2200);
    f.popBP.set('bp', pt, 1.1, 0, sr); f.popHP.set('hp', 38, 0.7, 0, sr);
    f.bangLP.set('lp', Math.min(sr * 0.45, pt * 3.5), 0.6, 0, sr);
    f.popMuf.set('lp', Math.max(2200, Math.min(6800, sr * 0.45, mfc * 1.6)), 0.6, 0, sr); // pops come out through the same muffler, a bit brighter
    f.popLow.set('peak', 90, 0.8, 4, sr);
    this.popFb = -clamp(Math.max(0.35, Math.abs(this.fb)), 0, 0.8); // the pipe rings after each pop
    const bf = clamp(this.num('engine.basePitch', 50) * 9, 250, 2500); f.bodyA.set('lp', bf, 0.8, 0, sr); f.bodyB.set('lp', bf * 1.05, 0.8, 0, sr); f.clunkLP.set('lp', 600, 0.7, 0, sr);
    f.intLP.set('lp', 500, 0.7, 0, sr);
    // accessories & chassis
    f.inj.set('bp', this.num('acc.injTone', 6500), 3.5, 0, sr);
    f.rattle.set('bp', this.num('vib.rattleTone', 1300), 1.6, 0, sr); f.rattle2.set('hp', 350, 0.7, 0, sr);
    f.hang.set('bp', this.num('vib.hangerTone', 2400), 14, 0, sr); f.hang2.set('bp', this.num('vib.hangerTone', 2400) * 1.53, 10, 0, sr);
    f.pump.set('bp', 2900, 8, 0, sr); f.belt.set('bp', 2300, 6, 0, sr);
    this.tableCurve = parseNums(P['curve.table']);
    this.ratios = parseNums(P['trans.ratios']);
  }

  // Physical exhaust: cylinder blowdown model feeding a waveguide network.
  // Only for 4-stroke piston engines; other engines keep the comb model.
  buildPhysical(cycleDeg, rotary) {
    const P = this.P;
    const want = P['exhaust.model'] === 'dwg';
    if (!want) { this.net = null; this.cyl = null; return; }
    const key = [this.orderKey, rotary, this.evBank.join(), P['exhaust.primaryLen'], P['exhaust.primaryD'], P['exhaust.pipeLen'], P['exhaust.diameter'], P['exhaust.cross'],
      P['exhaust.mufflerType'], P['exhaust.resonatorLen'], P['exhaust.helmholtz'], P['exhaust.tailLen'], P['engine.headerDelays'], P['exhaust.merge'], P['exhaust.radiation'], P['exhaust.primaryLens'], P['turbo.enabled'],
      P['engine.bore'], P['engine.stroke'], P['engine.rod'], P['engine.cr'], P['engine.evo'], P['engine.evDur'], this.sr].join('|');
    if (this.net && this.physKey === key) return;
    this.physKey = key;
    const n = this.n, hd = parseNums(P['engine.headerDelays']);
    const base = clamp(this.num('exhaust.primaryLen', 0.6), 0.15, 2);
    const cyls = [];
    const lens = parseNums(P['exhaust.primaryLens']);
    for (let i = 0; i < n; i++) {
      const c = this.evCyl[i];
      // Explicit primary lengths (m), else header delays (ms) as extra length.
      const len = lens.length >= c ? lens[c - 1] : base + (hd.length >= c ? hd[c - 1] : 0) * 0.08;
      cyls.push({ cyl: c, bank: this.evBank[i], len, angle: this.evPhase[i] * cycleDeg });
    }
    this.cylAngles = cyls;
    const diam = clamp(this.num('exhaust.diameter', 60), 25, 130) / 1000;
    const res = this.num('exhaust.resonatorLen', 0), hz = this.num('exhaust.helmholtz', 0);
    this.net = new ExhaustNetwork({
      sr: this.sr, cylinders: cyls, primaryD: clamp(this.num('exhaust.primaryD', 42), 20, 80) / 1000,
      collectorLen: 0.25, pipeLen: clamp(this.num('exhaust.pipeLen', 1.6), 0.3, 4), pipeD: diam,
      dual: this.dual && !this.bool('exhaust.merge'), cross: P['exhaust.cross'] || 'none',
      resonator: res > 0 ? { len: res } : null, helmholtz: hz > 0 ? { f: hz } : null,
      radiation: clamp(this.num('exhaust.radiation', 0.86), 0, 0.999), turbine: this.bool('turbo.enabled'), muffler: P['exhaust.mufflerType'] || 'sport', tailLen: clamp(this.num('exhaust.tailLen', 0.5), 0.1, 2), tailD: diam,
    });
    this.cyl = new CylinderBank({ bore: this.num('engine.bore', 90), stroke: this.num('engine.stroke', 90),
      // two-stroke ports and rotary peripheral ports open later and shorter, once per 360°
      cr: clamp(this.num('engine.cr', 10.5), 6, 22), evo: this.num('engine.evo', cycleDeg === 720 ? 130 : 95), evDur: this.num('engine.evDur', cycleDeg === 720 ? 245 : 170),
      rod: rotary ? this.num('engine.stroke', 90) * 4 : this.num('engine.rod', 150), cycle: cycleDeg }, Math.max(...this.evCyl));
    this.physCycle = cycleDeg;
    this.prevTh = new Float64Array(this.cyl.count + 1);
    this.cylFuel = new Float64Array(this.cyl.count + 1).fill(1);
    this.cylSpark = new Float64Array(this.cyl.count + 1);
  }

  c(name, t) { return curve(t, this.P['curve.' + name] || 'linear', this.num('curve.' + name + 'K', 1), this.tableCurve); }

  trigger(type, v) {
    switch (type) {
      case 'shift':
        this.clunk = clamp(this.num('trans.clunk', 0.5), 0, 2); this.clPh = 0;
        if (this.rng.next() < this.num('pops.onShift', 0)) this.bang(0.02 + this.rng.next() * 0.03, 0.55);
        if (v != null) this.gear = v;
        break;
      case 'gear': this.gear = v | 0; break;
      case 'bov': this.startBov(v == null ? 1 : v); break;
      case 'backfire': this.backfireSeries(v == null ? 1 : v); break;
      case 'bang': this.bang(0, v == null ? 1 : v); break;
      case 'crackle': for (let i = 0; i < 3; i++) this.crackle(i * 0.06 + this.rng.next() * 0.05); break;
    }
  }

  startBov(amount) {
    if (!this.bool('turbo.enabled') || this.P['turbo.bov'] === 'none') return;
    this.bovAmp = clamp(amount, 0, 1.5); this.bovEnv = 1; this.bovAtt = 0; this.flRate = 22; this.flPh = 0;
  }
  allocBurst() { for (const b of this.bursts) if (!b.active) return b; return null; }
  bang(delaySec, level) { // backfire: big, low, long pressure pulse + crack
    const b = this.allocBurst(); if (!b) return;
    const sr = this.sr, r = this.rng;
    b.active = true; b.kind = 1; b.t = 0; b.delay = Math.max(0, Math.round(delaySec * sr));
    b.amp = level * this.num('pops.bangLevel', 0.7) * (0.65 + 0.35 * r.next());
    b.D = Math.round(sr * (0.006 + 0.007 * r.next())); b.low = 1.25;
    b.crack = 1; b.cm = Math.exp(-1 / (sr * (0.0018 + 0.0025 * r.next())));
    b.len = b.D * 4 + Math.round(sr * 0.012); b.side = r.bi() * 0.5;
  }
  crackle(delaySec, level = 1) { // overrun crackle: short sharp pop
    const b = this.allocBurst(); if (!b) return;
    const sr = this.sr, r = this.rng;
    b.active = true; b.kind = 0; b.t = 0; b.delay = Math.max(0, Math.round(delaySec * sr));
    b.amp = level * this.num('pops.bangLevel', 0.7) * (0.3 + 0.55 * r.next());
    b.D = Math.round(sr * (0.0012 + 0.0028 * r.next())); b.low = 0.55 + 0.4 * r.next();
    b.crack = 1; b.cm = Math.exp(-1 / (sr * (0.0004 + 0.0009 * r.next())));
    b.len = b.D * 4 + Math.round(sr * 0.006); b.side = r.bi() * 0.7;
  }
  backfireSeries(amount) {
    const r = this.rng; const max = Math.max(1, Math.round(this.num('pops.bangs', 4)));
    const k = 1 + Math.floor(r.next() * max);
    let tt = 0.03 + r.next() * 0.08;
    for (let i = 0; i < k; i++) {
      if (r.next() < 0.5) this.bang(tt, amount * (0.5 + 0.5 * r.next())); else this.crackle(tt, 1);
      tt += 0.09 + r.next() * 0.3;
    }
  }

  fire(ev, overshoot, t, rpm) {
    const P = this.P, r = this.rng, sr = this.sr;
    let v = null;
    for (const x of this.voices) if (!x.active) { v = x; break; }
    if (!v) return;
    const cyl = this.evCyl[ev], bank = this.evBank[ev];
    const interval = this.revsPerCycle * 60 / (Math.max(rpm, 60) * this.n); // seconds between firings (avg)
    const jt = this.cfg.jitterT * interval * sr;
    // Unequal paths can swap arrival order at the collector at high speed.
    const delay = r.next() * 2 * jt + this.hdel[cyl] + (bank ? this.cfg.bankDelay : 0);
    v.active = true;
    v.t = overshoot - delay;
    v.bank = bank;
    const semis = (bank ? this.cfg.bankInterval : 0) + this.cpit[cyl] + this.cfg.pitchRise * this.c('pitch', t) + this.cfg.vtecSemis + this.cfg.jitterP * r.bi();
    v.f0 = this.cfg.basePitch * Math.pow(2, semis / 12);
    const sepRaw = clamp(interval / (1.5 * this.cfg.sweepTime), 0.15, 1);
    v.fd = v.f0 * (this.cfg.sweepStart - 1) * (1 - this.cfg.sweepAdapt * (1 - sepRaw));
    v.sm = Math.exp(-1 / (this.cfg.sweepTime * sr / 3));
    // combustion instability: every cycle burns a bit differently (correlated "quality" + per-pulse scatter),
    // strongest at idle / light load; load changes the pulse shape (harder & longer on throttle, softer & airier off it)
    const cv = this.cfg.cycleVar, ld = this.cfg.load, lf = this.cfg.loadShape * (2 * ld - 1);
    this.cq = 0.55 * this.cq + 0.45 * r.bi();
    this.burnDrift += 0.12 * (this.cq - this.burnDrift);
    const kv = cv * (1 - 0.23 * ld) * (1 - 0.18 * t) * this.cfg.burnMul;
    // Trapped charge drifts over several cycles of the same cylinder.
    // The governor counters slow deviations without a periodic idle lope.
    const charge = 0.76 * this.charge[cyl] + 0.65 * this.chargeRng.bi();
    this.charge[cyl] = charge;
    const fill = this.cfg.fillScatter * (charge - clamp(this.govX / 32, -0.5, 0.5));
    // Residual gas couples successive cycles of one cylinder: a weak burn
    // leaves unburnt charge that strengthens the next one (and vice versa).
    const q = this.cq * kv + fill - 0.35 * (1 - ld) * (1 - ld) * this.resid[cyl], u1 = r.bi() * kv, u2 = r.bi() * kv, u3 = r.bi() * kv;
    this.resid[cyl] = q;
    // During cut and recovery single cylinders burn or only pump air.
    const burned = this.cfg.comb >= 0.999 || this.texRng.next() < this.cfg.comb;
    const strength = burned ? Math.max(0.25, 1 + 0.55 * q + 0.25 * u3) : 0.3;
    this.slotQ[ev] = strength;
    if (this.cyl) { this.cylFuel[cyl] = burned ? strength : 0; this.cylSpark[cyl] = 12 * u1 + 18 * (1 - ld) * q; }
    // Torque scatter changes crank speed through the flywheel inertia;
    // the same impulse matters less at higher speed (Δω/ω ∝ 1/ω²).
    // Mean drag already belongs to the RPM trajectory. Only deviations
    // from the expected fired / motored torque excite the flywheel.
    this.crankVel += this.cfg.crankKick * (strength - (0.3 + 0.7 * this.cfg.comb));
    this.flowPulse = Math.max(0.1, 1 + q + u1) * (burned ? 1 : 0.65);
    this.shapeTarget = u2;
    v.f0 *= Math.pow(2, 0.6 * u1 / 12);
    v.fd *= Math.max(0.15, (1 + 0.7 * u2 + 0.3 * q) * (1 + 0.25 * lf));
    const decay = Math.min(this.cfg.decay * Math.max(0.3, (1 + 0.5 * u3 + 0.25 * q) * (1 + 0.3 * lf)), interval * this.cfg.overlap * 0.6);
    v.dm = Math.exp(-1 / (Math.max(0.0008, decay) * sr));
    v.env = 1;
    v.len = Math.max(16, Math.min(this.cfg.decay * 6, interval * this.cfg.overlap) * sr);
    v.fade = Math.max(8, v.len * 0.35);
    // Blowdown front and rarefaction tail, scaled to the cylinder and firing interval.
    const width = Math.min(0.042 / this.cfg.basePitch, interval * 0.34) * (1 - 0.25 * lf + 0.45 * u2);
    v.invWidth = 1 / Math.max(2, width * sr);
    v.pressure = this.cfg.pressure * (0.8 + 0.55 * ld + this.cfg.tipIn) * (1 + 0.45 * u3);
    v.pressureMul = Math.exp(-v.invWidth);
    v.att = Math.max(1, Math.min((0.00021 + 0.00036 * this.idleWeight) * sr * (1 - 0.55 * lf), (0.36 + 0.23 * this.idleWeight) / v.invWidth));
    v.ph = 0;
    v.amp = (1 + this.cfg.jitterA * r.bi()) * this.clev[cyl] * Math.max(0.2, 1 + 0.45 * q) * (burned ? 1 : this.cfg.pumpLevel);
    if (!burned) { v.pressure *= this.cfg.pumpPressure; }
    // The block transmits impacts unequally from near and far cylinders.
    this.blockHit += v.amp * (1 + 0.65 * u2) * (bank ? 0.46 : 1);
    // Bank torque rocks the engine in opposite directions. A cross-plane
    // crank excites lower orders here even when the total firing rate is even.
    if (this.dual) this.rock += bank ? -v.amp : v.amp;
    v.clk = this.cfg.click * (0.8 + 0.4 * r.next()) * Math.max(0, 1 + 1.2 * u1 * 0.8 + 0.6 * lf) * (burned ? 1 : this.cfg.pumpPressure * 0.5);
    v.cm = Math.exp(-1 / (0.0018 * sr));
    v.body = this.cfg.body * (0.7 + 0.6 * r.next()) * Math.max(0.1, (1 + q) * (1 - 0.3 * lf));
    // chassis excitation per firing: injector tick, panel rattle, exhaust hanger
    if (burned) this.injEnv = 1; // injectors are silent during fuel cut
    if (this.cfg.rattleExc > 0 && r.next() < this.cfg.rattleExc) this.rattleKick = this.cfg.rattleExc * (0.6 + 0.4 * r.next());
    if (this.cfg.hangRate > 0 && r.next() < this.cfg.hangRate) this.hangImp = 0.5 + 0.5 * r.next();
    // overrun crackle is locked to the exhaust pulses and comes in clusters ("brap-pap-pap")
    if (this.cfg.popP > 0) {
      const pp = clamp(this.cfg.popP * (1 + 2.5 * this.popChain), 0, 0.85);
      if (r.next() < pp) { this.fuelAcc *= 0.88; this.crackle((Math.max(0, -v.t) + interval * sr * (0.15 + 0.5 * r.next())) / sr, 0.8 + 0.4 * this.popChain); this.popChain = Math.min(1, this.popChain + 0.45); }
      else this.popChain *= 0.6;
    }
    if (this.cfg.alsP > 0 && r.next() < this.cfg.alsP) { if (r.next() < 0.55) this.bang((Math.max(0, -v.t) + interval * sr * 0.3) / sr, 0.45); else this.crackle(Math.max(0, -v.t) / sr, 1); }
    this.mechEnv = 1;
    // The measured coast table already is the sound of pumping cylinders:
    // a skipped burn changes the texture, not the calibrated mean level.
    this.orderLevel = burned ? v.amp : v.amp * this.cfg.pumpOrder;
    this.knockImp = burned ? 1 : 0;
  }

  render(outs, N, rpmArr, thrArr) {
    if (this.dirty) this.rebuild();
    const P = this.P, sr = this.sr, invSr = this.invSr, r = this.rng, f = this.f;
    // timeline events (offline renders)
    while (this.tl < this.timeline.length && this.timeline[this.tl].time * sr <= this.frame + N) {
      const e = this.timeline[this.tl++]; this.trigger(e.type, e.value);
    }
    const rpmT = rpmArr[0], thrT = clamp(thrArr[0], 0, 1);
    const idle = this.num('engine.idle', 800), red = Math.max(idle + 500, this.num('engine.redline', 6500));
    const limRpm = this.num('engine.limiter', red + 200);
    const rng = red - idle;
    const tb = clamp((this.rpmS - idle) / rng, 0, 1);
    // Manifold pressure: throttle-plate flow against the engine's pumping
    // demand (choked plate, demand ∝ rpm·MAP). Load is the pressure between
    // the closed-plate and wide-open equilibria at this rpm, so pedal 0 and 1
    // keep their meaning while part throttle becomes rpm-dependent, as in a
    // real engine. setLoad() overrides the load directly.
    const plate = (thr) => 1 - Math.cos(clamp(thr, 0, 1) * Math.PI / 2) + 0.008;
    const kDem = 0.22 * this.rpmS / red;
    const mapAt = (thr) => { const x = kDem / plate(thr); return 1 / Math.sqrt(1 + x * x); };
    const m0 = mapAt(0), m1 = mapAt(1);
    const manOn = this.P['engine.manifold'] !== false;
    const mapT = this.extLoad != null ? m0 + (m1 - m0) * this.extLoad : manOn ? mapAt(this.thrS) : m0 + (m1 - m0) * this.thrS;
    // filling time of the plenum: about a crank revolution
    this.mapP += (mapT - this.mapP) * (1 - Math.exp(-N / sr / clamp(this.num('engine.manifoldRevs', 1.2) * 60 / Math.max(300, this.rpmS), 0.004, 0.25)));
    const thr0 = clamp((this.mapP - m0) / Math.max(1e-3, m1 - m0), 0, 1);
    this.status.map = this.mapP; this.status.load = thr0;
    // A rapid throttle opening briefly emphasizes the attack before load settles.
    this.slowLoad += (thr0 - this.slowLoad) * (1 - Math.exp(-N / (sr * 0.14)));
    const tipIn = Math.max(0, thr0 - this.slowLoad) * this.num('engine.punch', 0.65);
    // ---- per-block configuration ----
    const vtecRpm = this.num('engine.vtecRPM', 0);
    const vt = vtecRpm > 0 ? smoothstep(vtecRpm - 120, vtecRpm + 120, this.rpmS) : 0;
    this.cfg = {
      pressure: clamp(this.num('engine.pressure', 0.8), 0, 1.5), tipIn,
      jitterT: this.num('engine.jitterTime', 1.5) / 100, jitterP: this.num('engine.jitterPitch', 1.5) / 100 * 17.3, jitterA: this.num('engine.jitterAmp', 2) / 100 * (1 + this.num('engine.idleRough', 0) * (1 - tb) * (1 - tb)), sweepAdapt: clamp(this.num('engine.sweepAdapt', 0), 0, 1),
      bankDelay: this.num('exhaust.bankDelay', 0) * 0.001 * sr, bankInterval: this.num('engine.bankInterval', 0),
      pitchRise: this.num('engine.pitchRise', 7), basePitch: this.num('engine.basePitch', 50), sweepStart: Math.max(1, this.num('engine.sweepStart', 2.5)),
      sweepTime: Math.max(0.001, this.num('engine.sweepTime', 30) / 1000), decay: Math.max(0.001, this.num('engine.decay', 20) / 1000),
      overlap: clamp(this.num('engine.overlap', 1.4), 0.3, 4), body: this.num('engine.body', 0.35), click: this.num('engine.click', 0.3), vtecSemis: vt * 1.5,
      cycleVar: clamp(this.num('engine.cycleVar', 0), 0, 1.5), loadShape: clamp(this.num('engine.loadShape', 0), 0, 1), load: thr0,
      rattleExc: 0, hangRate: 0, popP: 0, alsP: 0, burnMul: 1, crankKick: 0, comb: this.comb,
      // pumping (unfired) cylinder: blowdown pressure and level vs a firing one
      pumpPressure: clamp(this.num('engine.pumpPressure', 0.85), 0, 1), pumpLevel: clamp(this.num('engine.pumpLevel', 0.95), 0, 1),
      pumpOrder: 0,
    };
    const harm = this.num('engine.harmonics', 0.2) + vt * 0.25;
    const load = thr0;
    const profile = this.profile;
    const strength = profile ? clamp(this.num('exhaust.orderMix', 0), 0, 1) : 0;
    const closed = strength * (1 - smoothstep(0.02, 0.7, load));
    // Let the idle governor settle after a fast blip before bringing back
    // high idle orders. Otherwise they sweep down like a second engine.
    const rising = profile && profile.flap ? 1.10 : 1.36;
    const coastTarget = smoothstep(idle * rising, idle * 1.9, this.rpmS);
    if (this.coast == null) this.coast = coastTarget;
    const settling = this.coast > coastTarget ? 0.095 : 0.018;
    this.coast += (coastTarget - this.coast) * (1 - Math.exp(-N / (sr * settling)));
    const coast = this.coast;
    const idling = closed * (1 - coast);
    const overrun = closed * coast;
    // The valved 458 reference keeps a loud open-pipe tail briefly after
    // the pedal closes. A slow roll-off should not trigger a full blip.
    const flapTarget = profile && profile.flap ? load * smoothstep(0.35, 0.68, tb) : 0;
    this.flap += (flapTarget - this.flap) * (1 - Math.exp(-N / (sr * (flapTarget > this.flap ? 0.08 : 0.68))));
    const flapTail = profile && profile.flap ? overrun * this.flap * smoothstep(0.1, 0.45, tb) : 0;
    // Follow actual shaft speed during a blip, with a slower return to idle.
    const idleTarget = (1 - smoothstep(0.02, 0.52, load)) * (1 - smoothstep(idle * 1.1, idle * 1.75, this.rpmS));
    this.idleWeight += (idleTarget - this.idleWeight) *
      (1 - Math.exp(-N / (sr * (idleTarget > this.idleWeight ? 0.08 : 0.018))));
    const idleW = this.idleWeight, voice = this.idleVoice;
    const unmeasured = idleW * (1 - strength);
    const detail = profile ? 1 + (profile.detail - 1) * idling - 0.55 * overrun : 1 - 0.41 * unmeasured;
    const rough = strength * this.cfg.cycleVar;
    const grainGain = rough * this.num('engine.body', 0.35) * (0.25 + 0.50 * load);
    let orderMix = 0, blend = 0, lower, upper, breathGain = 0;
    if (profile) {
      const knots = profile.rpm;
      let j = 0;
      while (j < knots.length - 2 && this.rpmS > knots[j + 1]) j++;
      blend = smoothstep(knots[j], knots[j + 1], this.rpmS);
      lower = this.tables[j]; upper = this.tables[j + 1];
      orderMix = strength *
        smoothstep(idle, Math.min(knots[0], idle * 3.8), this.rpmS) * (0.32 + 0.68 * load);
      const cutoff = profile.idleLP + (profile.coastLP - profile.idleLP) * coast;
      f.closedA.set('lp', cutoff, 0.7, 0, sr);
      f.closedB.set('lp', cutoff, 0.7, 0, sr);
      // Collector mode follows exhaust temperature, not crank order.
      const hz = profile.rumble[0] * (0.86 + 0.32 * this.egt);
      f.rumble.set('bp', hz, profile.rumble[1], 0, sr);
      f.rumbleLP.set('lp', hz * 1.7, 0.7, 0, sr);
      f.rasp.set('bp', profile.rasp[0], 3, 0, sr);
      f.raspLP.set('lp', profile.rasp[0] * 1.2, 0.72, 0, sr);
      if (profile === TONE_PROFILES.ej257) {
        const cutoffHz = 2100 + 850 * load;
        f.outletA.set('lp', cutoffHz, 0.72, 0, sr);
        f.outletB.set('lp', cutoffHz, 0.72, 0, sr);
      } else if (profile.flap) {
        f.outletA.set('hp', 110 + 105 * overrun, 0.7, 0, sr);
        f.outletB.set('hp', 110 + 105 * overrun, 0.7, 0, sr);
      }
      const center = profile.idleFlow[0] + coast * (profile.coastFlow[0] - profile.idleFlow[0]);
      f.breath.set('bp', center, 1.1, 0, sr);
      f.breathLP.set('lp', center * 1.55, 0.62, 0, sr);
      breathGain = profile.idleFlow[1] + coast * (profile.coastFlow[1] - profile.idleFlow[1]);
      if (profile === TONE_PROFILES.coyote) {
        // Damp the pipe mode before saturation on low-RPM tip-in.
        const cut = -14 * strength * (1 - smoothstep(2000, 4100, this.rpmS));
        const ring = 670 * Math.sqrt((560 + 600 * this.egt) / 760);
        f.ringA.set('peak', ring, 2, cut, sr);
        f.ringB.set('peak', ring, 2, cut, sr);
      }
    }
    const motionK = 1 - Math.exp(-1 / (0.008 * sr));
    const velMul = Math.exp(-1 / (0.2 * sr)), gainK = 1 - Math.exp(-1 / (0.006 * sr));
    const pulseMul = Math.exp(-2.8 * this.rpmS * this.n / (sr * 60 * this.revsPerCycle));
    const vCur = this.vCur, vNxt = this.vNxt, vW = this.vW, gGain = this.gGain, gTarget = this.gTarget, slotQ = this.slotQ;
    const gMix = this.gMix || (this.gMix = new Float64Array(3));
    let bankLo = null, bankHi = null;
    if (this.profile) { bankLo = this.profile.banks[Math.max(0, this.profile.tables.indexOf(lower))]; bankHi = this.profile.banks[Math.max(0, this.profile.tables.indexOf(upper))]; }
    const driftK = 1 - Math.exp(-1 / (0.046 * sr));
    const levelK = 1 - Math.exp(-1 / (0.012 * sr));
    const levelDecay = Math.exp(-Math.max(1, this.rpmS * this.n / (60 * this.revsPerCycle)) / (sr * 12));
    // ---- lift-off chain: residual burn → fuel cut with air pumping → recovery ----
    // The ECU keeps fuelling for a short dashpot delay (late, retarded burns),
    // then cuts injection cylinder by cylinder; near idle it restores fuel.
    const dtC = N / sr;
    const closedPedal = thrT < 0.04;
    const wantCut = closedPedal && this.rpmS > idle * (this.cutting ? 1.22 : 1.45);
    this.cutT = wantCut ? this.cutT + dtC : 0;
    this.cutting = wantCut && this.cutT > this.num('engine.cutDelay', 0.12);
    const fuelTarget = this.cutting ? 0.04 : 1;
    this.comb += (fuelTarget - this.comb) * (1 - Math.exp(-dtC / (fuelTarget < this.comb ? 0.06 : 0.18)));
    const retard = wantCut && !this.cutting ? 1 : 0;
    // Fuel film on the port walls follows fuelling slowly and evaporates into
    // the cut cylinders, which pump it unburnt into the hot pipe.
    if (this.cutting) {
      const rel = this.film * (1 - Math.exp(-dtC / 0.35));
      this.film -= rel; this.fuelAcc += rel * 1.6;
    } else this.film += ((0.15 + 0.85 * load) * this.comb - this.film) * (1 - Math.exp(-dtC / 1.5));
    this.fuelAcc += retard * dtC * 1.2;
    this.fuelAcc *= Math.exp(-dtC / 1.4);
    const egtTarget = 0.25 + (0.42 * load + 0.25 * tb + 0.3 * retard) * this.comb;
    this.egt += (egtTarget - this.egt) * (1 - Math.exp(-dtC / (egtTarget > this.egt ? 1.2 : 3.5)));
    const hot = smoothstep(0.22, 0.55, this.egt);
    this.cfg.comb = this.comb;
    this.cfg.pumpOrder = clamp(this.num('engine.pumpOrder', 1), 0, 1.5) / Math.max(0.05, this.cfg.pumpLevel);
    // Deceleration timbre follows the combustion state, not the pedal alone.
    const decelF = (1 - load) * smoothstep(0.04, 0.25, tb) * (1 - (1 - smoothstep(0, 0.06, load)) * 0.55 * this.comb);
    const decelG = dbToGain(this.num('exhaust.decelGain', -8) * decelF * 0.65);
    // EQ: t drives a peaking band 800 Hz → 2.5 kHz, +0 → +6 dB (curves)
    const ce = this.c('eq', tb);
    const eqF = this.num('eq.freqLo', 800) + (this.num('eq.freqHi', 2500) - this.num('eq.freqLo', 800)) * ce;
    const eqG = this.num('eq.gainLo', 0) + (this.num('eq.gainHi', 6) - this.num('eq.gainLo', 0)) * ce + vt * 3;
    const eqQ = this.num('eq.q', 0.9);
    f.pkA.set('peak', eqF, eqQ, eqG, sr); f.pkB.set('peak', eqF * 1.04, eqQ, eqG, sr);
    const lowG = this.num('eq.loadLow', 4) * load - 3.5 - 1.5 * decelF;
    f.loA.set('lowshelf', 160, 0.707, lowG, sr); f.loB.set('lowshelf', 160, 0.707, lowG, sr);
    const drive = Math.max(0.05, this.num('dist.drive', 2) + this.num('dist.rpmDrive', 2) * this.c('drive', tb) + this.num('dist.loadDrive', 2) * load - decelF);
    const asym = this.num('dist.asym', 0.1);
    const makeup = 1 / (0.6 + 0.4 * Math.sqrt(drive));
    const pipeDrive = 0.46 * drive;
    const flow = this.num('engine.body', 0.35) * (0.4 + 0.88 * load + 0.32 * tb);
    const noiseAmt = this.num('exhaust.noise', 0.2) * (0.2 + 0.42 * this.c('noise', tb)) * (0.6 + 0.4 * load + 0.2 * decelF);
    const scream = this.num('exhaust.scream', 0.3) * smoothstep(this.num('exhaust.screamStart', 0.8), 1, tb) * (0.35 + 0.65 * load);
    const cross = clamp(this.num('exhaust.crossover', 0.1), 0, 1) * 0.5;
    const width = this.dual ? clamp(this.num('exhaust.width', 0.5), 0, 1) : 0;
    const pA = (1 - width) * Math.PI / 4, pB = (1 + width) * Math.PI / 4; // constant-power pan angles
    const gAL = Math.cos(pA), gAR = Math.sin(pA), gBL = Math.cos(pB), gBR = Math.sin(pB);
    const expAmt = this.num('exhaust.expansion', 0) * smoothstep(0, 1, 1 - Math.abs(tb - this.num('exhaust.expansionPeak', 0.75)) * 2.2);
    if (scream > 0.0005) f.scrBP.set('bp', clamp(this.rpmS / 60 / this.revsPerCycle * this.n * 3, 500, 5000), 1.1, 0, sr);
    if (expAmt > 0) { const ff = this.rpmS / 60 / this.revsPerCycle * this.n; f.expA.set('bp', ff, 5, 0, sr); f.expB.set('bp', ff * 1.02, 5, 0, sr); }
    const exLoud = this.mufGain * (0.62 + 0.31 * load + 0.34 * tb), engLoud = 0.5 + 0.3 * load + 0.4 * tb;
    const mech = this.num('engine.mechanical', 0.1), knock = this.num('engine.knock', 0);
    // intake
    const intLevel = this.num('intake.level', 0.5) * (0.15 + 0.85 * load) * (0.35 + 0.65 * tb) * (1 + 1.4 * vt);
    const intTone = this.num('intake.tone', 900) * (1 + this.num('intake.track', 0.5) * (tb * 1.5 - 0.3)) * (1 + 0.35 * vt);
    f.intN.set('bp', intTone, this.num('intake.q', 1.2), 0, sr);
    f.intH.set('bp', intTone * 0.5, this.num('intake.q', 1.2) * 2.5, 0, sr);
    const honk = this.num('intake.honk', 0.4);
    // turbo
    const turboOn = this.bool('turbo.enabled');
    const antilag = this.bool('pops.antilag');
    const dtB = N / sr;
    if (turboOn) {
      const spool = this.num('turbo.spoolRPM', 3500);
      let target = load * smoothstep(spool * 0.55, spool * 1.15, this.rpmS);
      if (antilag && load < 0.3 && tb > 0.08) target = Math.max(target, 0.75);
      const lag = Math.max(0.05, this.num('turbo.lag', 0.8));
      const tau = target > this.boost ? lag : lag * 0.6;
      this.boost += (target - this.boost) * (1 - Math.exp(-dtB / tau));
    } else this.boost = 0;
    const tLevel = turboOn ? this.num('turbo.level', 0.6) : 0;
    const wMin = this.num('turbo.whistleMin', 1800), wMax = this.num('turbo.whistleMax', 6500);
    const tFreq = wMin + (wMax - wMin) * Math.pow(this.boost, 0.8);
    const twin = this.bool('turbo.twin');
    f.whoosh.set('bp', 400 + tFreq * 0.25, 1.0, 0, sr);
    const whooshAmt = this.num('turbo.whoosh', 0.4);
    const flutter = this.P['turbo.bov'] === 'flutter';
    // supercharger
    const scOn = this.bool('sc.enabled');
    const scType = this.P['sc.type'] || 'roots';
    const scF = this.rpmS / 60 * this.num('sc.ratio', 30);
    const scLevel = scOn ? this.num('sc.level', 0.5) * (0.3 + 0.7 * load) * Math.pow(clamp(this.rpmS / red, 0, 1.1), scType === 'centrifugal' ? 2.2 : 1.1) : 0;
    if (scOn) f.sc.set('bp', scF * 0.98, 6, 0, sr);
    // transmission
    const trWhine = this.num('trans.whine', 0.2) * (this.bool('trans.straightCut') ? 2.6 : 1) * (0.3 + 0.7 * load) * clamp(this.rpmS / red, 0, 1.1) * (this.gear > 0 ? 1 : 0.35);
    const teeth = this.num('trans.teeth', 23);
    const gr = this.gear > 0 && this.ratios.length >= this.gear ? this.ratios[this.gear - 1] : 1;
    const straightCut = this.bool('trans.straightCut');
    // pops
    const misfire = this.num('engine.misfire', 0);
    const crackle = this.num('pops.crackle', 0.3);
    this.sinceLift = (this.sinceLift || 0) + N / sr;
    // Overrun pops need unburnt fuel in the pipe and a hot pipe to light it.
    const crackleRate = crackle * hot * (1.3 * (1 - this.comb) + this.num('pops.fuelGain', 12) * this.fuelAcc) * (this.rpmS > idle * 1.3 ? 1 : 0);
    const antilagRate = antilag && load < 0.3 && tb > 0.08 ? this.num('pops.antilagRate', 8) : 0;
    { const fr = Math.max(1, this.rpmS / 60 / this.revsPerCycle * this.n); this.cfg.popP = crackleRate / fr; this.cfg.alsP = antilagRate / fr; }
    const prevThrBlock = this.prevThrT;
    // throttle lift → backfire / blow-off
    if (thr0 > 0.55) this.liftArm = sr * 0.5; else this.liftArm -= N;
    if (this.prevThrT >= 0.2 && thrT < 0.2) {
      this.sinceLift = 0;
      this.release = coast * (this.liftArm > 0 ? 1 : load);
    }
    this.release *= Math.exp(-dtB / (thrT > 0.2 ? 0.035 : 0.23));
    if (this.prevThrT >= 0.2 && thrT < 0.2 && this.liftArm > 0) {
      if (tb > 0.25 && r.next() < this.num('pops.backfire', 0.4)) this.backfireSeries(0.6 + 0.6 * tb);
      if (turboOn && this.boost > 0.15) { this.startBov(this.boost); this.boost *= 0.35; }
    }
    this.prevThrT = thrT;
    // limiter
    const limActive = rpmT >= limRpm - 5 && thrT > 0.3 && this.rpmS > limRpm - 150;
    const limRate = this.num('lim.rate', 22), limDepth = clamp(this.num('lim.depth', 0.9), 0, 1), bounce = this.num('lim.bounce', 150);
    const limSkip = clamp(this.num('lim.skip', 0.6), 0, 1), duty = clamp(this.num('lim.duty', 0.45), 0.05, 0.95), limPops = this.num('pops.limiter', 0.3);
    // ---- accessories & chassis (per block) ----
    const accAlt = this.num('acc.alternator', 0), altF = this.rpmS / 60 * this.num('acc.altRatio', 2.8) * this.num('acc.altPoles', 36);
    const accInj = this.num('acc.injectors', 0), accChain = this.num('acc.chain', 0), accPump = this.num('acc.fuelPump', 0), accBelt = this.num('acc.belt', 0);
    const chainF = this.rpmS / 60 * 11; // chain link meshing rate on the cam sprocket, AM of the whir
    if (accChain > 0) f.chain.set('bp', 1600 + this.rpmS * 0.32, 3, 0, sr);
    const rpmRate = (this.rpmS - this.prevBlockRpm) / dtB; this.prevBlockRpm = this.rpmS;
    const beltTarget = accBelt * smoothstep(3500, 14000, rpmRate);
    this.beltEnv += (beltTarget - this.beltEnv) * (1 - Math.exp(-dtB / (beltTarget > this.beltEnv ? 0.02 : 0.15)));
    const ffire = this.rpmS / 60 / this.revsPerCycle * this.n;
    const pf = Math.max(5, this.num('vib.panelFreq', 45)), pw = 0.16 * pf;
    const exc = Math.exp(-(((ffire - pf) / pw) ** 2)) + 0.55 * Math.exp(-(((2 * ffire - pf) / pw) ** 2)) + 0.35 * Math.exp(-(((ffire - 1.9 * pf) / (pw * 1.9)) ** 2));
    const vibPanels = this.num('vib.panels', 0);
    this.cfg.rattleExc = clamp(vibPanels * exc * (0.45 + 0.55 * load + 0.4 * (1 - tb) * this.num('engine.idleRough', 0) * 0.3), 0, 1);
    const vibHang = this.num('vib.exhaust', 0);
    this.cfg.hangRate = clamp(vibHang * 0.22 * ((1 - tb) * (1 - tb) + 0.7 * decelF), 0, 1);
    const lash = this.num('vib.lash', 0);
    if (lash > 0 && ((prevThrBlock >= 0.2 && thrT < 0.2) || (prevThrBlock < 0.2 && thrT >= 0.2))) this.clunk = Math.max(this.clunk, lash * (this.gear > 0 ? 0.9 : 0.25) * (0.7 + 0.3 * r.next()));
    const injMul = Math.exp(-1 / (0.0005 * sr)), rattleMul = Math.exp(-1 / (0.007 * sr));
    const injRise = 1 - Math.exp(-1 / (0.00018 * sr));
    const altLvl = accAlt * 0.012 * (altF < sr * 0.45 ? 1 : 0), pumpLvl = accPump * 0.02;
    const chainLvl = accChain * 0.3 * (0.3 + 0.7 * tb);
    const wobAmt = this.num('engine.idleWobble', 0);
    if (wobAmt > 0) {
      this.wobT = (this.wobT || 0) - N / sr;
      if (this.wobT <= 0) { this.wobTarget = r.bi(); this.wobT = 0.25 + 0.6 * r.next(); }
      this.wob = (this.wob || 0) + ((this.wobTarget || 0) - (this.wob || 0)) * (1 - Math.exp(-N / sr / 0.35));
    }
    const wobOff = wobAmt > 0 ? wobAmt * this.wob * (1 - tb) * (1 - tb) : 0;
    // ---- idle speed governor ----
    // Closed throttle near idle: the ECU trims air and spark against combustion
    // scatter. A damped second-order loop driven by slow torque noise makes the
    // speed hunt the way a real idle does, instead of sitting on a fixed pitch.
    const tex = this.texRng;
    const idleMode = IDLE_MODES[P['engine.idleMode']] || IDLE_MODES.stock;
    const govW = (1 - load) * (1 - smoothstep(idle * 1.08, idle * 1.6, rpmT));
    {
      const wn = TAU * idleMode[2], zeta = idleMode[1];
      const sig = idleMode[0] * (1 + 0.02 * wobAmt);
      this.govD += (-this.govD * dtB / 0.25) + sig * Math.sqrt(2 * dtB / 0.25) * 1.7 * tex.bi() + 0.8 * sig * (this.cq - this.govD / Math.max(1, sig)) * dtB * 4;
      this.govV += (wn * wn * (this.govD - this.govX) - 2 * zeta * wn * this.govV) * dtB;
      this.govX += this.govV * dtB;
    }
    const govOff = this.govX * govW;
    this.cfg.burnMul = (1 + (idleMode[4] - 1) * govW) * (1 + (voice[4] - 1) * unmeasured);
    this.cfg.fillScatter = this.cfg.cycleVar * idleW * (0.85 - 0.73 * strength);
    this.cfg.crankKick = 0.003 * Math.min(4, Math.pow(idle / Math.max(idle, this.rpmS), 2)) * (1 - load) * (1 - load);
    // ---- harmonic group levels: slow and fast correlated drift per group ----
    {
      const slowK = dtB / 0.7, fastK = dtB / 0.06;
      const SL = [0.04, 0.09, 0.15], FA = [0.015, 0.07, 0.13];
      for (let g = 0; g < 3; g++) {
        this.gSlow[g] += -this.gSlow[g] * slowK + SL[g] * Math.sqrt(2 * slowK) * 1.7 * tex.bi();
        this.gFast[g] += -this.gFast[g] * fastK + FA[g] * Math.sqrt(2 * fastK) * 1.7 * tex.bi();
        const scatter = 1 + (g === 0 ? 1.6 : 0.55) * overrun;
        const x = (this.gSlow[g] + this.gFast[g]) * scatter + (g === 0 ? 0.5 : 0.25) * (this.pressureDrift || 0) * strengthOf(this.cfg.cycleVar);
        this.gTarget[g] = Math.exp(x * (1 - 0.48 * idling)); // zero mean in dB, like the measured levels
      }
    }
    // ---- turbulent flow noise (Strouhal) ----
    const diamM = clamp(this.num('exhaust.diameter', 60), 25, 130) / 1000;
    const gasU = 14 + 120 * (0.22 + 0.78 * load) * this.rpmS / 6000; // mean tailpipe velocity, m/s
    // Tailpipe jet: Strouhal peak St·U/D moves with gas speed (rpm, load).
    // The port/collector source keeps its fixed duct resonance (set in rebuild).
    f.grainT.set('bp', clamp(0.2 * gasU / diamM, 80, 3000), 0.7, 0, sr);
    const uScale = clamp(Math.pow(gasU / 85, 3), 0.05, 1.4);
    const microAmt = this.num('engine.micro', 0);
    const microP = microAmt > 0 ? (0.7 + 1.8 * load * this.comb + 0.8 * (1 - this.comb)) * dtC / N : 0;
    const microAmp = microAmt * 0.14 * (0.4 + 0.6 * Math.min(1.5, gasU / 80));
    const microMul = Math.exp(-1 / (0.0006 * sr));
    f.micro.set('bp', 1800 + 2200 * tex.next(), 0.9, 0, sr);
    // exhaust pipe: gas temperature (load, rpm) changes the speed of sound, turbulence wobbles it a little —
    // so the pipe resonances move like in a real pipe instead of sitting still like a comb filter
    this.exWT -= N / sr; if (this.exWT <= 0) { this.exWTarget = r.bi(); this.exWT = 0.08 + 0.25 * r.next(); }
    this.exW += (this.exWTarget - this.exW) * (1 - Math.exp(-N / sr / 0.12));
    // Speed of sound ∝ √T: hot gas shortens the pipe delays, cold pumped air lengthens them.
    const tempK = (1 + 0.004 * this.exW) * Math.sqrt(900 / (560 + 600 * this.egt));
    const dAe = this.dA * tempK, dBe = this.dB * tempK;
    const runner = this.runnerDelay * tempK;
    const net = this.net, cylb = this.cyl;
    let mapBar = 1, dthDeg = 0, kFlow = 0, heat = 0, injG = 0, dwgGain = 0, legacy = 1, sparkBase = 0, burnDur = 50;
    if (net) {
      // Speed of sound from exhaust temperature, mean flow from gas speed.
      net.setState(Math.sqrt(1.4 * 287 * (560 + 600 * this.egt)), gasU, profile && profile.flap ? this.flap : clamp(this.num('exhaust.valve', 1), 0, 1));
      // Manifold pressure: closed throttle ≈ 0.3 bar, full load ≈ 1 bar, plus boost.
      mapBar = this.mapP + (turboOn ? 0.9 * this.boost : 0) + (this.bool('sc.enabled') ? 0.5 * load * clamp(this.rpmS / red, 0, 1) : 0);
      heat = this.num('engine.heat', 18);
      kFlow = this.num('exhaust.valveFlow', 0.02);
      injG = this.num('exhaust.dwgInject', 4);
      // level tilt with load (dB at zero load): keeps a preset's idle / full-load balance
      dwgGain = this.num('exhaust.dwgGain', 30) * Math.pow(10, this.num('exhaust.dwgIdleDb', 0) * (1 - load) / 20);
      legacy = clamp(this.num('exhaust.legacy', 0.35), 0, 1);
      // Spark retards on lift (residual phase) and advances with rpm.
      sparkBase = -14 - 10 * tb + 28 * retard;
      burnDur = 45 + 25 * (1 - load) + 10 * tb;
    }
    // High network makeup gains also amplify the broadband source.
    // Ease in the turbulent component as the manifold fills on tip-in.
    const tipDamping = 1 - 0.65 * Math.max(0, load - this.slowLoad);
    const collectorGain = (0.18 + 0.08 * strength) * (1 - (1 - voice[3]) * unmeasured) * tipDamping / Math.sqrt(Math.max(1, dwgGain / 135));
    // Direct low-frequency port pressure through the exhaust casing.
    // Measured profiles already supply this component at higher RPM.
    const portGain = legacy * (1 - strength) * (0.51 + 0.13 * load);
    // Flow through the tail adds a broad, short-lived band above the
    // main pipe modes. Keep it outside the resonant feedback network.
    const textureGain = (0.24 + 0.76 * load) * (0.32 * noiseAmt + 0.18 * flow);
    const flowK = 1 - Math.exp(-1 / (0.0016 * sr));
    const idlePortMix = 1 - (profile === TONE_PROFILES.coyote ? 0.7 : 0.94) * strength;
    const idleGain = voice[2] * idleW * idlePortMix * exLoud * this.trem * decelG;
    // Level the measured idle layer over several firings. Track the
    // long-term level independently so changes to gain are preserved.
    const idleK = 1 - Math.exp(-1 / (0.058 * sr));
    if (!closed) this.idlePower *= Math.exp(-dtB / 0.058);
    this.idleMean += (this.idlePower - this.idleMean) * (1 - Math.exp(-dtB / 0.65));
    const correction = clamp(Math.sqrt((this.idleMean + 1e-6) / (this.idlePower + 1e-6)), 0.72, 1.32);
    const idleTrim = 1 + idling * (profile && profile.flap ? 0.93 : 0.62) *
      smoothstep(0.00005, 0.001, this.idleMean) * (correction - 1);
    // Stereo-linked attenuation of sustained upper mids. Use the previous
    // envelope to leave the first pressure transient of a pull intact.
    const powerK = 1 - Math.exp(-1 / (0.044 * sr));
    const sustained = smoothstep(0.018, 0.23, this.bitePower / (this.exPower + 1e-8));
    const biteCut = load * smoothstep(0.08, 0.48, this.slowLoad) *
      (0.21 + 0.18 * sustained);
    const recovery = 1 + biteCut * sustained * 0.28;
    const fb2 = this.fb * 0.8;
    const rpmTarget = Math.min(rpmT + idleMode[3] * govW, limRpm);
    const kR = 1 - Math.exp(-1 / (0.025 * sr)), kT = 1 - Math.exp(-1 / (0.035 * sr)), kTrem = 1 - Math.exp(-1 / (0.0015 * sr));
    const bovMul = Math.exp(-1 / (sr * (0.25 + 0.3 * this.bovAmp))), bovAttK = 1 / (0.006 * sr);
    const mechMul = Math.exp(-1 / (0.003 * sr));
    const valveK = 1 - Math.exp(-1 / (0.0007 * sr));
    const valveGain = profile ? profile.valveGain * idling : 0;
    const hitMul = Math.exp(-1 / (0.00072 * sr));
    const rockMul = Math.exp(-1 / (0.0026 * sr));
    const drawMul = Math.exp(-Math.max(240, ffire * 2.4) / sr);
    const drawK = 1 - Math.exp(-TAU * 1150 / sr);
    const clunkMul = Math.exp(-1 / (0.04 * sr));
    const lashK = 1 - Math.exp(-1 / (0.0007 * sr));
    const panK = 1 - Math.exp(-1 / (0.0005 * sr));
    // The EJ's upper-mid growl builds as the turbo comes on boost.
    const ejBoost = profile === TONE_PROFILES.ej257 ?
      load * smoothstep(0.18, 0.6, this.boost) * smoothstep(3400, 4100, this.rpmS) : 0;
    const raspGain = profile ? profile.rasp[1] * (1 + 2.4 * ejBoost + (profile.flap ? 0.28 * load : 0)) : 0;
    // Open bypass: the loudest part of a hard lift arrives as the last
    // retarded burns give way to pumping. Suppress the initial level step.
    const tailBloom = flapTail * smoothstep(0.01, 0.8, 1 - this.comb);
    const coastLevel = profile && profile.flap
      ? (1 + 4.8 * tailBloom) * (1 - 0.43 * idling * this.flap)
      : 1 + 0.14 * this.release;
    const bovLevel = this.num('turbo.bovLevel', 0.8);
    const voices = this.voices, bursts = this.bursts;
    const n = this.n, evPhase = this.evPhase, rpc = this.revsPerCycle;
    const oE = outs[0], oX = outs[1], oI = outs[2], oT = outs[3], oS = outs[4], oR = outs[5], oP = outs[6], oC = outs[7];
    let rpmE = this.rpmS, t = tb;

    for (let i = 0; i < N; i++) {
      this.rpmS += (rpmTarget - this.rpmS) * kR;
      this.thrS += (thrT - this.thrS) * kT;
      // Torque varies from firing to firing. Inertia smooths the speed change
      // and the effect becomes smaller as the flywheel speeds up.
      this.crankRipple += (this.cq - this.crankRipple) * motionK;
      this.crankVel *= velMul;
      rpmE = this.rpmS + wobOff + govOff + rough * (6 + 45 * idling) * this.crankRipple + this.crankVel * this.rpmS;
      let cut = false;
      if (limActive) {
        this.limPh += limRate * invSr; if (this.limPh >= 1) this.limPh -= 1;
        rpmE = this.rpmS - bounce * (1 - this.limPh);
        cut = this.limPh < duty;
        if (cut && !this.wasCut && r.next() < limPops) { if (r.next() < 0.4) this.bang(0, 0.35); else this.crackle(0, 0.8); }
      }
      this.wasCut = cut;
      this.trem += ((cut ? 1 - limDepth : 1) - this.trem) * kTrem;
      t = clamp((rpmE - idle) / rng, 0, 1);
      // ---- continuous cycle phase → firing events ----
      const dp = Math.max(rpmE, 30) / 60 / rpc * invSr;
      this.intPhase += dp;
      while (this.intPhase >= evPhase[this.intEv]) {
        this.draw += this.clev[this.evCyl[this.intEv]];
        if (++this.intEv === n) { this.intEv = 0; this.intPhase--; }
      }
      this.drawLP += (f.drawRise.run(this.draw) - this.drawLP) * drawK;
      this.draw *= drawMul;
      this.ph += dp;
      // rpmE already includes the flywheel perturbation. Use ph directly
      // for both valve timing and the measured orders.
      this.flowPulse *= pulseMul;
      this.flowEnv += (this.flowPulse - this.flowEnv) * flowK;
      for (let g = 0; g < 3; g++) {
        gGain[g] += (gTarget[g] - gGain[g]) * gainK;
        vW[g] += dp / GROUPS[g][3];
        { const w = vW[g] >= 1 ? 0 : vW[g], rho = GROUP_RHO[g];
          gMix[g] = gGain[g] / Math.sqrt((1 - w) * (1 - w) + w * w + 2 * w * (1 - w) * rho); }
        if (vW[g] >= 1) {
          vW[g] -= 1; vCur[g] = vNxt[g];
          let v = (this.texRng.next() * (VARIANTS - 1)) | 0; if (v >= vCur[g]) v++;
          vNxt[g] = v;
        }
      }
      let guard = n + 1;
      while (this.ph >= evPhase[this.nextEv] && guard-- > 0) {
        const os = (this.ph - evPhase[this.nextEv]) / dp;
        if (!(cut && r.next() < limSkip) && !(misfire > 0 && r.next() < misfire * (1 - t) * (1 - t))) this.fire(this.nextEv, os, t, rpmE);
        this.nextEv++;
        if (this.nextEv >= n) { this.nextEv = 0; this.ph -= 1; }
      }
      // ---- pulse voices ----
      let pa = 0, pb = 0, ca = 0, cb = 0, ea = 0, eb = 0, ba = 0, bb = 0, frontA = 0, frontB = 0;
      for (let k = 0; k < voices.length; k++) {
        const v = voices[k];
        if (!v.active) continue;
        if (v.t < 0) { v.t += 1; continue; }
        const tt = v.t;
        if (tt >= v.len) { v.active = false; continue; }
        const rise = Math.min(1, tt / v.att);
        const a = rise * rise * (3 - 2 * rise);
        const rem = v.len - tt;
        const fo = rem < v.fade ? 0.5 - 0.5 * Math.cos(Math.PI * rem / v.fade) : 1;
        const freq = v.f0 + v.fd; v.fd *= v.sm;
        v.ph += freq * invSr * TAU; if (v.ph > TAU) v.ph -= TAU;
        let s = Math.sin(v.ph);
        if (harm > 0) { const cc = Math.cos(v.ph); s += harm * (s * cc + 0.3 * (3 * s - 4 * s * s * s)); }
        const e = v.env * a * fo * v.amp;
        const front = (1 - tt * v.invWidth) * v.pressure * a * fo * v.amp;
        v.pressure *= v.pressureMul;
        if (v.bank) frontB += front; else frontA += front;
        const cl = v.clk * fo * a * v.amp * this.pipeRng.bi(); v.clk *= v.cm;
        const bn = this.pipeRng.bi() * e * v.body;
        if (v.bank) { pb += s * e; cb += cl; eb += e; bb += bn; } else { pa += s * e; ca += cl; ea += e; ba += bn; }
        v.env *= v.dm; v.t += 1;
      }
      // Only a muted click travels down the pipe.
      const clickA = f.clkA.run(ca), clickB = f.clkB.run(cb);
      const xA = pa + f.bodyA.run(ba) * 2.2, xB = pb + f.bodyB.run(bb) * 2.2;
      const pulseA = this.runnerA.run(frontA, runner, -0.36, this.runnerLP);
      const pulseB = this.dual ? this.runnerB.run(frontB, runner * 1.045, -0.36, this.runnerLP) : 0;
      const pipeA = xA * 0.41 + pulseA * 0.85 + f.portA.run(pulseA) * 0.37 + clickA * 0.08;
      const pipeB = xB * 0.41 + pulseB * 0.85 + f.portB.run(pulseB) * 0.37 + clickB * 0.08;
      // ---- ENGINE (block / mechanical) ----
      const impact = f.blockRise.run(this.blockHit);
      this.blockHit *= hitMul;
      let eng = f.engLP2.run(f.engLP.run(impact + f.blockMode.run(impact) * 0.6));
      eng = f.blockDC.run(Math.tanh(eng * 1.3)) * 0.22 * engLoud;
      eng += f.mounts.run(this.rock) * (0.11 + 0.24 * load) * engLoud;
      this.rock *= rockMul;
      this.mechEnv *= mechMul;
      // Valve seating has finite travel. Avoid a square-edged burst of
      // noise on every firing, particularly audible at steady idle.
      this.valveEnv += (this.mechEnv - this.valveEnv) * valveK;
      const tick = f.mech.run(r.bi() * (0.14 * idleW + this.valveEnv));
      eng += (f.caseLP.run(tick) * 0.68 + tick * valveGain) * mech;
      if (knock > 0) eng += f.knockLP.run(f.knock.run(this.knockImp * (0.5 + 0.5 * r.next()))) * knock * 3;
      this.knockImp = 0;
      eng *= this.trem * (0.7 + 0.3 * (1 - decelF));
      eng *= OUT * detail; oE[0][i] = eng; oE[1][i] = eng;
      // ---- EXHAUST ----
      let dwgA = 0, dwgB = 0;
      if (net) {
        dthDeg = Math.max(rpmE, 30) / 60 * 360 * invSr;
        const cph = this.ph < 0 ? this.ph + 1 : this.ph;
        const ca = this.cylAngles, prim = net.primByCyl;
        for (let k = 0; k < ca.length; k++) {
          const c = ca[k], id = c.cyl;
          let th = cph * this.physCycle - c.angle; if (th < 0) th += this.physCycle;
          if (this.prevTh[id] < cylb.evo && th >= cylb.evo) cylb.arm(id, mapBar, this.cylFuel[id], sparkBase + this.cylSpark[id], burnDur, heat);
          this.prevTh[id] = th;
          const t = prim[id];
          const q = cylb.step(id, th, 1 + 0.25 * (t.fIn + t.bOut), dthDeg, kFlow);
          net.setValve(id, cylb.area[id] * 0.6);
          net.inject(id, q * injG);
        }
      }
      // scream: tonal firing harmonics (enter before the shaper so they get rasp)
      let scr = 0;
      if (scream > 0.0005) scr = f.scrBP.run(pipeA + pipeB) * scream * 0.45;
      const noiseA = r.bi();
      const nA = (f.nzA.run(noiseA) * noiseAmt * 0.6 + f.flowA.run(noiseA) * flow) * (0.22 + Math.min(1.5, ea));
      const inA = pipeA + nA; // direct path + two pipe sections of different length
      const noiseB = this.dual ? r.bi() : 0;
      const nB = this.dual ? (f.nzB.run(noiseB) * noiseAmt * 0.6 + f.flowB.run(noiseB) * flow) *
        (0.22 + Math.min(1.5, eb)) : 0;
      if (net) {
        // One independent source per collector. Tie turbulent energy to
        // gas pulses instead of exciting both pipes with identical hiss.
        const excitation = collectorGain * (0.64 + this.flowEnv);
        net.process((net.tails.length === 1 && this.dual ? (nA + nB) * 0.7071 : nA) * excitation,
          nB * excitation);
        dwgA = net.tails[0].out * dwgGain;
        dwgA += portGain * f.portLP_A.run(pipeA);
        dwgB = net.tails.length > 1 ? net.tails[1].out * dwgGain : 0;
        if (this.dual) dwgB += portGain * f.portLP_B.run(pipeB);
        if (profile === TONE_PROFILES.coyote) {
          dwgA = f.ringA.run(dwgA);
          dwgB = f.ringB.run(dwgB);
        }
      }
      let yA = net ? (inA * 0.55 * legacy + dwgA) * this.exNorm
        : (inA * 0.55 + (this.combA.run(inA, dAe, this.fb, this.lpc) + this.combA2.run(inA, dAe * 1.37, fb2, this.lpc)) * 0.5) * this.combNorm * this.exNorm;
      let yB = 0;
      if (this.dual) {
        const inB = pipeB + nB;
        yB = net ? (inB * 0.55 * legacy + dwgB) * this.exNorm
          : (inB * 0.55 + (this.combB.run(inB, dBe, this.fb, this.lpc) + this.combB2.run(inB, dBe * 1.41, fb2, this.lpc)) * 0.5) * this.combNorm * this.exNorm;
        if (net && net.tails.length === 1) { yA = (yA + yB) * 0.7071; yB = yA; }
      } else { yA += pipeB * (net ? legacy : 1); }
      const mA = yA * (1 - cross) + yB * cross + scr, mB = yB * (1 - cross) + yA * cross + scr;
      let sA = this.shA.run(f.preA.run(mA), pipeDrive, asym) * makeup;
      sA = f.hsA.run(f.resA.run(f.mufA2.run(f.mufA.run(f.loA.run(f.pkA.run(sA))))));
      if (expAmt > 0) sA += f.expA.run(xA) * expAmt * 2;
      sA = f.dcA.run(sA) * exLoud * this.trem * decelG;
      let L, R;
      if (this.dual) {
        let sB = this.shB.run(f.preB.run(mB), pipeDrive, asym) * makeup;
        sB = f.hsB.run(f.resB.run(f.mufB2.run(f.mufB.run(f.loB.run(f.pkB.run(sB))))));
        if (expAmt > 0) sB += f.expB.run(xB) * expAmt * 2;
        sB = f.dcB.run(sB) * exLoud * this.trem * decelG;
        L = sA * gAL + sB * gBL; R = sA * gAR + sB * gBR;
      } else { L = R = sA * 0.7071; }
      if (net && !profile) {
        const air = f.raspLP.run(f.rasp.run(noiseA * (0.2 + this.flowEnv))) *
          textureGain * exLoud * this.trem * decelG;
        L += air; R += air;
      }
      if (strength > 0) {
        this.orderEnvelope += (this.orderLevel - this.orderEnvelope) * levelK;
        this.orderLevel *= levelDecay;
        this.orderMotion += (this.cq - this.orderMotion) * motionK;
        const wobble = this.orderMotion * this.cfg.cycleVar;
        // Change the relative timing of the front and tail with each burn.
        // Local phase distortion retains a continuous two-revolution cycle.
        this.pulseShape += (this.shapeTarget - this.pulseShape) * motionK;
        this.pressureDrift += (this.burnDrift - this.pressureDrift) * driftK;
        const skew = this.pulseShape * (0.008 + 0.011 * overrun + 0.002 * idling) * Math.sin(TAU * this.ph * n);
        const phase = ((this.ph + 2 + wobble * (0.032 - 0.027 * idling) + skew) % 1) * 1024;
        // Per-firing burn strength, interpolated between the last two events
        // so a new value only takes effect from zero weight (no steps).
        // The scheduler wraps immediately after the last firing:
        // ph is negative until cylinder one fires again.
        const si = this.nextEv === 0 ? n - 1 : this.nextEv - 1;
        const pos = this.ph < 0 ? this.ph + 1 : this.ph;
        const sf = clamp((pos - evPhase[si]) / (evPhase[si + 1] - evPhase[si]), 0, 1);
        const sPrev = slotQ[si === 0 ? n - 1 : si - 1];
        const burn = sPrev + (slotQ[si] - sPrev) * sf;
        const a = sampleBank(bankLo, phase, vCur, vNxt, vW, gMix);
        const cycle = (a + blend * (sampleBank(bankHi, phase, vCur, vNxt, vW, gMix) - a)) * burn;
        // Turbulent flow noise: dipole power ∝ U^6, so amplitude ∝ |v|^3 of the
        // instantaneous pulse velocity, centred on the Strouhal frequency.
        const vel = Math.abs(cycle) * 1.6;
        const jet = noiseA * (0.3 + vel * Math.sqrt(vel)) * uScale;
        const jw = profile.jet;
        const grain = (f.grain.run(noiseA * (0.38 + Math.abs(cycle))) * (1 - jw) + f.grainT.run(jet) * jw) * grainGain;
        // Excite the collector with turbulent flow from each blowdown.
        const residual = f.rumbleLP.run(f.rumble.run(noiseA * (0.35 + 0.5 * (this.flowEnv + this.flowPulse))));
        const rasp = f.raspLP.run(f.rasp.run(noiseA * (0.22 + 0.68 * this.flowEnv))) * raspGain;
        const tone = (cycle * (0.49 + 0.24 * wobble + rough * this.pressureDrift) + rasp + grain + residual * profile.rumble[3]) *
          this.orderEnvelope * exLoud * this.trem * decelG;
        const driveMix = orderMix * (1 - closed);
        L += driveMix * (tone - 0.76 * L);
        R += driveMix * (tone - 0.76 * R);
        // Keep the filters warm while accelerating. The pipe still rings
        // briefly after lift, then pumping gives way to uneven idle firing.
        const lpL = f.closedA.run(L), lpR = f.closedB.run(R);
        if (closed > 0) {
          // Slow pressure changes shift the timing of individual cylinders
          // within the cycle without changing the mean firing frequency.
          const idleOffset = 18 * rough * this.pressureDrift * Math.sin(TAU * this.ph);
          const idlePhase = (phase + idleOffset + 1024) % 1024;
          // A fixed, flow-excited resonance broadens the narrow idle peaks
          // without locking every component to the same rotating waveform.
          const mode = f.idleLP.run(f.idleMode.run(noiseA * (0.45 + this.mechEnv + ea + eb)));
          const idleBody = sampleBank(profile.idleBank, idlePhase, vCur, vNxt, vW, gMix) * burn * profile.idleGain +
            mode * profile.idleMode[2] * this.cfg.body * 2;
          const braking = sampleBank(profile.coastBank, phase, vCur, vNxt, vW, gMix)
            * profile.coastGain * (0.80 + 0.20 * burn);
          const pressure = 1 + rough * (this.pressureDrift + (0.36 + 1.4 * coast) * this.orderMotion);
          const breath = f.breathLP.run(f.breath.run(noiseA)) * breathGain *
            (0.38 + Math.min(1.5, ea + eb) + (0.65 + 1.6 * idling) * this.mechEnv);
          const rumbleGain = profile.rumble[2] + coast * (profile.rumble[4] - profile.rumble[2]);
          const texture = rasp * coast * (0.2 + 1.15 * flapTail) + residual * rumbleGain;
          const pulsedBreath = breath * (1 + 0.55 * idling * (burn - 1));
          const signal = ((idleBody + coast * (braking - idleBody)) * pressure + texture + pulsedBreath + grain * coast) *
            this.orderEnvelope * exLoud * this.trem * decelG * coastLevel;
          this.idlePower += idleK * (idling * signal * signal - this.idlePower);
          const body = signal * idleTrim;
          const remaining = 0.28 + coast * (0.19 + 0.35 * this.comb) + 0.12 * this.release;
          L += closed * (body + remaining * lpL - L);
          R += closed * (body + remaining * lpR - R);
        }
        if (profile === TONE_PROFILES.ej257 || profile.flap) {
          L += strength * (f.outletA.run(L) - L);
          R += strength * (f.outletB.run(R) - R);
        }
      }
      // Delayed pulse envelopes retain unequal header lengths and the
      // actual firing intervals, including the 315/405 degree twin.
      if (idleW > 0.0001) {
        const a = f.idleTailA.run(f.idlePortA.run(ea));
        const b = f.idleTailB.run(f.idlePortB.run(eb));
        const trim = 1 - 0.16 * unmeasured;
        L = trim * L + idleGain * (a * gAL + b * gBL);
        R = trim * R + idleGain * (a * gAR + b * gBR);
      }
      const biteL = f.biteL.run(L), biteR = f.biteR.run(R);
      this.bitePower += (biteL * biteL + biteR * biteR - this.bitePower) * powerK;
      this.exPower += (L * L + R * R - this.exPower) * powerK;
      L = (L - biteCut * biteL) * recovery;
      R = (R - biteCut * biteR) * recovery;
      // Micro-transients: sparse, quiet cracks of turbulent gas and valve seating,
      // irregular in time (Poisson), louder with gas speed.
      if (microP > 0 && tex.next() < microP) { this.microEnv = (0.4 + 0.6 * tex.next()) * microAmp; this.microSide = tex.bi(); }
      if (this.microEnv > 1e-5) {
        const m = f.micro.run(tex.bi() * this.microEnv); this.microEnv *= microMul;
        L += m * (1 + 0.5 * this.microSide); R += m * (1 - 0.5 * this.microSide);
      }
      if (this.hangImp > 0 || vibHang > 0) { // exhaust hanger / heat-shield tick
        const hi = this.hangImp * r.bi(); this.hangImp *= 0.6; if (this.hangImp < 1e-3) this.hangImp = 0;
        const hg = (f.hang.run(hi) + f.hang2.run(hi) * 0.6) * vibHang * 0.9;
        L += hg; R += hg * 0.8;
      }
      oX[0][i] = L * OUT; oX[1][i] = R * OUT;
      // ---- INTAKE ----
      const iN = f.intN.run(r.bi()) * (0.28 + this.drawLP);
      const suction = -f.intLP.run(this.drawLP);
      const iH = (f.intH.run(suction) + f.airbox.run(suction + iN * 0.7)) * honk * 1.1;
      const intake = f.intakeLP.run(iN * 0.46 + iH) * intLevel * (1 + tipIn) * this.trem;
      oI[0][i] = intake * OUT * detail; oI[1][i] = intake * OUT * detail;
      // ---- TURBO ----
      let tur = 0;
      if (turboOn) {
        this.tPh += tFreq * invSr * TAU; if (this.tPh > TAU) this.tPh -= TAU;
        let wh = Math.sin(this.tPh + 0.3 * Math.sin(this.tPh * 0.5));
        if (twin) { this.tPh2 += tFreq * 1.063 * invSr * TAU; if (this.tPh2 > TAU) this.tPh2 -= TAU; wh = wh * 0.6 + Math.sin(this.tPh2) * 0.5; }
        tur = (wh * 0.073 * this.boost * this.boost + f.whoosh.run(r.bi()) * whooshAmt * this.boost * 0.78) * tLevel;
        if (this.bovEnv > 1e-4) {
          this.bovAtt = Math.min(1, this.bovAtt + bovAttK);
          let am = 1;
          if (flutter) { this.flPh += this.flRate * invSr; this.flRate = Math.max(9, this.flRate - 9 * invSr); am = this.flPh % 1 < 0.45 ? 1 : 0.12; }
          tur += f.bov.run(f.bovHP.run(r.bi())) * this.bovEnv * this.bovAtt * am * bovLevel * this.bovAmp * 0.78;
          this.bovEnv *= bovMul;
        }
      }
      tur *= OUT; oT[0][i] = tur; oT[1][i] = tur;
      // ---- SUPERCHARGER ----
      let sc = 0;
      if (scLevel > 0) {
        this.scPh += scF * invSr * TAU; if (this.scPh > TAU) this.scPh -= TAU;
        const s1 = Math.sin(this.scPh);
        sc = (s1 * 0.5 + Math.sin(2 * this.scPh) * (scType === 'twinscrew' ? 0.35 : 0.18) + (scType === 'twinscrew' ? Math.sin(3 * this.scPh) * 0.2 : 0)) * 0.3 + f.sc.run(r.bi()) * 0.5;
        sc *= scLevel;
      }
      sc *= OUT; oS[0][i] = sc; oS[1][i] = sc;
      // ---- TRANSMISSION ----
      let tr = 0;
      if (trWhine > 0) {
        const fw = rpmE / 60 * teeth;
        this.trPh += fw * invSr * TAU; if (this.trPh > TAU) this.trPh -= TAU;
        this.trPh2 += fw / Math.max(0.4, gr) * 0.61 * invSr * TAU; if (this.trPh2 > TAU) this.trPh2 -= TAU;
        tr = (Math.sin(this.trPh) * 0.6 + Math.sin(this.trPh2) * 0.4 + (straightCut ? Math.sin(2 * this.trPh) * 0.25 : 0)) * trWhine * 0.12;
      }
      // Re-engagement can occur at any phase of the previous impact.
      // Ramp force instead of stepping the amplitude of a running sine.
      this.lashLevel += (this.clunk - this.lashLevel) * lashK;
      if (this.clunk > 1e-4) {
        this.clPh += 70 * invSr * TAU;
        tr += (Math.sin(this.clPh) * 0.6 + f.clunkLP.run(r.bi()) * 0.8) * this.lashLevel * 0.5;
        this.clunk *= clunkMul;
      }
      tr *= OUT; oR[0][i] = tr; oR[1][i] = tr;
      // ---- POPS / BACKFIRE ----
      let pl = 0, pk = 0, side = 0;
      for (let k = 0; k < bursts.length; k++) {
        const b = bursts[k];
        if (!b.active) continue;
        if (b.delay > 0) { b.delay--; continue; }
        const tt = b.t++;
        if (tt > b.len) { b.active = false; continue; }
        // pressure pulse: one positive half-sine, then a slower negative recovery (no DC, no pitch)
        const D = b.D;
        const lo = tt < D ? Math.sin(Math.PI * tt / D) : tt < 3 * D ? -0.5 * Math.sin(Math.PI * (tt - D) / (2 * D)) : 0;
        const ck = r.bi() * b.crack * Math.min(1, tt / (0.00018 * sr)); b.crack *= b.cm;
        pl += lo * b.low * b.amp; pk += ck * b.amp; side += (Math.abs(lo) + Math.abs(ck)) * b.amp * b.side;
      }
      let pop = 0;
      if (pl !== 0 || pk !== 0 || this.popRing > 1e-5) {
        const xP = f.popLow.run(pl) * 1.1 + f.popBP.run(pk) * 1.3 + f.bangLP.run(pk) * 0.45;
        let yP = this.combP.run(xP, this.dA, this.popFb, this.lpc) * this.combNorm;
        yP = f.popMuf.run(yP);
        pop = f.popHP.run(Math.tanh(yP * 2.4)) * 0.62;
        this.popRing = Math.abs(yP) > 1e-5 ? 1 : this.popRing * 0.999;
      }
      // A new crackle must not abruptly pan the previous burst's tail.
      this.popPan += (clamp(side, -0.6, 0.6) - this.popPan) * panK;
      const ps = this.popPan;
      oP[0][i] = pop * (1 - ps * 0.5) * OUT; oP[1][i] = pop * (1 + ps * 0.5) * OUT;
      // ---- CHASSIS: accessories (alternator, injectors, timing chain, fuel pump, belt) + panel rattle ----
      let ch = 0;
      // Needle travel spreads the tick over several samples. An instant
      // attack coincides with the block impact and creates a sharp click.
      if (accInj > 0) {
        this.injLift += (this.injEnv - this.injLift) * injRise;
        ch += f.inj.run(r.bi() * this.injLift) * accInj * 0.5;
      }
      this.injEnv *= injMul;
      if (altLvl > 0) { this.altPh += altF * invSr * TAU; if (this.altPh > TAU) this.altPh -= TAU; ch += (Math.sin(this.altPh) + 0.3 * Math.sin(2 * this.altPh)) * altLvl; }
      if (chainLvl > 0) { this.chPh += chainF * invSr * TAU; if (this.chPh > TAU) this.chPh -= TAU; ch += f.chain.run(r.bi()) * chainLvl * (0.65 + 0.35 * Math.sin(this.chPh)); }
      if (pumpLvl > 0) {
        this.fpPh += 148 * invSr * TAU; if (this.fpPh > TAU) this.fpPh -= TAU;
        const sp = Math.sin(this.fpPh); ch += (sp + 0.45 * sp * sp * sp - 0.2 * Math.sin(3 * this.fpPh)) * pumpLvl * 0.6 + f.pump.run(r.bi()) * pumpLvl * 1.2;
      }
      if (this.beltEnv > 1e-4) {
        this.beltFm += (r.bi() * 0.5 - this.beltFm) * 0.002;
        this.beltPh += 2300 * (1 + 0.1 * this.beltFm) * invSr * TAU; if (this.beltPh > TAU) this.beltPh -= TAU;
        ch += (Math.sin(this.beltPh) * 0.7 + f.belt.run(r.bi()) * 0.6) * this.beltEnv * 0.25;
      }
      if (this.rattleKick > 0) { this.rattleEnv = Math.max(this.rattleEnv, this.rattleKick); this.rattleKick = 0; }
      if (this.rattleEnv > 1e-4) { // buzzy panel / trim rattle: clipped band-limited noise
        const rn = f.rattle.run(r.bi()) * this.rattleEnv;
        ch += f.rattle2.run(Math.tanh(rn * 9)) * 0.2 * this.rattleEnv;
        this.rattleEnv *= rattleMul;
      }
      ch *= OUT * detail;
      if (oC) { oC[0][i] = ch; oC[1][i] = ch; }
    }
    this.frame += N;
    this.status.rpm = rpmE; this.status.boost = this.boost; this.status.t = t; this.status.lim = limActive; this.status.thr = this.thrS;
  }
}

if (typeof registerProcessor === 'function') {
  class EngineSynthProcessor extends AudioWorkletProcessor {
    static get parameterDescriptors() {
      return [
        { name: 'rpm', defaultValue: 800, minValue: 0, maxValue: 30000, automationRate: 'k-rate' },
        { name: 'throttle', defaultValue: 0, minValue: 0, maxValue: 1, automationRate: 'k-rate' },
      ];
    }
    constructor(options) {
      super();
      const o = (options && options.processorOptions) || {};
      this.dsp = new EngineDSP(sampleRate, o);
      this.report = !!o.report; this.cnt = 0; this.alive = true;
      this.port.onmessage = (e) => {
        const m = e.data || {};
        if (m.type === 'params') this.dsp.setParams(m.params);
        else if (m.type === 'trigger') this.dsp.trigger(m.name, m.value);
        else if (m.type === 'gear') this.dsp.gear = m.value | 0;
        else if (m.type === 'load') this.dsp.extLoad = m.value == null ? null : clamp(+m.value, 0, 1);
        else if (m.type === 'kill') this.alive = false;
      };
    }
    process(inputs, outputs, parameters) {
      const N = outputs[0][0].length;
      this.dsp.render(outputs, N, parameters.rpm, parameters.throttle);
      if (this.report && (this.cnt += N) >= 1024) { this.cnt = 0; this.port.postMessage({ type: 'status', ...this.dsp.status }); }
      return this.alive;
    }
  }
  registerProcessor('engine-synth', EngineSynthProcessor);
}

export { EngineDSP, STEMS, curve, TONE_PROFILES };
