//
// fb.c — framebuffer via mailbox, riempito col pattern di src/pattern.c
//
// La risoluzione non e' fissa: si chiede al firmware quella nativa
// dell'uscita attiva, cosi' lo stesso binario produce barre "1:1"
// sia in PAL 720x576 (CVBS, barre EBU) sia in 1080p50 (HDMI, barre
// SMPTE RP 219), senza riscalature e senza ricompilare.
//
// Quale delle due uscite sia attiva lo decide il firmware al boot:
// sul BCM2835 HDMI e CVBS condividono lo stesso pixelvalve, quindi
// non possono mai essere attive insieme (vedi README).
//
#include "fb.h"
#include "mailbox.h"
#include "pattern.h"

// usate se il firmware non risponde alla query
#define FB_DEFAULT_WIDTH   720
#define FB_DEFAULT_HEIGHT  576
#define FB_DEPTH           32

// Se rosso e blu risultassero scambiati sul tuo firmware, metti a 1.
#define SWAP_RB    0

static volatile u32 __attribute__((aligned(16))) mbox[36];

// da 0x00RRGGBB del modulo pattern al formato del framebuffer
static inline u32 to_fb(u32 rgb)
{
#if SWAP_RB
    return 0xFF000000u | ((rgb & 0xFFu) << 16) | (rgb & 0xFF00u) | ((rgb >> 16) & 0xFFu);
#else
    return 0xFF000000u | rgb;
#endif
}

// Risoluzione nativa dell'uscita che il firmware ha gia' configurato.
static void query_display_size(u32 *width, u32 *height)
{
    unsigned i = 0;
    mbox[i++] = 0;
    mbox[i++] = 0;

    mbox[i++] = 0x00040003;     // get physical width/height
    mbox[i++] = 8; mbox[i++] = 0;
    unsigned wh_idx = i;
    mbox[i++] = 0; mbox[i++] = 0;

    mbox[i++] = 0;
    mbox[0] = i * 4;

    if (mbox_property_call(mbox) && mbox[wh_idx] && mbox[wh_idx + 1]) {
        *width  = mbox[wh_idx];
        *height = mbox[wh_idx + 1];
    } else {
        *width  = FB_DEFAULT_WIDTH;
        *height = FB_DEFAULT_HEIGHT;
    }
}

int fb_init_and_draw_bars(void)
{
    u32 width, height;
    query_display_size(&width, &height);

    unsigned i = 0;
    mbox[i++] = 0;              // dimensione totale (riempita sotto)
    mbox[i++] = 0;              // richiesta

    mbox[i++] = 0x00048003;     // set physical width/height
    mbox[i++] = 8; mbox[i++] = 0;
    mbox[i++] = width; mbox[i++] = height;

    mbox[i++] = 0x00048004;     // set virtual width/height
    mbox[i++] = 8; mbox[i++] = 0;
    mbox[i++] = width; mbox[i++] = height;

    mbox[i++] = 0x00048009;     // set virtual offset
    mbox[i++] = 8; mbox[i++] = 0;
    mbox[i++] = 0; mbox[i++] = 0;

    mbox[i++] = 0x00048005;     // set depth
    mbox[i++] = 4; mbox[i++] = 0;
    mbox[i++] = FB_DEPTH;

    mbox[i++] = 0x00040001;     // allocate buffer
    mbox[i++] = 8; mbox[i++] = 0;
    unsigned alloc_idx = i;
    mbox[i++] = 4096; mbox[i++] = 0;

    mbox[i++] = 0x00040008;     // get pitch
    mbox[i++] = 4; mbox[i++] = 0;
    unsigned pitch_idx = i;
    mbox[i++] = 0;

    mbox[i++] = 0;              // end tag
    mbox[0] = i * 4;

    if (!mbox_property_call(mbox))
        return 0;

    u32 fb_addr = mbox[alloc_idx] & 0x3FFFFFFFu;   // bus -> indirizzo ARM
    u32 pitch   = mbox[pitch_idx];
    if (fb_addr == 0 || pitch == 0)
        return 0;

    pattern_rect rects[PATTERN_MAX_RECTS];
    unsigned count = pattern_build(width, height, rects);

    for (unsigned i = 0; i < count; i++) {
        const pattern_rect *r = &rects[i];
        for (u32 y = r->y; y < r->y + r->h; y++) {
            volatile u32 *row = (volatile u32 *)(fb_addr + y * pitch);
            if (r->ramp && r->w > 1u) {
                // rampa di luminanza 0 -> 100% sulla larghezza del rettangolo
                for (u32 x = 0; x < r->w; x++) {
                    u32 v = x * 255u / (r->w - 1u);
                    row[r->x + x] = to_fb((v << 16) | (v << 8) | v);
                }
            } else {
                u32 c = to_fb(r->color);
                for (u32 x = 0; x < r->w; x++)
                    row[r->x + x] = c;
            }
        }
    }
    dmb();

    return 1;
}
