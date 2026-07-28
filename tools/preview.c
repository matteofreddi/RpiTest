//
// preview.c — genera un'anteprima PPM del pattern, da compilare sull'host
//
// Usa esattamente lo stesso src/pattern.c del firmware, quindi quello che
// si vede qui e' quello che uscira' dal Pi.
//
//   cc -o preview tools/preview.c src/pattern.c && ./preview 1920 1080 out.ppm
//
#include <stdio.h>
#include <stdlib.h>
#include "../src/pattern.h"

int main(int argc, char **argv)
{
    unsigned w = argc > 1 ? (unsigned)atoi(argv[1]) : 1920u;
    unsigned h = argc > 2 ? (unsigned)atoi(argv[2]) : 1080u;
    const char *path = argc > 3 ? argv[3] : "preview.ppm";

    unsigned char *img = calloc((size_t)w * h * 3u, 1);
    if (!img)
        return 1;

    pattern_rect rects[PATTERN_MAX_RECTS];
    unsigned count = pattern_build(w, h, rects);

    for (unsigned i = 0; i < count; i++) {
        const pattern_rect *r = &rects[i];
        for (unsigned y = r->y; y < r->y + r->h && y < h; y++) {
            for (unsigned x = 0; x < r->w && r->x + x < w; x++) {
                unsigned rr, gg, bb;
                if (r->ramp && r->w > 1u) {
                    unsigned v = x * 255u / (r->w - 1u);
                    rr = gg = bb = v;
                } else {
                    rr = (r->color >> 16) & 0xFFu;
                    gg = (r->color >> 8) & 0xFFu;
                    bb = r->color & 0xFFu;
                }
                unsigned char *p = img + ((size_t)y * w + r->x + x) * 3u;
                p[0] = rr; p[1] = gg; p[2] = bb;
            }
        }
    }

    FILE *f = fopen(path, "wb");
    if (!f) { free(img); return 1; }
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    fwrite(img, 1, (size_t)w * h * 3u, f);
    fclose(f);
    free(img);

    fprintf(stderr, "%u x %u, %u rettangoli -> %s\n", w, h, count, path);
    return 0;
}
