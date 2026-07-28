# RpiTest — Generatore di barre colore + tono 1 kHz (Raspberry Pi 1, bare metal)

Generatore di segnale di test per Raspberry Pi di prima generazione
(BCM2835: modelli A, B, A+, B+). All'accensione mostra le barre colore
adatte al formato — **EBU 100/0/75/0** in PAL SD, **SMPTE RP 219 /
ARIB STD‑B28** in HD — e genera un **tono sinusoidale di 1 kHz a
−18 dBFS** (allineamento EBU), su jack o su HDMI a scelta.

Nessun sistema operativo: `kernel.img` viene caricato direttamente dal
firmware VideoCore, il boot è questione di pochi secondi.

![Barre HD 1080p](doc/pattern-1080p.png)

> **Stato del progetto.** Il codice compila pulito e il pattern è
> verificabile sull'host con `make preview` (l'anteprima qui sopra è
> generata dallo stesso `src/pattern.c` che gira sul Pi). La parte
> **non ancora collaudata su hardware reale è l'audio HDMI**: la
> sequenza di inizializzazione MAI replica quella di Circle, ma non è
> stata verificata su un Pi 1 fisico. Video e audio su jack usano
> invece sequenze standard ampiamente collaudate.

## Uscite video

Il programma **si adatta da solo alla risoluzione nativa** dell'uscita
attiva: interroga il firmware e disegna le barre a piena risoluzione,
senza riscalature. Lo stesso `kernel.img` produce quindi

- **CVBS**: PAL 720×576i50 (`sdtv_mode=2`);
- **HDMI**: la modalità impostata in `config.txt`, di default
  **1080p50** (`hdmi_mode=31`); si può mettere `hdmi_mode=17` per
  576p50 o `hdmi_mode=16` per 1080p60, senza ricompilare.

### HDMI e CVBS non possono funzionare insieme (limite del silicio)

Non è una scelta del firmware: sul BCM2835 c'è **un solo pixelvalve
in grado di raggiungere sia l'HDMI sia il codificatore composito**, ed
è il pixelvalve 2 (`0x7e807000`). La sorgente si sceglie con il campo
`PV_CONTROL_CLK_SELECT`, largo 2 bit, che vale `DPI_SMI_HDMI` **oppure**
`VEC` — è un multiplexer, non due percorsi paralleli. Quel pixelvalve è
inoltre agganciato al solo canale 1 dell'HVS. Gli altri due pixelvalve
del chip portano a DSI0/DPI e DSI1/SMI, e non arrivano né all'HDMI né al
composito.

Dal Pi 4 (BCM2711) la storia cambia: lì il composito ha un pixelvalve
tutto suo (PV3) e gli HDMI ne hanno altri, con canali HVS assegnabili
liberamente — ed è per questo che solo sul Pi 4 esiste `enable_tvout=1`
in contemporanea all'HDMI. Su Pi 1 nessuna riscrittura bare metal può
aggirare il limite.

Quindi al boot il firmware sceglie: HDMI se il monitor è collegato,
altrimenti CVBS. Per forzare il composito con l'HDMI collegato,
decommentare `hdmi_ignore_hotplug=1`.

### Il pattern cambia con la risoluzione

Il generatore sceglie da solo la figura corretta per il formato:

- **SD (altezza < 720)** → barre **EBU 100/0/75/0**, le uniche
  corrette per il PAL;
- **HD (altezza ≥ 720)** → barre **SMPTE RP 219 / ARIB STD‑B28**, con
  fianchi al 40%, riga dei 100% con campioni **+I** e **+Q**, rampa di
  luminanza e riga **PLUGE**.

La geometria segue l'implementazione di riferimento di FFmpeg
(`libavfilter/vsrc_testsrc.c`, filtro `smptehdbars`); per 1920×1080
significa fianchi da 240 px, sette barre da 205 px, righe alte
630/90/90/270 px. I valori di crominanza sono stati convertiti da
BT.709 Y′CbCr a RGB: la controprova sul giallo 75% torna esattamente a
(191, 191, 0).

Puoi vedere il pattern **senza scrivere la SD**, perché l'anteprima usa
lo stesso `src/pattern.c` del firmware:

```sh
make preview
```

### Livelli e range: leggere prima di usarlo per tarare

I valori nel framebuffer sono **RGB a gamma piena (0–255)** perché nelle
modalità CEA il firmware (default `hdmi_pixel_encoding=0`, "RGB
limited") li riscala sull'escursione video 16–235. Scrivere 191 produce
quindi sul cavo il codice 180, cioè esattamente il 75% di RP 219.
Se forzi `hdmi_pixel_encoding=2` (RGB full) devi mettere in *full range*
anche il monitor, altrimenti i livelli risultano compressi.

**Il PLUGE è incompleto, ed è un limite non aggirabile.** L'elemento a
**−2%** (sub‑black) non è rappresentabile in un framebuffer RGB, dove il
nero è già il fondo scala: viene reso come 0% e quella barra risulta
indistinguibile dalle vicine. Gli scalini **+2%** e **+4%** invece ci
sono e sono corretti. Per un PLUGE completo servirebbe pilotare
direttamente il codificatore video bypassando il framebuffer.

Se rosso e blu apparissero scambiati (dipende dalla versione del
firmware), impostare `SWAP_RB 1` in `src/fb.c`.

## Uscita audio — selezione su GPIO25 (pin 22)

Il ponticello viene letto **solo al boot**:

| Pin 22 (GPIO25)                    | Uscita audio            |
|------------------------------------|-------------------------|
| aperto (pull-up interno)           | **LINEA** — jack 3,5 mm |
| in corto con GND (pin 20 adiacente)| **HDMI**                |

- **Linea**: PWM su GPIO40/GPIO45 (instradati al jack del Pi 1),
  48 kHz, ~12 bit di risoluzione. È l'uscita analogica standard del Pi:
  livello e qualità sono quelli del jack originale.
- **HDMI**: PCM stereo 48 kHz iniettato direttamente nell'interfaccia
  MAI del VideoCore IV (registri documentati dal driver Linux `vc4` e
  dal progetto Circle). Richiede `hdmi_drive=2` e un display in modalità
  HDMI (non DVI). Se l'audio HDMI non è disponibile, il programma
  **ripiega automaticamente sul jack**.

Il livello del tono si cambia in `src/tone.h` (`TONE_AMP_Q15`:
4125 = −18 dBFS, 3277 = −20 dBFS).

## Compilazione

Serve un toolchain ARM bare metal (`arm-none-eabi-gcc`):

```sh
brew install arm-none-eabi-gcc   # macOS
make                             # produce kernel.img
```

## Preparazione della SD

1. Formattare una SD in FAT32.
2. Copiarci dal [repo firmware ufficiale](https://github.com/raspberrypi/firmware/tree/master/boot):
   `bootcode.bin`, `start.elf`, `fixup.dat`.
3. Copiare `kernel.img` e `config.txt` di questo progetto.
4. Inserire la SD e alimentare: barre a video, tono sull'uscita scelta.

## Struttura del codice

| File                | Contenuto                                          |
|---------------------|----------------------------------------------------|
| `src/boot.S`        | entry point a 0x8000, azzeramento BSS              |
| `src/bcm2835.h`     | mappa periferiche, MMIO con barriere, delay        |
| `src/mailbox.c`     | interfaccia property mailbox verso il firmware     |
| `src/pattern.c`     | geometria e colori delle barre (RP 219 in HD, EBU in SD) |
| `src/fb.c`          | framebuffer a risoluzione nativa, riempimento pattern |
| `tools/preview.c`   | anteprima PNG sull'host, stesso `pattern.c` del firmware |
| `src/tone.c`        | sinusoide 1 kHz (tabella 48 campioni, Q15)         |
| `src/audio_pwm.c`   | uscita jack: clock PLLD/2, PWM FIFO 2 canali       |
| `src/audio_hdmi.c`  | uscita HDMI: infoframe audio, N/CTS, subframe IEC958 nel FIFO MAI |
| `src/gpio.c`        | function select, pull-up/down, lettura livelli     |
| `src/main.c`        | avvio, lettura ponticello, loop di generazione     |

## Limiti noti

- Solo Raspberry Pi 1 / BCM2835 (su Pi 2/3 cambiano indirizzo delle
  periferiche e modalità di boot; su Pi Zero manca il jack audio).
- HDMI e CVBS mai simultanei: limite hardware, vedi sopra.
- L'audio HDMI bare metal è la parte più delicata: la sequenza replica
  quella di Circle (`CHDMISoundBaseDevice`), collaudata su Pi 1‑3, ma
  alcuni TV/monitor possono essere schizzinosi sul formato. Il video
  non ne è mai influenzato.
- Il ponticello audio non è a caldo: cambiarlo richiede riavvio.
- Il PLUGE a −2% non è rappresentabile (vedi sopra).

## Riferimenti

Gli offset dei registri e le sequenze di inizializzazione non sono
documentati nel datasheet pubblico del BCM2835; sono stati ricavati da:

- [driver DRM `vc4` del kernel Linux](https://github.com/raspberrypi/linux/tree/rpi-6.6.y/drivers/gpu/drm/vc4)
  — registri HDMI/MAI, pixelvalve, HVS, encoder composito (GPL‑2.0);
- [`clk-bcm2835.c`](https://github.com/raspberrypi/linux/blob/rpi-6.6.y/drivers/clk/bcm/clk-bcm2835.c)
  — catena di clock PLLH/HSM, da cui il calcolo del pixel clock;
- [Circle](https://github.com/rsta2/circle) di R. Stange —
  `CHDMISoundBaseDevice`, riferimento per l'audio HDMI bare metal (GPL‑3.0);
- [FFmpeg](https://github.com/FFmpeg/FFmpeg/blob/master/libavfilter/vsrc_testsrc.c),
  filtro `smptehdbars` — geometria e livelli delle barre HD RP 219 (LGPL‑2.1).

Il codice di questo progetto è una reimplementazione indipendente: da
quelle fonti provengono i fatti sull'hardware e la struttura delle
sequenze, non il testo dei sorgenti.

## Licenza

[MIT](LICENSE) — © 2026 Matteo Freddi.
