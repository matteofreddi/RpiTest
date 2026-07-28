#ifndef TONE_H
#define TONE_H

#include "bcm2835.h"

#define SAMPLE_RATE  48000u

// Livello del tono: -18 dBFS (allineamento EBU). In Q15: 32768*10^(-18/20).
// Per -20 dBFS (SMPTE) usare 3277.
#define TONE_AMP_Q15 4125

// Campione successivo del tono 1 kHz (48 campioni per periodo a 48 kHz)
s16 tone_next(void);

#endif
