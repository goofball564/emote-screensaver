/* Load the emotes (alpha only) from the assets folder: PNG (stb_image) and
 * static or animated AVIF (libavif + libaom on the desktop; on the web, the
 * browser's decoder through an EmoteAvifDecoder). No GL/GLFW. */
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

/* An AVIF decoder supplied by the platform (the web page's ImageDecoder).
 * On success it returns 0 and sets *w, *h, *frames, *alpha (malloc'd: frames
 * frames of w*h alpha bytes, one after another, rows top to bottom) and
 * *durations (malloc'd: frames entries, seconds as stored in the file; 0 for a
 * still image); the caller frees both. Otherwise it returns -1 with the reason
 * in why. */
typedef int (*EmoteAvifDecoder)(const char *path, int *w, int *h, int *frames, uint8_t **alpha,
                                double **durations, char *why, size_t whylen);

/* Frame `frame` of e: w*h alpha bytes. */
const uint8_t *emote_frame_alpha(const Emote *e, int frame);

/* Load every .png and .avif directly in dir. AVIFs are decoded by
 * avif_decoder, or with libavif when it is NULL (in builds without libavif an
 * AVIF then fails). A file that fails to load, or has no pixel at or above the
 * alpha threshold in any frame, is skipped with a warning on `warn` (may be
 * NULL). Returns 0 if at least one emote loaded; otherwise -1 with a message
 * in err (missing folder, no image files, none loadable). */
int emotes_load_dir(const char *dir, double alpha_threshold, EmoteAvifDecoder avif_decoder,
                    EmoteSet *out, FILE *warn, char *err, size_t errlen);

void emotes_free(EmoteSet *set);

#endif
