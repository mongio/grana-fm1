# Mario Texture's GRANA

**Un granulatore di campioni per l'M-VAVE FM-1**, nello spirito della MicroGranny 2: quattro strati di campioni
suonati da una nuvola di grani, effetti lo-fi, arpeggiatore, sequencer, 64 preset con nome e un editor nel browser
per caricare i propri campioni e installare il firmware.

*[English version: README.md](README.md)*

> Firmware non ufficiale: non è fatto né approvato da M-VAVE. Si installa e si toglie via USB; per tornare al
> firmware originale basta reinstallarlo dall'editor ufficiale o dall'[FM-1 Firmware Hub](https://fm1.designburgapps.com).
> Lo usi a tuo rischio.

Versione **2.0.3**: grafica nuova (FOSFORO). Suono e comandi sono quelli della 1.9.6, provata su un FM-1 vero (tasti
neri), dalla 1.9.4 anche con la sorgente esterna (SORGENTE: Zoom H2n come microfono e come lettore di SD, telefono).

## Installazione

1. Scarica dalla pagina [Releases](../../releases) l'editor `grana-editor-X.Y.Z.html` e aprilo in **Chrome o Edge**
   (serve Web MIDI e WebUSB).
2. Prova GRANA nel simulatore della pagina: è lo stesso codice che gira sull'FM-1.
3. Scegli i campioni (vedi sotto), collega l'FM-1 via USB e premi **Installa**. Resta sulla scheda finché non finisce.
4. Variante **GRANA + Bluetooth**: con la casella apposita l'FM-1 si collega da solo a un controller BLE-MIDI
   (SMC-Mixer, SMC-PAD…). Il codice è più lungo, quindi lascia un po' meno spazio ai campioni.

I pacchetti `grana-X.Y.Z.fwsc` (e `-bluetooth`) nelle Releases contengono i campioni di serie, per chi installa con
altri strumenti.

**Recupero**: se qualcosa va storto, accendi l'FM-1 tenendo premuto **OCT−**: parte solo l'aggiornamento via USB.
Nella cartella `rescue/` ci sono gli strumenti e le istruzioni (`rescue/LEGGIMI.txt`) per il caso peggiore.

## I campioni

- **Banca di fabbrica**: sta dentro il firmware, cambia solo reinstallando (circa 440 KB, 390 KB con il Bluetooth).
- **Banca utente**: 276 KB in una zona a parte della memoria dell'FM-1; si manda dall'editor con
  *Invia la banca utente all'FM-1*, **senza reinstallare**, e resta anche quando si aggiorna GRANA.
- Ogni campione a **22 kHz** o **11 kHz** (metà spazio, ancora più grana) e **HIFI** (16 bit) o **LOFI** (8 bit) in RAM.
  Tutto a 11 kHz si arriva a circa due minuti di campioni; l'editor mostra lo spazio che resta.
- La banca utente si salva e si riapre come file `.grnb` (la banca così come la tiene l'FM-1); i preset si salvano in un
  file `.grnp` dalla sezione Preset.
- Fino a 48 campioni in tutto. Otto suoni di serie, sintetizzati da `tools/make_samples.py`.

## Il suono

- **Quattro motori** scelti con ALGORITHM, ognuno con il suo carattere e una pagina MOTORE con quattro knob propri:
  CLASSICO (il granulatore di sempre, con RITMO, CAOS, INTERVALLI e GLISSANDO), STIRAMENTO (il tempo si ferma: tappeti infiniti), FORMANTI (l'intonazione
  cambia, il timbro resta: voci e strumenti naturali anche lontano dall'originale), RISONATORE (i grani pizzicano corde
  accordate sulla nota: da qualsiasi campione uno strumento, dalla corda alla campana). Due preset di fabbrica per motore
  (P9–P14).
- Fino a 4 strati suonati insieme (SOVRAPPOSTI) o divisi sulla tastiera (SPLIT), ognuno con intonazione, inizio, area,
  pan, volume e quantità di grani propri.
- Grani: dimensione, densità, spray, jitter, salto, direzione, reverse, quattro finestre; scansione libera o ferma, dado.
- Filtro multimodo (ladder 24 dB, 12 dB, banda, passa-alto 12/24 dB, notch) con movimento lento.
- MODULAZIONE: VELVET (chorus, flanger, phaser e le vie di mezzo) o METALLO (ring modulator e frequency shifter).
- NASTRO: eco ping-pong, ripetizioni a tempo o a caso (beat repeat), echi al contrario, eco a nastro con wow e flutter,
  congelamento.
- Riverbero plate (struttura di Jon Dattorro) con shimmer; compressore; uscita a **12 bit** (o 16).
- Due LFO con molte destinazioni, arpeggiatore, sequencer a 64 passi, SCALE con aggancio dei tasti, drone, freeze, crush.
- MIDI: USB e presa TRS sempre attive, MIDI LEARN (32 associazioni), clock in e out, filtro RICEVI; SMC-Mixer e tastiera M-VAVE SMK-25 via Bluetooth.
- **Sorgente esterna** (1.9.x): un microfono USB (per esempio lo Zoom H2n come interfaccia audio, tramite hub alimentato),
  il telefono o il computer via USB, oppure i WAV di una SD o chiavetta, granulati dal vivo su uno strato.

## Le pagine

Ogni pulsante apre le sue pagine, premuto di nuovo passa alla successiva. KNOB 1–4 sono i quattro parametri della pagina.

| Pulsante | Pagina | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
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
| | BT (solo GRANA + Bluetooth) | BLUETOOTH | DISPOSITIVO | MODO | AVVIO |

Altri comandi: HOME tenuto = HOLD; SEL tenuto = dado; ALGORITHM = motore (apre MOTORE); SELECT = con un WAV della SD su uno strato: il WAV seguente o precedente della sua cartella (nelle pagine SEL: le sue sezioni); con una sorgente live in FREEZE: lo scan dentro la finestra congelata
(in REC: la posizione); PRESETS = i 64 preset;
SAVE = salva (le manopole scrivono il nome); PLAY/REC = sequencer; OCT−/OCT+ = ottava.

In alto: a sinistra il nome del preset, al centro il suo numero, a destra la batteria (nel colore dello schermo;
l'ultima tacca rossa che lampeggia quando è quasi scarica, bianca nel colore ROSSO; un fulmine quando l'FM-1 è
alimentato via USB). CC MIDI 110–114: motore e i suoi
quattro knob; 115–118: FX STRATI.

FX STRATI (GLO, terza volta, 1.9.4): per ogni strato quanto passa dagli effetti. 100% (di partenza) = come sempre, tutto
dagli effetti; DIRETTO (0%) = senza nessun effetto (filtro, VELVET/METALLO, crush, NASTRO e riverbero), solo compressore e
volume; in mezzo, una parte e l'altra. I preset delle versioni precedenti arrivano al 100%.

Il LED di PLAY lampeggia verde a tempo mentre il sequencer suona (1.9.5).

## Lo schermo (2.0)

La grafica FOSFORO: caratteri IBM Plex Mono sfumati, ogni knob sulla sua scheda, il suono disegnato sfumato nella tinta
del suo strato, e un'apertura in cui una forma di grana disegnata a linee, su una griglia da oscilloscopio, si sgrana.
Sei colori: VERDE, AMBRA, GHIACCIO, ROSSO, VIOLA, BIANCO.
GLO > SCHERMO, **COLORE**: MOTORE (ogni motore il suo: CLASSICO ambra, STIRAMENTO ghiaccio, FORMANTI viola, RISONATORE
verde), PRESET (il colore salvato nel preset in uso; l'apertura usa quello del preset con cui GRANA riparte) oppure uno
dei sei per tutto, apertura compresa. **PRESET**: il colore del preset in uso (MOTORE: quello del suo motore), salvato
con SAVE; conta solo con COLORE su PRESET. COLORE è un'impostazione, non sta nei preset. I preset delle versioni
precedenti arrivano come MOTORE.
**KNOB** (2.0.3): GRANDE, girando un knob il suo nome e il valore compaiono in grande sopra il suono; FILA, resta solo
la sua scheda illuminata e il suono si vede sempre; GRIGLIA, due file da due con i nomi più lunghi. È un'impostazione
(parte da GRANDE). Girando PRESET, COLORE passa da solo su PRESET.

## Il sequencer

- **Passo per passo** (REC a sequencer fermo): ogni nota, dai tasti o via MIDI, va nel passo segnato con la posizione del
  momento; OCT− = pausa, OCT+ = legatura, SELECT = posizione, PRESETS sposta il passo segnato.
- **Dal vivo** (1.9.6, REC con il sequencer in PLAY, sullo schermo REC LIVE): le note suonate (tasti, MIDI USB, TRS o
  Bluetooth) vanno nel passo più vicino della griglia e sostituiscono quello che c'era; di un accordo resta la prima nota.
  SELECT sceglie la griglia (QUANTIZZA 1, 2, 4 o 8 passi, resta memorizzata); OCT−/OCT+ = ottava.
- **SEQ + OCT−** cancella tutta la sequenza; **SEQ + OCT+** annulla l'ultimo giro registrato (di nuovo: lo rimette).
  In REC anche SEQ tenuto 1 secondo cancella la sequenza.

## Tastiera M-VAVE SMK-25 via Bluetooth (1.9.5)

Pagina BT, MODO **SMK-25** (o AUTO con "SMK" nel nome), impostazioni di fabbrica della tastiera (quella a 8 pad):
tasti = note; manopole 1–4 = i knob della pagina, 5–8 = posizione, area, dimensione, densità (gira prima la manopola 1:
GRANA riconosce da solo i CC e se sono assoluti o relativi); pad banco A = MUTE strati 1–4, FREEZE, DADO, DRONE, HOLD;
pad banco B = pagine moto, grani, forma, filtro, nastro, riverbero, LFO 1, speciali; striscia pitch = ±2 semitoni;
striscia mod = SCAN; pedale sustain = HOLD; PLAY / STOP / REC = sequencer; ◀◀ ▶▶ = preset.

## La sorgente esterna (SORGENTE)

HOME, dopo STRATI e le altre pagine degli strati. **TIPO**: OFF, TEL/PC (telefono o computer via USB), MIC USB (un
microfono o un'interfaccia audio USB, anche dietro un hub alimentato), CAMP SD e FLUSSO SD (i WAV di una SD o chiavetta,
FAT16/FAT32, PCM 8/16/24 bit, mono o stereo, da 11,025 a 96 kHz). **STRATO**: lo strato che suona la sorgente (oppure
nella pagina STRATI si va oltre l'ultimo campione fino a ESTERNA); uno solo alla volta. **INGRESSO** (il guadagno) e **MONITOR**
(l'ascolto diretto).
- Live (TEL/PC, MIC USB): i grani leggono gli ultimi 0,74 s circa. Il pulsante SEL in SORGENTE (o FREEZE in SPECIALI)
  congela la finestra; SELECT, nelle altre pagine, sposta a mano lo scan dentro la finestra congelata (1% a scatto).
- CAMP SD: il WAV diventa un campione, a sezioni di 0,73 s in RAM; K4 SEZIONI = RIPETI o AVANZA (SCAN passa alla
  sezione seguente). FLUSSO SD: il WAV scorre come un ingresso live.
- Il browser dei file: in SORGENTE il pulsante SEL apre le cartelle, SELECT scorre, SEL apre o sceglie, HOME risale.
- SELECT nelle altre pagine: il WAV seguente o precedente della stessa cartella (salta quelli non leggibili, gira in
  tondo, parte quando la manopola si ferma e toglie il freeze); nelle pagine SEL (MOTO) le sezioni del WAV. Senza
  strato esterno SELECT non cambia niente.
- L'editor ha un convertitore ("Campioni su SD o chiavetta") che prepara WAV compatibili da altri formati.

## Compilare

Serve Linux x86-64 (o Docker), Python 3 con Pillow, la toolchain JieLi e tre file dello SDK JieLi AC79
(`uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`, licenza Apache-2.0, non inclusi qui).

```sh
tools/get_toolchain.sh                         # la toolchain JieLi in ~/.jieli
export AC79_SDK=~/fw-AC79_AIoT_SDK             # con cpu/wl82/tools/ dentro
./build.sh --release 2.0.3 [--bt]            # build/grana-2.0.3[-bluetooth].fwsc, build/grana-app[-bt].bin
sh web/build_wasm.sh                           # web/grana.wasm, il simulatore (clang con wasm32)
python3 web/make_page.py 2.0.3 FM-1_950 FM-1_960   # web/grana-editor.html
```

Prove sul simulatore: `node tests/t16.mjs web/grana.wasm <grana.wasm della 1.5> firmware/gen/bank_default.bin`,
`node tests/t_smc.mjs web/grana.wasm firmware/gen/bank_default.bin`, `node tests/t_midi.mjs …`.

## Crediti e licenza

GRANA è di **Mario Texture**, scritto con l'aiuto di Claude (Anthropic). È software libero sotto **GPL-3.0-only**
(`LICENSE`): chi distribuisce un firmware costruito da qui deve dare anche i sorgenti, con la stessa licenza.

Costruito su [Dinghy](https://github.com/zvenson/dinghy) (zvenson), che usa la piattaforma di
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) come la porta
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89). Bluetooth: lo stack di [Optimist](https://github.com/w0ts/optimist)
(w0ts), il collegamento ripreso da fm1-dock (Joakim Eriksson) e la modalità SMC-Mixer da
[Hortator](https://github.com/DeadActive/hortator) (DeadActive). Dettagli in `LICENSING.md`.

"M-VAVE" e "FM-1" sono marchi dei rispettivi proprietari.
