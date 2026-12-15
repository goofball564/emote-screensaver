#include "playlist.h"

#include <stdlib.h>

static void shuffle(int *a, int n, Rng *rng) {
    for (int i = n - 1; i > 0; i--) {
        int j = (int)rng_below(rng, (uint32_t)i + 1u);
        int t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

int playlist_init(Playlist *p, int count, Rng *rng) {
    p->order = NULL;
    p->count = 0;
    p->pos = 0;
    if (count < 1) {
        return -1;
    }
    p->order = (int *)malloc(sizeof(int) * (size_t)count);
    if (p->order == NULL) {
        return -1;
    }
    for (int i = 0; i < count; i++) {
        p->order[i] = i;
    }
    p->count = count;
    shuffle(p->order, count, rng);
    return 0;
}

int playlist_current(const Playlist *p) { return p->order[p->pos]; }

int playlist_next(Playlist *p, Rng *rng) {
    if (p->count <= 1) {
        return p->order[0];
    }
    p->pos++;
    if (p->pos >= p->count) {
        int last = p->order[p->count - 1];
        shuffle(p->order, p->count, rng);
        if (p->order[0] == last) {
            int j = 1 + (int)rng_below(rng, (uint32_t)(p->count - 1));
            p->order[0] = p->order[j];
            p->order[j] = last;
        }
        p->pos = 0;
    }
    return p->order[p->pos];
}

void playlist_free(Playlist *p) {
    free(p->order);
    p->order = NULL;
    p->count = 0;
    p->pos = 0;
}
