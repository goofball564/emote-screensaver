/* Load the emotes (alpha only) from the assets folder. No GL/GLFW. */
#ifndef EMOTE_EMOTES_H
#define EMOTE_EMOTES_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "bbox.h"

typedef struct Emote {
    char *path;     /* for messages */
    int w, h;       /* source size in pixels */
    uint8_t *alpha; /* w*h alpha bytes, rows top to bottom; RGB is discarded */
    PixelBox box;   /* pixels with alpha >= threshold; never empty */
} Emote;

typedef struct EmoteSet {
    Emote *items;
    int count;
} EmoteSet;

/* Load every .png directly in dir. A file that fails to load, or has no pixel
 * at or above the alpha threshold, is skipped with a warning on `warn` (may be
 * NULL). Returns 0 if at least one emote loaded; otherwise -1 with a message
 * in err (missing folder, no .png files, none loadable). */
int emotes_load_dir(const char *dir, double alpha_threshold, EmoteSet *out, FILE *warn, char *err,
                    size_t errlen);

void emotes_free(EmoteSet *set);

#endif
