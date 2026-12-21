import { EngineDSP, STEMS } from './js/engine-worklet.js';
import { DEFAULTS, layoutParams } from './js/presets.js';
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';

const out = process.argv[2];
const profiles = [
  // Model, layout, idle, redline, bore, stroke, rod, compression, primary length,
  // pipe length, exit diameter, silencer, turbo, pulse tuning, gain, bank delay.
  ['Kei',    'I3',  995, 6690, 64,   68.2, 115, 11.5, .46, 1.57, 42, 'stock', false, 71,  80, 0],
  ['Hybrid', 'I4',  798, 5910, 80.5, 97.6, 149, 13.5, .54, 2.34, 49, 'stock', false, 50,  62, 0],
  ['Grand',  'I4',  748, 6340, 87.5,103.4, 153, 12.6, .57, 2.71, 56, 'stock', false, 45,  54, 0],
  ['Touring','I4',  830, 6270, 83,   92,   146, 10.5, .33, 2.28, 57, 'sport', true,  52, 112, 0],
  ['Supra',  'I6',  830, 6890, 82,   94.6, 148, 11,   .31, 2.43, 77, 'sport', true,  54, 151, 0],
  ['GTB',    'V6', 1040, 8200, 88,   82,   133,  9.4, .29, 1.14, 76, 'straight', true, 72, 135, .42],
  ['SF26',   'V6', 3070,13000, 80,   53,   111, 15.5, .37,  .72, 98, 'race',  true,  93, 182, .17],
  ['RB22',   'V6', 3140,13200, 80,   53,   112, 15.5, .31,  .81, 94, 'race',  true,  87, 174, .29],
];
const rate = 48000;
const block = 128;
const meta = [];
for (const [idx, spec] of profiles.entries()) {
  const [id, layout, idle, limit, bore, stroke, rod, cr, primary, pipe, diameter, silencer, turbo, pitch, gain, delay] = spec;
  const f1 = idx >= 6;
  const sport = idx >= 4;
  const params = {
    ...DEFAULTS, ...layoutParams(layout), 'engine.layout':layout,
    'engine.idle':idle, 'engine.redline':limit, 'engine.limiter':limit+400,
    'engine.basePitch':pitch, 'engine.bore':bore, 'engine.stroke':stroke, 'engine.rod':rod, 'engine.cr':cr,
    'engine.decay':f1?7:sport?14:19, 'engine.click':sport?.22:.15, 'engine.body':.12,
    'engine.sweepTime':f1?8:18, 'engine.pitchRise':f1?10:6, 'engine.mechanical':.065,
    'engine.idleWobble':2, 'engine.idleRough':.3, 'engine.jitterTime':.35, 'engine.jitterAmp':1.9,
    'engine.cycleVar':.26, 'engine.cylPitch':.1, 'engine.cylVariance':.036,
    'engine.harmonics':f1?.41:sport?.3:.18, 'engine.bankInterval':f1?.48:.33,
    'engine.heat':f1?12:19, 'engine.evo':f1?113:sport?122:136, 'engine.evDur':f1?287:sport?266:238,
    'exhaust.model':'dwg','exhaust.primaryLen':primary, 'exhaust.primaryD':f1?40:sport?43:35,
    'exhaust.pipeLen':pipe, 'exhaust.tailLen':f1?.21:sport?.4:.52, 'exhaust.diameter':diameter,
    'exhaust.dwgGain':gain, 'exhaust.dwgIdleDb':3, 'exhaust.mufflerType':silencer,
    'exhaust.bankDelay':delay, 'exhaust.merge':layout==='V6', 'exhaust.length':primary+pipe,
    'exhaust.primaryLens':id==='SF26'?'0.36,0.38,0.37,0.372,0.368,0.367':id==='RB22'?'0.31,0.295,0.325,0.318,0.309,0.30':'',
    'exhaust.resonatorLen':sport?0:.28, 'exhaust.legacy':sport?.19:.23,
    'exhaust.noise':f1?.044:.025, 'exhaust.scream':f1?.39:sport?.2:.04, 'exhaust.screamStart':.64,
    'dist.drive':1.25, 'dist.rpmDrive':1.4, 'dist.loadDrive':1.3,
    'intake.level':sport?.47:.31, 'intake.tone':f1?1420:sport?880:705,
    'turbo.enabled':turbo,'turbo.level':.21,'turbo.whoosh':.09,'turbo.lag':.24,
    'turbo.spoolRPM':f1?4300:sport?2550:1930, 'turbo.whistleMax':f1?5100:3800,
    'pops.crackle':0, 'pops.backfire':0, 'pops.bangs':0, 'trans.whine':f1?.11:.022,
    'trans.straightCut':f1, 'vib.panels':0,'vib.exhaust':0,'vib.lash':0,
    'acc.alternator':0, 'acc.injectors':0, 'acc.fuelPump':0, 'acc.chain':0, 'acc.belt':0,
  };
  const group = {id, idle, limit, rows:[]};
  for (let k=0;k<=7;k++) {
    const rpm = Math.round(idle*Math.pow(limit/idle,k/7));
    const cycles = Math.round((k===0?2.1:1.32)*rpm/120);
    const size = Math.round(cycles*rate*0.5*120/rpm);
    const data = {rpm, cycles, size};
    for (let layer=0;layer<2;layer++) {
      const throttle = layer ? .94 : k ? .095 : .015;
      const dsp = new EngineDSP(rate, {params, rpm, throttle, seed:20571+idx*47+k*13});
      const tracks = STEMS.map(()=>[new Float32Array(block),new Float32Array(block)]);
      const src = new Float32Array(Math.ceil((size*2+rate*.72)/block)*block);
      const levels = [f1?.48:.59,1.05,sport?.52:.40,.32,0,f1?.32:.14,0,0];
      for(let i=0;i<src.length;i+=block){
        dsp.render(tracks,block,[rpm],[throttle]);
        for(let t=0;t<tracks.length;t++){
          if(!levels[t]) continue;
          const [l,r]=tracks[t];
          for(let j=0;j<block;j++) src[i+j]+=(l[j]+r[j])*.5*levels[t];
        }
      }
      writeFileSync(join(out,id+'-'+k+'-'+layer+'.f32'),src);
    }
    group.rows.push(data);
  }
  meta.push(group);
  console.log(id,layout,idle,limit);
}
writeFileSync(join(out,'notes.json'),JSON.stringify(meta));
