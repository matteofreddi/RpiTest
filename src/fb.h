#ifndef FB_H
#define FB_H

#include "bcm2835.h"

// Inizializza il framebuffer 720x576x32 e disegna le barre colore EBU.
// Ritorna 1 se ok, 0 se il firmware non ha fornito il framebuffer.
int fb_init_and_draw_bars(void);

#endif
