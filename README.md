# Mario Texture's GRANA

**A granular sample player for the M-VAVE FM-1**, in the spirit of the MicroGranny 2: four layers of samples played by
a cloud of grains, lo-fi effects, arpeggiator, sequencer, 64 named presets and a browser editor to load your own samples
and install the firmware.

*[Versione italiana: LEGGIMI.md](LEGGIMI.md)*

> The interface (screen and editor) is in **Italian**; this page explains what the names mean.

> Unofficial firmware: not made or endorsed by M-VAVE. It installs and uninstalls over USB; to go back to the stock
> firmware, reinstall it with the official updater or the [FM-1 Firmware Hub](https://fm1.designburgapps.com).
> Use at your own risk.

Version **2.0.3**: a new look (FOSFORO). The sound and the controls are those of 1.9.6, tested on a real FM-1 (black
keys), with the external source (SORGENTE: Zoom H2n as microphone and as SD reader, phone) since 1.9.4.

## Install

1. From the [Releases](../../releases) page download the editor `grana-editor-X.Y.Z.html` and open it in **Chrome or
   Edge** (it needs Web MIDI and WebUSB).
2. Try GRANA in the page's simulator: it is the same code that runs on the FM-1.
3. Choose your samples (see below), connect the FM-1 over USB and press **Installa** (install). Stay on the tab until
   it is done.
4. **GRANA + Bluetooth** variant: with its checkbox the FM-1 connects by itself to a BLE-MIDI controller (SMC-Mixer,
   SMC-PAD…). Its code is longer, so it leaves a little less room for samples.

The packages `grana-X.Y.Z.fwsc` (and `-bluetooth`) in the Releases hold the stock sounds, for those who install with
other tools.

**Recovery**: if something goes wrong, power the FM-1 on while holding **OCT−**: only the USB updater starts. The
`rescue/` folder has the tools and the instructions (`rescue/LEGGIMI.txt`, in Italian) for the worst case.

## Samples

- **Factory bank** (*banca di fabbrica*): lives inside the firmware, changes only by reinstalling (about 440 KB,
  390 KB with Bluetooth).
- **User bank** (*banca utente*): 276 KB in a separate area of the FM-1's memory; sent from the editor with
  *Invia la banca utente all'FM-1*, **without reinstalling**, and kept when GRANA is updated.
- Each sample at **22 kHz** or **11 kHz** (half the space, even more grit) and **HIFI** (16 bit) or **LOFI** (8 bit)
  in RAM. All at 11 kHz you get about two minutes of samples; the editor shows the room left.
- The user bank can be saved to and opened from a `.grnb` file (the bank exactly as the FM-1 stores it); presets go to a
  `.grnp` file from the Preset section.
- Up to 48 samples in all. Eight stock sounds, synthesised by `tools/make_samples.py`.

## The sound

- **Four engines** on ALGORITHM, each with its own character and a MOTORE page of four knobs: CLASSICO (the granulator
  as always, with RITMO tempo-locked grains, CAOS, musical INTERVALLI and GLISSANDO), STIRAMENTO (time stands still: endless pads), FORMANTI (the pitch moves, the timbre stays: voices and
  instruments natural far from their pitch), RISONATORE (the grains pluck strings tuned to the note: an instrument from
  any sample, from string to bell). Two factory presets an engine (P9–P14).
- Up to 4 layers played together (SOVRAPPOSTI) or split across the keyboard (SPLIT), each with its own pitch, start,
  area, pan, volume and share of grains.
- Grains: size, density, spray, jitter, skip, direction, reverse, four windows; free or frozen scan, dice.
- Multimode filter (24 dB ladder, 12 dB, band-pass, 12/24 dB high-pass, notch) with slow movement.
- MODULAZIONE (modulation): VELVET (chorus, flanger, phaser and what lies between) or METALLO (ring modulator and
  frequency shifter).
- NASTRO (tape): ping-pong echo, repeats in time or at random (beat repeat), reverse echoes, tape echo with wow and
  flutter, freeze.
- Plate reverb (Jon Dattorro's figure) with shimmer; compressor; **12-bit** output (or 16).
- Two LFOs with many destinations, arpeggiator, 64-step sequencer, SCALES that snap the keys, drone, freeze, crush.
- **External source** (1.9.x): a USB microphone (e.g. the Zoom H2n as audio interface, through a powered hub), the
  phone or computer over USB, or the WAVs of an SD card or USB stick, granulated live on a layer.
- MIDI: USB and TRS jack always on, MIDI LEARN (32 mappings), clock in and out, RICEVI filter (all / clock only / one
  channel); SMC-Mixer and the M-VAVE SMK-25 keyboard over Bluetooth.

## The pages

Each button opens its pages, pressed again it goes to the next. KNOB 1–4 are the
page's four parameters. Names as on the screen.

| Button | Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- | --- |
| HOME | STRATI | STRATO 1 | STRATO 2 | STRATO 3 | STRATO 4 |
|  | SPLIT | DISPOSIZIONE | SPLIT 1 | SPLIT 2 | SPLIT 3 |
|  | QUANTITA' | LIVELLO 1 | LIVELLO 2 | LIVELLO 3 | LIVELLO 4 |
|  | PITCH STRATI | PITCH 1 | PITCH 2 | PITCH 3 | PITCH 4 |
|  | INI/AREA 1-2 | INIZIO 1 | AREA 1 | INIZIO 2 | AREA 2 |
|  | INI/AREA 3-4 | INIZIO 3 | AREA 3 | INIZIO 4 | AREA 4 |
|  | SORGENTE | TIPO | STRATO | INGRESSO | MONITOR / SEZIONI |
| FX | FILTRO | MODO | FREQUENZA | RISONANZA | MOVIMENTO |
|  | MODULAZIONE | TIPO | VELOCITA' | PROFONDITA' | MIX |
|  | NASTRO | MODO | TEMPO | RITORNO | MIX |
|  | NASTRO 2 | VARIAZIONE | TONO | PASSO | RIP. A CASO |
|  | RIVERBERO | MIX | CODA | TONO | MODULAZIONE |
|  | RIVERBERO 2 | SHIMMER | INTERVALLO | TONO | DIFFUSIONE |
| SEL | MOTO | POSIZIONE | AREA | SCAN | DIREZIONE |
|  | MOTO 2 | JITTER | SALTO | DADO | OGNI |
| ENV | FORMA | FINESTRA | REVERSE | ATTACCO | RILASCIO |
|  | TASTIERA | RETRIG | TASTO | SCALA | TONICA |
| LFO | LFO 1 | FORMA | VELOCITA' | INTENSITA' | DESTINAZIONE |
|  | LFO 2 | FORMA | VELOCITA' | INTENSITA' | DESTINAZIONE |
|  | SPECIALI | DRONE | FREEZE | CRUSH | MOTORE |
| EDIT | GRANI | DIMENSIONE | DENSITA' | SPRAY | PITCH |
|  | MOTORE: CLASSICO | RITMO | CAOS | INTERVALLI | GLISSANDO |
|  | MOTORE: STIRAMENTO | VELOCITA' | SFOCATURA | ARMONICI | DERIVA |
|  | MOTORE: FORMANTI | FORMANTE | LARGHEZZA | RESPIRO | VIBRATO |
|  | MOTORE: RISONATORE | DECADIMENTO | TIMBRO | DISPERSIONE | MIX |
| GLO | VOLUMI | VOLUME 1 | VOLUME 2 | VOLUME 3 | VOLUME 4 |
|  | PAN STRATI | PAN 1 | PAN 2 | PAN 3 | PAN 4 |
|  | FX STRATI | FX 1 | FX 2 | FX 3 | FX 4 |
|  | MIX | STEREO | COMPRESSORE | USCITA | VOLUME |
|  | SCHERMO (2.0) | COLORE | PRESET | KNOB (2.0.3) | |
| ARP | ARP | MODO | DIVISIONE | OTTAVE | GATE |
| SEQ | SEQ | TEMPO | SWING | PASSI | DIVISIONE |
| GLO | MIDI | CLOCK | RICEVI | LEARN | CANCELLA |
| | BT (GRANA + Bluetooth only) | BLUETOOTH | DISPOSITIVO | MODO | AVVIO |


A few words: STRATI layers · QUANTITA' share of grains · INI/AREA start and area · NASTRO tape · RIVERBERO reverb ·
MOTO motion · FORMA shape (envelope) · TASTIERA keyboard (SCALA scale, TONICA root) · SPECIALI specials · MOTORE engine (STIRAMENTO stretch, FORMANTI formants, RISONATORE resonator) ·
GRANI grains · VOLUMI volumes · USCITA output (12/16 bit) · RICEVI receive.

Other controls: HOME held = HOLD; SEL held = dice; ALGORITHM = engine (opens MOTORE); SELECT = with a WAV from the SD on a layer: the next or previous WAV of its folder (on the SEL pages: its sections); with a live source in FREEZE: the scan inside the frozen window (in REC: the position); PRESETS = the 64 presets;
SAVE = save (the knobs write the name); PLAY/REC = sequencer; OCT−/OCT+ = octave.

At the top: the preset's name on the left, its number in the middle, the battery on the right (in the screen's colour,
its last bar blinking red when nearly empty, white in ROSSO; a bolt on USB power). MIDI CC 110–114: the engine and its four knobs;
115–118: FX STRATI.

FX STRATI (GLO, third press, 1.9.4): how much of each layer goes through the effects. 100% (the default) = as always;
DIRETTO (0%) = past every effect (filter, VELVET/METALLO, crush, NASTRO and reverb), only the compressor and the volume;
in between, part of each. Presets of earlier versions come in at 100%.

The PLAY LED blinks green on the beat while the sequencer runs (1.9.5).

## The screen (2.0)

The FOSFORO look: antialiased IBM Plex Mono letters, each knob on its own card, the sound drawn shaded in its layer's
tint, and an opening in which a line drawing of a grana wheel, on a scope's grid, comes apart into grains.
Six colours: VERDE (green), AMBRA (amber), GHIACCIO (ice blue), ROSSO (red), VIOLA (violet), BIANCO (white).
GLO > SCHERMO, **COLORE**: MOTORE (each engine its own: CLASSICO amber, STIRAMENTO ice, FORMANTI violet, RISONATORE
green), PRESET (the colour saved in the preset in use; the opening uses the preset GRANA starts with) or one of the six
for everything, the opening included. **PRESET**: the colour of the preset in use (MOTORE: its engine's), saved with
SAVE; it acts only with COLORE on PRESET. COLORE is a setting, not part of the presets. Presets of earlier versions
come in as MOTORE.
**KNOB** (2.0.3): GRANDE, turning a knob shows its name and value large over the sound; FILA, only its card lights
up and the sound stays in view; GRIGLIA, two rows of two with longer names. A setting (starts as GRANDE). Turning
PRESET sets COLORE to PRESET.

## The sequencer

- **Step by step** (REC with the sequencer stopped): each note, from the keys or MIDI, goes into the marked step with the
  position of that moment; OCT− = rest, OCT+ = tie, SELECT = position, PRESETS moves the marked step.
- **Live** (1.9.6, REC with the sequencer playing, REC LIVE on screen): notes played (keys, MIDI over USB, TRS or
  Bluetooth) go to the nearest step of the grid and replace what was there; of a chord, the first note. SELECT picks the
  grid (QUANTIZZA 1, 2, 4 or 8 steps, remembered); OCT−/OCT+ = octave.
- **SEQ + OCT−** clears the whole sequence; **SEQ + OCT+** undoes the last recorded pass (again: puts it back).
  In REC, holding SEQ for 1 second also clears it.

## M-VAVE SMK-25 keyboard over Bluetooth (1.9.5)

BT page, MODO **SMK-25** (or AUTO with "SMK" in the name), the keyboard's factory settings (the 8-pad one):
keys = notes; knobs 1–4 = the page's knobs, 5–8 = position, area, size, density (turn knob 1 first: GRANA finds the
CCs by itself and whether they are absolute or relative); pads bank A = MUTE layers 1–4, FREEZE, DICE, DRONE, HOLD;
pads bank B = the pages moto, grani, forma, filtro, nastro, riverbero, LFO 1, speciali; pitch strip = ±2 semitones;
mod strip = SCAN; sustain pedal = HOLD; PLAY / STOP / REC = sequencer; ◀◀ ▶▶ = presets.

## The external source (SORGENTE)

HOME, after STRATI and the other layer pages. **TIPO** (type): OFF, TEL/PC (phone or computer over USB), MIC USB (a USB
microphone or audio interface, also behind a powered hub), CAMP SD and FLUSSO SD (the WAVs of an SD card or USB stick,
FAT16/FAT32, PCM 8/16/24 bit, mono or stereo, 11.025 to 96 kHz). **STRATO**: the layer that plays the source (or, on the
STRATI page, turn past the last sample to ESTERNA); one at a time. **INGRESSO** (input gain) and **MONITOR** (direct listening).
- Live (TEL/PC, MIC USB): the grains read the last ~0.74 s. The SEL button on SORGENTE (or FREEZE in SPECIALI) freezes
  the window; on the other pages SELECT moves the scan by hand inside the frozen window (1% a click).
- CAMP SD: the WAV becomes a sample, in 0.73 s sections held in RAM; K4 SEZIONI = RIPETI (repeat) or AVANZA (SCAN moves on
  to the next section). FLUSSO SD: the WAV streams like a live input.
- File browser: on SORGENTE the SEL button opens the folders, SELECT scrolls, SEL opens or picks, HOME goes up.
- SELECT on the other pages: the next or previous WAV of the same folder (unreadable ones skipped, wrapping round; it
  starts when the knob rests and releases the freeze); on the SEL (MOTO) pages, the WAV's sections. With no external
  layer SELECT does nothing.
- The editor has a converter ("Campioni su SD o chiavetta") that prepares compatible WAVs from other formats.

## Building

You need Linux x86-64 (or Docker), Python 3 with Pillow, the JieLi toolchain and three files of the JieLi AC79 SDK
(`uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`, Apache-2.0, not included here).

```sh
tools/get_toolchain.sh                         # the JieLi toolchain in ~/.jieli
export AC79_SDK=~/fw-AC79_AIoT_SDK             # with cpu/wl82/tools/ inside
./build.sh --release 2.0.3 [--bt]            # build/grana-2.0.3[-bluetooth].fwsc, build/grana-app[-bt].bin
sh web/build_wasm.sh                           # web/grana.wasm, the simulator (clang with wasm32)
python3 web/make_page.py 2.0.3 FM-1_950 FM-1_960   # web/grana-editor.html
```

Simulator tests: `node tests/t16.mjs web/grana.wasm <1.5's grana.wasm> firmware/gen/bank_default.bin`,
`node tests/t_smc.mjs web/grana.wasm firmware/gen/bank_default.bin`, `node tests/t_midi.mjs …`.

## Credits and licence

GRANA is by **Mario Texture**, written with the help of Claude (Anthropic). It is free software under
**GPL-3.0-only** (`LICENSE`): whoever distributes a firmware built from here must give its source too, under the same
licence.

Built on [Dinghy](https://github.com/zvenson/dinghy) (zvenson), which uses the platform of
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) as
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it. Bluetooth: [Optimist](https://github.com/w0ts/optimist)'s
stack (w0ts), the glue after fm1-dock (Joakim Eriksson) and the SMC-Mixer mode after
[Hortator](https://github.com/DeadActive/hortator) (DeadActive). Details in `LICENSING.md`.

"M-VAVE" and "FM-1" are trademarks of their owners.
