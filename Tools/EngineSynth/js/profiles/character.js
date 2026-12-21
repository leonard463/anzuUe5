// Character section: a few musical macros on top of the physical and
// calibrated parameters, plus whole-car modes. Every macro is -1…1 with 0 =
// unchanged, so the calibrated presets stay exactly as they are until the
// user moves something. Applied in the DSP (live and offline export alike).

const clamp = (x, a, b) => (x < a ? a : x > b ? b : x);

export const MACROS = ['realism', 'aggression', 'warmth', 'depth', 'growl', 'rasp', 'scream', 'punch', 'roughness', 'cinematic'];

// Modes: macro offsets and a few hardware choices (valve, muffler).
export const MODES = {
  off: { name: 'As calibrated' },
  factory: { name: 'Factory', macros: { aggression: -0.35, warmth: 0.35, roughness: -0.3 }, set: { 'exhaust.valve': 0.25 } },
  sport: { name: 'Sport', macros: { aggression: 0.3, punch: 0.25, growl: 0.2 }, set: { 'exhaust.valve': 1 }, mul: { 'pops.crackle': 1.5 } },
  race: { name: 'Race', macros: { aggression: 0.65, rasp: 0.45, scream: 0.45, warmth: -0.35, roughness: 0.25 }, set: { 'exhaust.valve': 1, 'exhaust.mufflerType': 'straight' }, mul: { 'pops.crackle': 2, 'pops.backfire': 1.5 } },
  cinematic: { name: 'Cinematic', macros: { cinematic: 0.75, depth: 0.55, punch: 0.45, growl: 0.3, warmth: 0.2 } },
  raw: { name: 'Raw', macros: { realism: 1 }, set: { 'mix.reverb': 0 } },
};

// [param, amount per unit of macro, min, max, kind] — kind 'add' (default) or 'mul' (1 + a·x)
const MAP = {
  realism: [['exhaust.orderMix', 0.12, 0, 1], ['dist.drive', -0.25, 0, 20, 'mul'], ['eq.gainHi', -1.5, -24, 24], ['exhaust.scream', -0.3, 0, 2, 'mul']],
  aggression: [['dist.drive', 0.45, 0, 20, 'mul'], ['exhaust.muffler', -0.5, 0, 1, 'mul'], ['intake.level', 0.35, 0, 2, 'mul'], ['eq.gainHi', 2.5, -24, 24], ['engine.punch', 0.15, 0, 2]],
  warmth: [['eq.gainHi', -4, -24, 24], ['eq.gainLo', 2.5, -24, 24], ['exhaust.noiseColor', -0.3, 200, 12000, 'mul'], ['dist.asym', -0.05, 0, 1]],
  depth: [['exhaust.resonatorGain', 3, -24, 24], ['eq.loadLow', 3, -24, 24], ['exhaust.feedback', 0.08, 0, 0.95]],
  growl: [['engine.cycleVar', 0.3, 0, 1.5], ['engine.harmonics', 0.15, 0, 2], ['exhaust.feedback', 0.1, 0, 0.95], ['dist.loadDrive', 0.8, 0, 20]],
  rasp: [['dist.asym', 0.15, 0, 1], ['dist.loadDrive', 1.6, 0, 20], ['exhaust.noise', 0.18, 0, 2], ['exhaust.noiseColor', 0.25, 200, 12000, 'mul']],
  scream: [['exhaust.scream', 0.45, 0, 2], ['exhaust.screamStart', -0.2, 0, 1], ['eq.gainHi', 1.5, -24, 24]],
  punch: [['engine.punch', 0.45, 0, 2], ['engine.pressure', 0.18, 0, 1.5], ['engine.click', 0.12, 0, 2]],
  roughness: [['engine.idleRough', 1.5, 0, 6], ['engine.jitterAmp', 2.5, 0, 15], ['engine.cylVariance', 0.05, 0, 0.5], ['engine.cycleVar', 0.15, 0, 1.5]],
  cinematic: [['mix.reverb', 0.3, 0, 1], ['exhaust.width', 0.3, 0, 1], ['eq.loadLow', 3, -24, 24], ['pops.backfire', 0.35, 0, 2], ['pops.bangLevel', 0.25, 0, 2]],
};

export const CHARACTER_DEFAULTS = Object.fromEntries([['char.mode', 'off'], ...MACROS.map((m) => ['char.' + m, 0])]);

// Returns the parameter set the DSP uses. raw is not changed.
export function applyCharacter(raw) {
  const mode = MODES[raw['char.mode']] || MODES.off;
  const amount = {};
  let any = mode !== MODES.off;
  for (const m of MACROS) {
    const v = clamp(+(raw['char.' + m] || 0) + ((mode.macros && mode.macros[m]) || 0), -1, 1);
    amount[m] = v; if (v) any = true;
  }
  if (!any) return raw;
  const P = { ...raw };
  for (const m of MACROS) {
    const a = amount[m];
    if (!a) continue;
    for (const [k, per, lo, hi, kind] of MAP[m]) {
      const base = +P[k];
      if (!Number.isFinite(base)) continue;
      P[k] = clamp(kind === 'mul' ? base * Math.max(0, 1 + per * a) : base + per * a, lo, hi);
    }
  }
  if (mode.set) Object.assign(P, mode.set);
  if (mode.mul) for (const [k, f] of Object.entries(mode.mul)) if (Number.isFinite(+P[k])) P[k] = +P[k] * f;
  return P;
}
