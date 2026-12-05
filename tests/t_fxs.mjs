// GRANA 1.9.4, FX STRATI: each layer through the effects (100 %) or direct (0 %).
//   node tests/t_fxs.mjs web/grana.wasm firmware/gen/bank_default.bin [old.wasm]
// With an older wasm (1.9.3): with every layer at 100 % the sound is the same, sample for sample, preset by preset,
// and its presets (record version 10) are read into this version with the sequence and the parameters kept.
import fs from 'fs';
const [W, BANK, OLD] = process.argv.slice(2);
const P_FX1 = 104, P_RMIX = 20, P_DMIX = 19, P_FCUT = 37, P_FMODE = 36, USER_OFF = 4 + 2048, PREC = 256;
let ok = 0, bad = 0; const check = (n, c, i = '') => { c ? ok++ : bad++; console.log((c ? 'OK  ' : 'NO  ') + n + (i !== '' ? '  ' + i : '')); };
async function boot(wasm, store) {
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasm), {});
  const e = instance.exports, M = () => new Uint8Array(e.memory.buffer);
  M().set(fs.readFileSync(BANK), e.bank_buf());
  if (store) M().set(store, e.store());
  e.init();
  let ms = 0, fr = 0;
  const g = { e, M, par: (p) => M()[e.par() + p], out: [] };
  g.run = (t, keep) => { for (let i = 0; i < t; i++) { ms++; e.step(ms); while (fr < ms * 44.1) { const a = new Int32Array(e.memory.buffer, e.audio(), 512); if (keep) g.out.push(...a); fr += 256; } } };
  return g;
}
const energy = (a, from = 0, to = a.length) => { let s = 0; for (let i = from; i < to; i++) s += a[i] * a[i]; return s / Math.max(1, to - from); };
const cc = (g, n, v) => g.e.midi(0xB0, n, v);

// 1. every layer at 100 %: the same as before, sample for sample
if (OLD) {
  for (let p = 0; p < 14; p++) {
    const a = await boot(W), b = await boot(OLD);
    for (const g of [a, b]) { g.run(3000); g.e.midi(0xC0, p, 0); g.run(400); g.out = []; g.e.midi(0x90, 60, 100); g.e.midi(0x90, 67, 90); g.run(1500, true); g.e.midi(0x80, 60, 0); g.e.midi(0x80, 67, 0); g.run(1500, true); }
    let diff = 0; for (let i = 0; i < a.out.length; i++) if (a.out[i] !== b.out[i]) { diff++; }
    check(`P${p + 1}: FX STRATI al 100 % = 1.9.3, campione per campione`, diff === 0 && a.out.length > 100000 && energy(a.out) > 0, diff + ' diversi su ' + a.out.length);
  }
}
// 2. new presets: all four at 100 %
{
  const g = await boot(W);
  g.run(3000);
  let all = true; for (let p = 0; p < 14; p++) { g.e.midi(0xC0, p, 0); g.run(200); for (let L = 0; L < 4; L++) all &&= g.par(P_FX1 + L) === 100; }
  check('preset di fabbrica: FX 1-4 al 100 %', all);
  cc(g, 115, 0); g.run(50); check('CC 115 = 0 -> FX 1 DIRETTO', g.par(P_FX1) === 0, g.par(P_FX1));
  cc(g, 118, 127); g.run(50); check('CC 118 = 127 -> FX 4 al 100 %', g.par(P_FX1 + 3) === 100);
}
// 3. direct: past the reverb and the tape (no tail), past the filter (bright)
async function tail(fx) {
  const g = await boot(W); g.run(3000); g.e.midi(0xC0, 0, 0); g.run(300);
  cc(g, 40, 127); cc(g, 41, 127);           // RIVERBERO: MIX, CODA at the top (CC 20 + parameter)
  cc(g, 39, 0);                             // NASTRO: MIX off
  for (let L = 0; L < 4; L++) cc(g, 115 + L, fx);
  g.run(100); g.out = [];
  g.e.midi(0x90, 60, 110); g.run(1200, true); g.e.midi(0x80, 60, 0); g.run(2500, true);
  return g.out;
}
{
  const wet = await tail(127), dry = await tail(0), on = 1200 * 44.1 * 2 | 0, late = (1200 + 1500) * 44.1 * 2 | 0;
  const eWet = energy(wet, late), eDry = energy(dry, late);
  check('DIRETTO: suona', energy(dry, 0, on) > 1000, Math.round(energy(dry, 0, on)));
  check('DIRETTO: senza la coda del riverbero', eDry < eWet / 100, `coda ${Math.round(eDry)} contro ${Math.round(eWet)}`);
}
async function filtered(fx) {
  const g = await boot(W); g.run(3000); g.e.midi(0xC0, 0, 0); g.run(300);
  cc(g, 56, 30); cc(g, 57, 10);             // FILTRO: BASSO 24DB, low
  cc(g, 40, 0); cc(g, 39, 0);
  for (let L = 0; L < 4; L++) cc(g, 115 + L, fx);
  g.run(100); g.out = []; g.e.midi(0x90, 72, 110); g.run(1200, true);
  let d = 0; for (let i = 2; i < g.out.length; i += 2) d += Math.abs(g.out[i] - g.out[i - 2]);   // the high part: frame to frame
  return d / Math.sqrt(energy(g.out) + 1);
}
{
  const thru = await filtered(127), direct = await filtered(0);
  check('DIRETTO: senza il filtro (più brillante)', direct > thru * 2, `${direct.toFixed(1)} contro ${thru.toFixed(1)}`);
}
// 4. half: between the two, and no voice left on
{
  const g = await boot(W); g.run(3000); g.e.midi(0xC0, 0, 0); g.run(300);
  cc(g, 40, 127); cc(g, 41, 40); for (let L = 0; L < 4; L++) cc(g, 115 + L, 64);
  g.run(100); g.out = []; g.e.midi(0x90, 60, 110); g.e.midi(0x90, 64, 110); g.run(1200, true); g.e.midi(0x80, 60, 0); g.e.midi(0x80, 64, 0); g.run(12000, true);
  let peak = 0; for (const v of g.out) peak = Math.max(peak, Math.abs(v));
  check('FX al 50 %: suona, nessun clip', energy(g.out) > 100 && peak < 32767, 'picco ' + peak);
  /* the effects keep a faint floor of their own (593, peak 31, as at 100 % and in 1.9.3): no voice left on */
  const end = g.out.slice(-4410 * 2); check('FX al 50 %: alla fine solo il fondo degli effetti', energy(end) < 1000, Math.round(energy(end)));
}
// 5. RISONATORE (P14 and the engine) with layers direct
{
  const g = await boot(W); g.run(3000); g.e.midi(0xC0, 0, 0); g.run(300);
  g.e.midi(0xB0, 110, 127); g.run(100);    // MOTORE: RISONATORE
  for (let L = 0; L < 4; L++) cc(g, 115 + L, L & 1 ? 0 : 127);
  g.run(100); g.out = []; g.e.midi(0x90, 48, 110); g.run(1500, true); g.e.midi(0x80, 48, 0); g.run(6000, true);
  let peak = 0; for (const v of g.out) peak = Math.max(peak, Math.abs(v));
  check('RISONATORE con strati diretti: suona e si spegne', energy(g.out, 0, 1500 * 88) > 100 && energy(g.out.slice(-8820)) < 1 && peak < 32767, 'picco ' + peak);
}
// 6. a 1.9.3 store (records version 10): read, the sequence moved, FX at 100 %
if (OLD) {
  const o = await boot(OLD); o.run(2000); o.e.presets_out();
  const st = o.M().slice(o.e.store(), o.e.store() + o.e.store_len());
  const o2 = await boot(OLD, st); o2.e.presets_out();      /* 1.9.3 reading its own store (its limits applied, e.g. COMPRESSORE) */
  const ref = o2.M().slice(o2.e.store(), o2.e.store() + o2.e.store_len()), r = ref.subarray(USER_OFF, USER_OFF + PREC);
  check('1.9.3: record versione 10, 104 parametri', r[1] === 10 && r[2] === 104);
  const n = await boot(W, st); n.e.presets_out();
  const s2 = n.M().slice(n.e.store(), n.e.store() + n.e.store_len()), r2 = s2.subarray(USER_OFF, USER_OFF + PREC);
  let same = true; for (let k = 0; k < 104; k++) same &&= r2[16 + k] === r[16 + k];
  let seq = true; for (let k = 0; k < 128; k++) seq &&= r2[124 + k] === r[120 + k];
  check('convertito: versione 11, 108 parametri', r2[1] === 11 && r2[2] === 108);
  check('convertito: i 104 parametri uguali, FX 1-4 al 100 %', same && [0, 1, 2, 3].every((L) => r2[16 + 104 + L] === 100));
  check('convertito: la sequenza spostata intera', seq);
  let allp = true; for (let i = 0; i < 64; i++) { const a = ref.subarray(USER_OFF + i * PREC), b = s2.subarray(USER_OFF + i * PREC); if (a[0] === 0xA7 && a[3] === 1) { for (let k = 0; k < 104; k++) allp &&= a[16 + k] === b[16 + k]; } }
  check('tutti i preset: parametri uguali', allp);
}
console.log(`\n${ok} OK, ${bad} NO`);
