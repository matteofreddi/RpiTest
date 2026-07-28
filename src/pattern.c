//
// pattern.c — barre di test: SMPTE RP 219 (HD) e EBU 75% (SD PAL)
//
// I valori sono RGB a gamma piena (0..255) perche' il firmware del Pi,
// nelle modalita' CEA (default hdmi_pixel_encoding=0, "RGB limited"),
// scala il framebuffer 0..255 sull'escursione video 16..235. Quindi
// scrivere 191 produce sul cavo il codice 180, cioe' esattamente il
// 75% di RP 219. Se si forza hdmi_pixel_encoding=2 (RGB full) bisogna
// mettere in "full range" anche il monitor, altrimenti i livelli
// risultano compressi.
//
// La geometria segue l'implementazione di riferimento di FFmpeg
// (libavfilter/vsrc_testsrc.c, filtro "smptehdbars").
//
#include "pattern.h"

#define RGB(r, g, b) (((pat_u32)(r) << 16) | ((pat_u32)(g) << 8) | (pat_u32)(b))

// --- livelli neutri (percentuale dell'escursione video) ---
#define WHITE100  RGB(255, 255, 255)
#define GRAY40    RGB(102, 102, 102)   // 0.40 * 255
#define GRAY15    RGB( 38,  38,  38)   // 0.15 * 255
#define BLACK0    RGB(  0,   0,   0)
#define BLACK2    RGB(  5,   5,   5)   // +2%
#define BLACK4    RGB( 10,  10,  10)   // +4%

// Il -2% (sub-black) del PLUGE non e' rappresentabile in un framebuffer
// RGB: il nero e' gia' il fondo scala. Viene reso come 0% e la barra
// risulta indistinguibile dalle vicine: e' un limite reale del percorso
// framebuffer del Pi, documentato nel README.
#define NEG2      BLACK0

// --- barre principali al 75% ---
static const pat_u32 bars75_hd[7] = {
    RGB(191, 191, 191),   // bianco 75%
    RGB(191, 191,   0),   // giallo
    RGB(  0, 191, 191),   // ciano
    RGB(  0, 191,   0),   // verde
    RGB(191,   0, 191),   // magenta
    RGB(191,   0,   0),   // rosso
    RGB(  0,   0, 191),   // blu
};

// --- fianchi al 100% delle righe 2 e 3 ---
#define CYAN100   RGB(  0, 255, 255)
#define BLUE100   RGB(  0,   0, 255)
#define YELLOW100 RGB(255, 255,   0)
#define RED100    RGB(255,   0,   0)

// Campioni +I e +Q, convertiti da BT.709 Y'CbCr (57,156,97) e
// (44,171,147) a RGB pieno. Cadono quasi fuori gamut: e' voluto,
// servono a verificare il decoder di crominanza.
#define I_PIXEL   RGB(  0,  58, 107)
#define Q_PIXEL   RGB( 67,  13, 123)

// --- barre EBU per la SD (PAL) ---
static const pat_u32 bars75_sd[8] = {
    RGB(255, 255, 255),   // bianco 100%
    RGB(191, 191,   0),   // giallo 75%
    RGB(  0, 191, 191),   // ciano
    RGB(  0, 191,   0),   // verde
    RGB(191,   0, 191),   // magenta
    RGB(191,   0,   0),   // rosso
    RGB(  0,   0, 191),   // blu
    RGB(  0,   0,   0),   // nero
};

int pattern_is_hd(pat_u32 height)
{
    return height >= 720u;
}

static unsigned add(pattern_rect *out, unsigned n, pat_u32 x, pat_u32 y,
                    pat_u32 w, pat_u32 h, pat_u32 color, int ramp)
{
    if (n >= PATTERN_MAX_RECTS || w == 0 || h == 0)
        return n;
    out[n].x = x; out[n].y = y; out[n].w = w; out[n].h = h;
    out[n].color = color; out[n].ramp = ramp;
    return n + 1;
}

static unsigned build_sd(pat_u32 width, pat_u32 height, pattern_rect *out)
{
    unsigned n = 0;
    // confini ricavati dalla larghezza effettiva, senza assumerla
    // divisibile per 8 (i * width sta ampiamente in 32 bit)
    for (pat_u32 i = 0; i < 8u; i++) {
        pat_u32 x0 = i * width / 8u;
        pat_u32 x1 = (i + 1u) * width / 8u;
        n = add(out, n, x0, 0, x1 - x0, height, bars75_sd[i], 0);
    }
    return n;
}

static unsigned build_hd(pat_u32 width, pat_u32 height, pattern_rect *out)
{
    unsigned n = 0;

    // suddivisione verticale RP 219: 7/12 barre, 1/12, 1/12, resto PLUGE
    pat_u32 d_w = width / 8u;                        // fianchi laterali
    pat_u32 r_w = ((width + 3u) / 4u) * 3u / 7u;     // larghezza di una barra
    pat_u32 row1 = height * 7u / 12u;
    pat_u32 row2 = height / 12u;
    pat_u32 x, y, seg, l_w;

    // riga 1: fianco 40%, 7 barre 75%, fianco 40%
    n = add(out, n, 0, 0, d_w, row1, GRAY40, 0);
    x = d_w;
    for (unsigned i = 0; i < 7; i++) {
        n = add(out, n, x, 0, r_w, row1, bars75_hd[i], 0);
        x += r_w;
    }
    n = add(out, n, x, 0, width - x, row1, GRAY40, 0);

    // riga 2: ciano 100% | +I | bianco 75% | blu 100%
    y = row1;
    n = add(out, n, 0, y, d_w, row2, CYAN100, 0);
    x = d_w;
    n = add(out, n, x, y, r_w, row2, I_PIXEL, 0);
    x += r_w;
    seg = r_w * 6u;
    n = add(out, n, x, y, seg, row2, bars75_hd[0], 0);
    x += seg;
    l_w = x;                                  // fine dell'area attiva
    n = add(out, n, x, y, width - x, row2, BLUE100, 0);

    // riga 3: giallo 100% | +Q | rampa di luminanza | rosso 100%
    y += row2;
    n = add(out, n, 0, y, d_w, row2, YELLOW100, 0);
    x = d_w;
    n = add(out, n, x, y, r_w, row2, Q_PIXEL, 0);
    x += r_w;
    n = add(out, n, x, y, seg, row2, 0, 1);   // rampa 0 -> 100%
    x += seg;
    n = add(out, n, x, y, width - x, row2, RED100, 0);

    // riga 4: PLUGE e riferimenti di nero
    y += row2;
    pat_u32 rest = height - y;
    n = add(out, n, 0, y, d_w, rest, GRAY15, 0);
    x = d_w;
    seg = r_w * 3u / 2u;
    n = add(out, n, x, y, seg, rest, BLACK0, 0);
    x += seg;
    seg = r_w * 2u;
    n = add(out, n, x, y, seg, rest, WHITE100, 0);
    x += seg;
    seg = r_w * 5u / 6u;
    n = add(out, n, x, y, seg, rest, BLACK0, 0);
    x += seg;
    seg = r_w / 3u;
    n = add(out, n, x, y, seg, rest, NEG2, 0);     // -2% (reso come 0%)
    x += seg;
    n = add(out, n, x, y, seg, rest, BLACK0, 0);
    x += seg;
    n = add(out, n, x, y, seg, rest, BLACK2, 0);   // +2%
    x += seg;
    n = add(out, n, x, y, seg, rest, BLACK0, 0);
    x += seg;
    n = add(out, n, x, y, seg, rest, BLACK4, 0);   // +4%
    x += seg;
    if (l_w > x)
        n = add(out, n, x, y, l_w - x, rest, BLACK0, 0);
    n = add(out, n, l_w, y, width - l_w, rest, GRAY15, 0);

    return n;
}

unsigned pattern_build(pat_u32 width, pat_u32 height, pattern_rect *out)
{
    if (pattern_is_hd(height))
        return build_hd(width, height, out);
    return build_sd(width, height, out);
}
