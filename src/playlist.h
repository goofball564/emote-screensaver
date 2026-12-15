/* Shuffled playlist: every item once per cycle in random order; the first item
 * of a new cycle is never the last item of the previous one. No GL/GLFW. */
#ifndef EMOTE_PLAYLIST_H
#define EMOTE_PLAYLIST_H

#include "rng.h"

typedef struct Playlist {
    int *order;
    int count;
    int pos;
} Playlist;

/* count must be >= 1. Returns 0 on success, -1 if out of memory. */
int playlist_init(Playlist *p, int count, Rng *rng);

int playlist_current(const Playlist *p);

/* Advance to the next item, reshuffling at the end of a cycle. Returns the new
 * current item. With one item it stays on that item. */
int playlist_next(Playlist *p, Rng *rng);

void playlist_free(Playlist *p);

#endif
