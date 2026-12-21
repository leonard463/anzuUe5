// Cylinder model: slider-crank geometry, Wiebe heat release, exhaust valve
// lift and the blowdown / displacement flow through the exhaust valve.
//
// Units are normalized: pressure in bar, volume relative to the swept volume,
// time in seconds. Tables are built once in the constructor; step() does not
// allocate. The port pressure comes back from the exhaust waveguide, so pulses
// of neighbouring cylinders change each other's flow (scavenging, back-pressure).

const DEG = Math.PI / 180;
const clamp = (x, a, b) => (x < a ? a : x > b ? b : x);
const N = 1440; // table resolution over one working cycle (720° four-stroke, 360° two-stroke / rotary)

export class CylinderBank {
  /*
   * geo: { bore, stroke, rod (mm), cr, evo (° after firing TDC), evDur (°), gamma, cycle (720 | 360) }
   * count: number of cylinders (index 1..count)
   */
  constructor(geo, count) {
    this.count = count;
    const C = this.cycle = geo.cycle === 360 ? 360 : 720;
    const r = geo.stroke / 2, l = Math.max(geo.rod, geo.stroke * 1.2);
    const vc = 1 / (geo.cr - 1); // clearance volume / swept volume
    this.cr = geo.cr; this.k = geo.gamma || 1.32;
    this.vol = new Float32Array(N + 1); this.dvol = new Float32Array(N + 1); this.lift = new Float32Array(N + 1);
    for (let i = 0; i <= N; i++) {
      const th = i / N * C * DEG;
      const s = r * (1 - Math.cos(th)) + l - Math.sqrt(l * l - r * r * Math.sin(th) ** 2);
      this.vol[i] = vc + s / geo.stroke;
    }
    for (let i = 0; i <= N; i++) this.dvol[i] = (this.vol[Math.min(N, i + 1)] - this.vol[Math.max(0, i - 1)]) / (2 * C / N); // per degree
    this.evo = geo.evo || 130; this.evDur = geo.evDur || 245;
    for (let i = 0; i <= N; i++) {
      const th = i / N * C;
      const x = (th - this.evo) / this.evDur;
      // smooth cam: zero slope at opening and closing
      this.lift[i] = x > 0 && x < 1 ? Math.pow(Math.sin(Math.PI * x), 2) : 0;
    }
    this.vEvo = this.vol[Math.round(this.evo / C * N)];
    this.vc = vc;
    // P_evo / P_ivc for a full charge, from a constant-pressure-rise Wiebe
    // burn expanding to EVO: [start offset −30..+30°] × [duration 30..90°].
    this.burnTab = new Float32Array(13 * 7);
    const a = 5, m = 2;
    // compression starts at intake close (4T) or exhaust port close (2T / rotary)
    const vIvc = this.vol[Math.round((C === 720 ? 590 : Math.min(C - 20, this.evo + this.evDur)) / C * N) % N];
    for (let si = 0; si < 13; si++) for (let di = 0; di < 7; di++) {
      const start = -30 + si * 5, dur = 30 + di * 10;
      let p = 0, xbPrev = 0;
      for (let th = start; th < this.evo; th += 1) {
        const xb = 1 - Math.exp(-a * Math.pow(clamp((th + 1 - start) / dur, 0, 1), m + 1));
        const v = this.vol[((th % C) + C) % C / C * N | 0];
        p += (xb - xbPrev) / v * Math.pow(v / this.vEvo, this.k); // heat added at v, expanded to EVO
        xbPrev = xb;
      }
      this.burnTab[si * 7 + di] = p * Math.pow(vIvc / 1, 0) * (this.k - 1);
    }
    this.motored = Math.pow(vIvc / this.vEvo, this.k); // compression then expansion: P_evo/P_ivc ≈ 1 when motored
    // state per cylinder
    this.p = new Float64Array(count + 1).fill(1);
    this.open = new Uint8Array(count + 1);
    this.flow = new Float64Array(count + 1);
    this.area = new Float64Array(count + 1);
  }

  burnPressure(startDeg, durDeg) {
    const s = clamp((startDeg + 30) / 5, 0, 11.999), d = clamp((durDeg - 30) / 10, 0, 5.999);
    const i = s | 0, j = d | 0, fs = s - i, fd = d - j, T = this.burnTab;
    const a = T[i * 7 + j] + (T[i * 7 + j + 1] - T[i * 7 + j]) * fd;
    const b = T[(i + 1) * 7 + j] + (T[(i + 1) * 7 + j + 1] - T[(i + 1) * 7 + j]) * fd;
    return a + (b - a) * fs;
  }

  // Called at each cylinder's EVO (exhaust port opening) with the conditions of that cycle.
  // map: manifold pressure (bar abs), fuel: 0..1 charge burned, start/dur: Wiebe angles.
  arm(cyl, map, fuel, startDeg, durDeg, heat) {
    this.p[cyl] = map * (this.motored + fuel * heat * this.burnPressure(startDeg, durDeg));
    this.open[cyl] = 1;
  }

  /*
   * One sample for one cylinder at crank angle th (0..cycle from firing TDC).
   * pe: port pressure (bar abs). dthDeg: crank degrees per sample.
   * Returns the outflow (volume velocity, normalized; negative = backflow).
   */
  step(cyl, th, pe, dthDeg, kFlow) {
    // Interpolate at the actual crank angle. Quantizing the valve and
    // piston to the table grid produces a moving buzz during RPM sweeps.
    const x = th / this.cycle * N, i = Math.min(N - 1, x | 0), f = x - i;
    const lift = this.lift[i] + f * (this.lift[i + 1] - this.lift[i]);
    this.area[cyl] = lift;
    if (!this.open[cyl] || lift <= 0) {
      if (th > this.evo + this.evDur) this.open[cyl] = 0;
      this.flow[cyl] = 0; return 0;
    }
    const v = this.vol[i] + f * (this.vol[i + 1] - this.vol[i]);
    const dv = (this.dvol[i] + f * (this.dvol[i + 1] - this.dvol[i])) * dthDeg;
    let p = this.p[cyl];
    // quasi-steady orifice flow, choked above the critical ratio
    const hi = p > pe ? p : pe, lo = p > pe ? pe : p;
    const ratio = Math.max(lo / hi, 0.528);
    const psi = Math.sqrt(Math.max(0, 1 - ratio)) * hi;
    const q = (p > pe ? 1 : -1) * kFlow * lift * psi; // volume flow per degree (swept volumes)
    // isentropic cylinder: dP/P = -k (dV + q dθ) / V
    p *= 1 - this.k * (dv + q * dthDeg) / v;
    this.p[cyl] = clamp(p, 0.05, 200);
    this.flow[cyl] = q;
    return q;
  }
}
