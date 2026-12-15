#include <string.h>

#include "playlist.h"
#include "test_util.h"

static void check_cycles(int count, int cycles, uint64_t seed) {
    Rng rng;
    rng_seed(&rng, seed);
    Playlist p;
    CHECK_INT_EQ(playlist_init(&p, count, &rng), 0);
    int seen[64];
    int last = -1;
    int item = playlist_current(&p);
    for (int c = 0; c < cycles; c++) {
        memset(seen, 0, sizeof(seen));
        for (int i = 0; i < count; i++) {
            if (i > 0 || c > 0) {
                item = playlist_next(&p, &rng);
            }
            CHECK(item >= 0 && item < count);
            seen[item]++;
            if (count > 1) {
                CHECK(item != last); /* never the same twice in a row */
            }
            last = item;
        }
        for (int i = 0; i < count; i++) {
            CHECK_INT_EQ(seen[i], 1); /* each exactly once per cycle */
        }
        if (test_failures > 20) {
            break;
        }
    }
    playlist_free(&p);
}

static void test_each_once_per_cycle(void) {
    for (int n = 2; n <= 40; n++) {
        check_cycles(n, 200, (uint64_t)n);
    }
}

static void test_no_repeat_across_reshuffle_two_items(void) {
    /* With 2 items the boundary rule forces strict alternation. */
    Rng rng;
    rng_seed(&rng, 3);
    Playlist p;
    CHECK_INT_EQ(playlist_init(&p, 2, &rng), 0);
    int prev = playlist_current(&p);
    for (int i = 0; i < 10000; i++) {
        int cur = playlist_next(&p, &rng);
        CHECK(cur != prev);
        prev = cur;
    }
    playlist_free(&p);
}

static void test_single_item(void) {
    Rng rng;
    rng_seed(&rng, 1);
    Playlist p;
    CHECK_INT_EQ(playlist_init(&p, 1, &rng), 0);
    CHECK_INT_EQ(playlist_current(&p), 0);
    for (int i = 0; i < 100; i++) {
        CHECK_INT_EQ(playlist_next(&p, &rng), 0);
    }
    playlist_free(&p);
}

static void test_order_is_shuffled(void) {
    /* Over many seeds, the first item is not always the same. */
    int firsts[10] = {0};
    for (uint64_t s = 0; s < 1000; s++) {
        Rng rng;
        rng_seed(&rng, s);
        Playlist p;
        playlist_init(&p, 10, &rng);
        firsts[playlist_current(&p)]++;
        playlist_free(&p);
    }
    for (int i = 0; i < 10; i++) {
        CHECK(firsts[i] > 50);
    }
}

static void test_invalid_count(void) {
    Rng rng;
    rng_seed(&rng, 1);
    Playlist p;
    CHECK(playlist_init(&p, 0, &rng) != 0);
}

int main(void) {
    RUN(test_each_once_per_cycle);
    RUN(test_no_repeat_across_reshuffle_two_items);
    RUN(test_single_item);
    RUN(test_order_is_shuffled);
    RUN(test_invalid_count);
    return TEST_EXIT();
}
