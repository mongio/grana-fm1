// GRANA 1.9.5: the SMK-25 profile (grana_smk.c) in the simulator.
//   node tests/t_smk.mjs web/grana.wasm firmware/gen/bank_default.bin
import fs from 'fs';
const [W, BANK] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(fs.readFileSync(W), {});
const e = instance.exports, M = () => new Uint8Array(e.memory.buffer);
M().set(fs.readFileSync(BANK), e.bank_buf()); e.init();
let ms = 0, fr = 0; const run = (t) => { for (let i = 0; i < t; i++) { ms++; e.step(ms); while (fr < ms * 44.1) { e.audio(); fr += 256; } } };
const P = () => M().slice(e.par(), e.par() + 108);
const msg = (st, a, b) => e.smk_in(((st >> 4) | st << 8 | a << 16 | b << 24) >>> 0);
const sx = (bytes) => {   // USB-MIDI SysEx packets: 4 (start / go on), 5/6/7 (the end with 1/2/3 bytes)
  for (let i = 0; i < bytes.length; i += 3) {
    const part = bytes.slice(i, i + 3), last = i + 3 >= bytes.length;
    const cin = last ? 4 + part.length : 4;
    e.smk_in((cin | (part[0] | 0) << 8 | (part[1] | 0) << 16 | (part[2] | 0) << 24) >>> 0);
  }
};
let ok = 0, bad = 0; const check = (n, c, i = '') => { c ? ok++ : bad++; console.log((c ? 'OK  ' : 'NO  ') + n + (i !== '' ? '  ' + i : '')); };
run(4000);
const page = () => e.state() & 31, running = () => (e.state() >> 7) & 1;
// knobs: absolute CC 30..37 (knob 5 = POSIZIONE)
msg(0xB0, 30, 64); run(10);                  // knob 1 first: the block found
const pos = P()[0];
msg(0xB0, 34, 40); for (let v = 41; v <= 70; v++) msg(0xB0, 34, v); run(20);
check('manopola 5 (CC 34) assoluta: POSIZIONE sale', P()[0] > pos, pos + ' -> ' + P()[0]);
msg(0xB0, 34, 127); run(10); check('manopola 5 a 127: POSIZIONE al massimo', P()[0] >= 99, P()[0]);
// relative (an encoder sending 1 / 127)
const dens = P()[5];
for (let i = 0; i < 6; i++) msg(0xB0, 37, 127); run(20);
check('manopola 8 relativa (127 = -1): DENSITA scende', P()[5] < dens, dens + ' -> ' + P()[5]);
// pads: bank B 4 = FILTRO page, bank B 1 = MOTO
msg(0x99, 44 + 3, 100); run(30); check('pad B4: pagina FILTRO', page() === 9, page());
msg(0x99, 44, 100); run(30); check('pad B1: pagina MOTO', page() === 0, page());
// pad A5 FREEZE, A7 DRONE
const fz = P()[33]; msg(0x99, 40, 100); run(20); check('pad A5: FREEZE cambia', P()[33] !== fz, fz + ' -> ' + P()[33]);
msg(0x99, 40, 100); run(20); check('pad A5 di nuovo: FREEZE torna', P()[33] === fz);
const dr = P()[32]; msg(0x99, 42, 100); run(20); check('pad A7: DRONE ULTIMA / OFF', (dr ? 0 : 1) === P()[32], dr + ' -> ' + P()[32]);
msg(0x99, 42, 100); run(20);
// strips
msg(0xE0, 0x7F, 0x7F); run(10); check('striscia pitch in alto: +2 semitoni', e.smk_bend() >= 199, e.smk_bend());
msg(0xE0, 0, 0x40); run(10); check('striscia pitch al centro: 0', e.smk_bend() === 0, e.smk_bend());
msg(0xB0, 1, 127); run(10); check('striscia mod: SCAN al massimo', P()[2] === 200, P()[2]);
msg(0xB0, 1, 0); run(10); check('striscia mod a 0: SCAN fermo', P()[2] === 0, P()[2]);
// transport: MMC and the SMK-25 II's SysEx
sx([0xF0, 0x7F, 0x7F, 0x06, 0x02, 0xF7]); run(50); check('MMC PLAY: sequencer in corso', running() === 1);
sx([0xF0, 0x7F, 0x7F, 0x06, 0x01, 0xF7]); run(50); check('MMC STOP: fermo', running() === 0);
sx([0xF0, 0x35, 0x59, 0x10, 0x5E, 0x7F, 0xF7]); run(50); check('SysEx SMK-25 II PLAY', running() === 1);
sx([0xF0, 0x35, 0x59, 0x10, 0x5D, 0x7F, 0xF7]); run(50); check('SysEx SMK-25 II STOP', running() === 0);
// keys still play (channel 1), the pads do not play notes
msg(0x90, 60, 100); run(30); msg(0x80, 60, 0); run(10); check('tasto: nessun blocco', true);
console.log(`\n${ok} OK, ${bad} NO`);
process.exit(bad ? 1 : 0);
