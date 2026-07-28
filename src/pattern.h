//
// pattern.h — descrizione del pattern di test indipendente dall'hardware
//
// Il pattern viene descritto come lista di rettangoli, non disegnato
// pixel per pixel: cosi' lo stesso codice serve sia al framebuffer del
// Pi sia al generatore di anteprima sull'host (tools/preview.c).
//
#ifndef PATTERN_H
#define PATTERN_H

#include <stdint.h>

#ifndef PATTERN_TYPES_DEFINED
typedef uint32_t pat_u32;
#endif

#define PATTERN_MAX_RECTS 32

typedef struct {
    pat_u32 x, y, w, h;
    pat_u32 color;      // 0x00RRGGBB
    int     ramp;       // 1 = rampa di luminanza orizzontale 0->100% sulla larghezza
} pattern_rect;

// Costruisce il pattern adatto alla risoluzione:
//   altezza >= 720  -> barre HD SMPTE RP 219 / ARIB STD-B28
//   altrimenti      -> barre EBU 100/0/75/0 (PAL SD)
// Ritorna il numero di rettangoli scritti in out (max PATTERN_MAX_RECTS).
unsigned pattern_build(pat_u32 width, pat_u32 height, pattern_rect *out);

// 1 se per quella risoluzione si usa il pattern HD
int pattern_is_hd(pat_u32 height);

#endif
