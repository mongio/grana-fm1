// GRANA 1.9.6: live REC (REC with PLAY), its grid on SELECT, chords, OCT as octaves, SEQ+OCT- clear, SEQ+OCT+ undo.
//   node tests/t_rt.mjs web/grana.wasm firmware/gen/bank_default.bin
import fs from 'fs';
const [W, BANK] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(fs.readFileSync(W), {});
const e = instance.exports, M = () => new Uint8Array(e.memory.buffer);
M().set(fs.readFileSync(BANK), e.bank_buf()); e.init();
let ms = 0, fr = 0; const run = (t) => { for (let i = 0; i < t; i++) { ms++; e.step(ms); while (fr < ms * 44.1) { e.audio(); fr += 256; } } };
const BTN = { OCT_DOWN: 0, OCT_UP: 1, SEQ: 11, PLAY: 12, REC: 13 };
const press = (b) => { e.button(BTN[b], 1); run(20); e.button(BTN[b], 0); run(20); };
const seq = () => Array.from(M().slice(e.seq_notes(), e.seq_notes() + 64));
const slen = () => M()[e.par() + 30] + 1;
const playing = () => e.dbg(3) | 0;
let ok = 0, bad = 0; const check = (n, c, i = '') => { c ? ok++ : bad++; console.log((c ? 'OK  ' : 'NO  ') + n + (i !== '' ? '  ' + i : '')); };
const note = (n) => { e.midi(0x90, n, 100); run(3); e.midi(0x80, n, 0); };
run(4000);
// empty, then PLAY and REC
press('SEQ'); e.button(BTN.SEQ, 1); run(20); e.button(BTN.OCT_DOWN, 1); run(20); e.button(BTN.OCT_DOWN, 0); e.button(BTN.SEQ, 0); run(20);
check('SEQ+OCT-: sequenza vuota', seq().slice(0, slen()).every((v) => v === 0), seq().slice(0, 8).join(','));
press('PLAY'); run(300); press('REC'); run(50);
const st0 = playing(); note(72); run(5);
let s = seq(), w = s.findIndex((v) => v === 72);
check('REC+PLAY: la nota va in un passo', w >= 0, 'passo ' + w + ' (suonava ' + st0 + ')');
check('… vicino a dove suonava', w >= 0 && (Math.abs(w - st0) <= 1 || Math.abs(w - st0) === slen() - 1), w + ' / ' + st0);
// a chord: only the first
run(137); const c0 = seq().filter((v) => v >= 2).length;
e.midi(0x90, 60, 100); e.midi(0x90, 64, 100); e.midi(0x90, 67, 100); run(3); e.midi(0x80, 60, 0); e.midi(0x80, 64, 0); e.midi(0x80, 67, 0); run(5);
s = seq();
check('accordo: solo la prima nota', s.filter((v) => v >= 2).length === c0 + 1 && s.includes(60) && !s.includes(64) && !s.includes(67), s.filter((v) => v >= 2).join(','));
// the grid: 4 steps
e.enc(0, 1); run(20); e.enc(0, 1); run(20);
for (let k = 0; k < 6; k++) { run(97 + k * 31); note(80 + k); }
s = seq();
const idx = s.map((v, i) => (v >= 80 && v <= 85 ? i : -1)).filter((i) => i >= 0);
check('QUANTIZZA 4 PASSI: note solo sui passi 1, 5, 9…', idx.length > 0 && idx.every((i) => i % 4 === 0), idx.join(','));
// OCT in live: no rest, no tie written
const before = seq().join(',');
press('OCT_UP'); press('OCT_DOWN');
check('OCT+/OCT- dal vivo: nessuna pausa o legatura scritta', seq().join(',') === before);
// undo, again = redo
const now = seq().join(',');
e.button(BTN.SEQ, 1); run(20); e.button(BTN.OCT_UP, 1); run(20); e.button(BTN.OCT_UP, 0); e.button(BTN.SEQ, 0); run(20);
check('SEQ+OCT+: undo cambia la sequenza', seq().join(',') !== now);
e.button(BTN.SEQ, 1); run(20); e.button(BTN.OCT_UP, 1); run(20); e.button(BTN.OCT_UP, 0); e.button(BTN.SEQ, 0); run(20);
check('SEQ+OCT+ di nuovo: torna com\'era', seq().join(',') === now);
// clear then undo
e.button(BTN.SEQ, 1); run(20); e.button(BTN.OCT_DOWN, 1); run(20); e.button(BTN.OCT_DOWN, 0); e.button(BTN.SEQ, 0); run(20);
check('SEQ+OCT- in REC: cancellata', seq().every((v) => v === 0));
e.button(BTN.SEQ, 1); run(20); e.button(BTN.OCT_UP, 1); run(20); e.button(BTN.OCT_UP, 0); e.button(BTN.SEQ, 0); run(20);
check('undo dopo la cancellazione: torna', seq().join(',') === now);
// step by step still: STOP, then REC, note, rest
press('REC'); press('PLAY'); run(50); press('REC');
note(50); press('OCT_DOWN'); press('OCT_UP');
s = seq();
check('solo REC: passo per passo (nota, pausa, legatura)', s[0] === 50 && s[1] === 0 && s[2] === 1, s.slice(0, 4).join(','));
console.log(`\n${ok} OK, ${bad} NO`);
process.exit(bad ? 1 : 0);
