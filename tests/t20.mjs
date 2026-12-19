// GRANA 2.0 in the browser build: the colours (FOSFORO). GLO > SCHERMO: COLORE PER MOTORE / PER PRESET, the preset's colour
// node tests/t20.mjs web/grana.wasm firmware/gen/bank_default.bin
import fs from 'fs';
const W = process.argv[2], BANK = process.argv[3];
const { instance } = await WebAssembly.instantiate(fs.readFileSync(W), {});
const e = instance.exports, mem = () => new Uint8Array(e.memory.buffer);
mem().set(fs.readFileSync(BANK), e.bank_buf());
e.init();
let ms = 0, frames = 0, ok = 0, bad = 0;
const BTN = { GLO: 7, SAVE: 9 };
function run(t) { for (let i = 0; i < t; i++) { ms++; e.step(ms); while (frames < ms * 44.1) { e.audio(); frames += 256; } } }
function press(b) { e.button(BTN[b], 1); run(30); e.button(BTN[b], 0); run(200); }
const page = () => e.state() & 31;
const ground = () => new Uint16Array(e.memory.buffer, e.fb(), 240 * 240)[3];   // the header's ground
const c565 = (h) => { const r = parseInt(h.slice(0, 2), 16), g = parseInt(h.slice(2, 4), 16), b = parseInt(h.slice(4, 6), 16); return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; };
const BG = { VERDE: c565('060a10'), AMBRA: c565('0d0904'), GHIACCIO: c565('05080f'), ROSSO: c565('0b0506'), VIOLA: c565('08060f') };
function check(name, cond, info = '') { if (cond) ok++; else bad++; console.log((cond ? 'OK  ' : 'NO  ') + name + (info ? '  ' + info : '')); }
run(1000);
check("l'apertura nel colore del motore (CLASSICO: AMBRA)", new Uint16Array(e.memory.buffer, e.fb(), 240 * 240)[5 * 240 + 3] === BG.AMBRA);
run(3500);
check('CLASSICO: AMBRA', ground() === BG.AMBRA, ground().toString(16));
for (let i = 0; i < 5; i++) press('GLO');
check('GLO x5: SCHERMO', page() === 30, 'page ' + page());
e.enc(3, 3); run(100);   // 2.0.3: turning PRESET puts COLORE on PRESET (the preset's colour unchanged: MOTORE)
check('PRESET girato: COLORE su PRESET, colore del preset MOTORE: ancora AMBRA', ground() === BG.AMBRA);
e.enc(3, 4); run(100);
check('PRESET ROSSO', ground() === BG.ROSSO, ground().toString(16));
e.enc(3, 1); run(100);
check('PRESET VIOLA', ground() === BG.VIOLA, ground().toString(16));
e.enc(1, 1); run(1600);
check('PER PRESET: cambiando motore il colore resta', ground() === BG.VIOLA, ground().toString(16));
for (let i = 0; i < 5; i++) press('GLO');   // ALGORITHM opened MOTORE: back to SCHERMO
e.enc(2, -1); run(100);
check('PER MOTORE: STIRAMENTO = GHIACCIO', ground() === BG.GHIACCIO, ground().toString(16));
e.enc(1, 2); run(1600);
check('RISONATORE = VERDE', ground() === BG.VERDE, ground().toString(16));
{   // the flash of ALGORITHM: the new engine's name underlined in its own colour at once (2.0.1)
  e.enc(1, -1); for (let i = 0; i < 3; i++) { ms++; e.step(ms); }
  const rule = new Uint16Array(e.memory.buffer, e.fb(), 240 * 240)[(144 + 4 + 56) * 240 + 120];
  check('lampo di ALGORITHM: FORMANTI nel suo colore (VIOLA) subito', rule === c565('c77dff'), rule.toString(16));
  e.enc(1, 1); run(1600);
}
for (let i = 0; i < 5; i++) press('GLO');
e.enc(2, 4); run(100);      // COLORE: MOTORE -> PRESET -> VERDE -> AMBRA -> GHIACCIO
check('COLORE fisso GHIACCIO', ground() === BG.GHIACCIO, ground().toString(16));
e.enc(1, -3); run(1600);
check('COLORE fisso: cambiando motore resta GHIACCIO', ground() === BG.GHIACCIO, ground().toString(16));
e.enc(1, 3); run(1600);
for (let i = 0; i < 5; i++) press('GLO');
e.enc(2, -4); run(100);
// the colour saved with the preset: SAVE on P1 (taken: SAVE held), then the record's byte
e.enc(1, -3); run(1600);
e.enc(2, 1); run(100);
for (let i = 0; i < 5; i++) press('GLO');
press('SAVE'); e.button(BTN.SAVE, 1); run(1300); e.button(BTN.SAVE, 0); run(500);
e.presets_out(); run(10);
const st = mem().subarray(e.store(), e.store() + e.store_len()), U = 4 + 2048;
check('il preset salvato porta il colore VIOLA (used = 1 | 5 << 1)', st[U + 3] === 11, 'used ' + st[U + 3]);
console.log(`\n${ok} OK, ${bad} NO`);
