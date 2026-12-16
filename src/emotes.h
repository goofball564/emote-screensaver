/* Load the emotes (alpha only) from the assets folder: PNG (stb_image) and
 * static or animated AVIF (libavif + libaom). No GL/GLFW. */
#ifndef EMOTE_EMOTES_H
#define EMOTE_EMOTES_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "bbox.h"

typedef struct Emote {
    char *path;        /* for messages */
    int w, h;          /* source size in pixels; every frame has this size */
    int frame_count;   /* 1 for a PNG or a static AVIF */
    uint8_t *alpha;    /* frame_count frames of w*h alpha bytes each, one after
                          another, rows top to bottom; RGB is discarded. Deeper
                          alpha is converted to 8 bits. */
    double *durations; /* frame_count entries: each frame's duration in
                          seconds as stored in the file (0 for a PNG) */
    PixelBox box;      /* union over all frames of the pixels with alpha >=
                          threshold; never empty. One fixed collision box. */
} Emote;

typedef struct EmoteSet {
    Emote *items;
    int count;
} EmoteSet;

/* Frame `frame` of e: w*h alpha bytes. */
const uint8_t *emote_frame_alpha(const Emote *e, int frame);

/* Load every .png and .avif directly in dir. A file that fails to load, or
 * has no pixel at or above the alpha threshold in any frame, is skipped with a
 * warning on `warn` (may be NULL). Returns 0 if at least one emote loaded;
 * otherwise -1 with a message in err (missing folder, no image files, none
 * loadable). */
int emotes_load_dir(const char *dir, double alpha_threshold, EmoteSet *out, FILE *warn, char *err,
                    size_t errlen);

void emotes_free(EmoteSet *set);

#endif
