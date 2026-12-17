#include "test_fs.h"

#include <stdlib.h>
#include <string.h>

#ifdef EMOTE_HAVE_LIBAVIF
#include "avif_fixtures.h"
#endif
#include "emotes.h"
#include "test_util.h"

/* Generated with Pillow:
 * PNG_PARTIAL: 4x3 RGBA, alpha 255 at (1,1), 128 at (2,1), 127 at (3,2), else 0.
 * PNG_TRANSPARENT: 2x2 RGBA, all alpha 0.
 * PNG_RGB: 3x2 RGB, no alpha channel (fully opaque). */
static const unsigned char PNG_PARTIAL[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x03, 0x08, 0x06, 0x00, 0x00, 0x00, 0xb4, 0xf4, 0xae,
    0xc6, 0x00, 0x00, 0x00, 0x26, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xe4, 0x12, 0x91, 0x63,
    0x40, 0x01, 0x5c, 0x22, 0x72, 0x0c, 0x27, 0x18, 0x18, 0xfe, 0x33, 0x9c, 0x60, 0x68, 0xe0, 0x12,
    0x91, 0x63, 0x60, 0x44, 0x56, 0xf1, 0xed, 0xcd, 0xaa, 0x7a, 0x00, 0x72, 0x14, 0x07, 0x0d, 0x3e,
    0x9a, 0xc9, 0xbb, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const unsigned char PNG_TRANSPARENT[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x72, 0xb6, 0x0d,
    0x24, 0x00, 0x00, 0x00, 0x15, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xfc, 0xff, 0xff, 0x3f,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x13, 0x03, 0x14, 0x00, 0x00, 0x30, 0x06, 0x03, 0x01, 0x0b, 0x07,
    0x79, 0x7d, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const unsigned char PNG_RGB[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x02, 0x08, 0x02, 0x00, 0x00, 0x00, 0x12, 0x16, 0xf1,
    0x4d, 0x00, 0x00, 0x00, 0x15, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x64, 0x64, 0x62, 0x66,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x62, 0x80, 0x01, 0x00, 0x00, 0xa6, 0x00, 0x0a, 0xb0, 0x05,
    0x55, 0xec, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

#define DIR "tmp_emotes_test"
#define EMPTY_DIR "tmp_emotes_empty"

static void cleanup(void) {
    const char *files[] = {DIR "/a_partial.png", DIR "/b_rgb.PNG",         DIR "/c_clear.png",
                           DIR "/d_bad.png",     DIR "/e_notes.txt",       DIR "/f_static.avif",
                           DIR "/g_deep.AVIF",   DIR "/h_anim.avif",       DIR "/i_opaque.avif",
                           DIR "/j_clear.avif",  DIR "/k_clear_anim.avif", DIR "/l_bad.avif",
                           DIR "/m_motion.avif", DIR "/l_fail.avif",       DIR "/m_empty.avif"};
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        remove(files[i]);
    }
    fs_rmdir(DIR);
    fs_rmdir(EMPTY_DIR);
}

static void test_load_mixed_folder(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/a_partial.png", PNG_PARTIAL, sizeof(PNG_PARTIAL)), 0);
    CHECK_INT_EQ(fs_write(DIR "/b_rgb.PNG", PNG_RGB, sizeof(PNG_RGB)), 0);
    CHECK_INT_EQ(fs_write(DIR "/c_clear.png", PNG_TRANSPARENT, sizeof(PNG_TRANSPARENT)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/d_bad.png", "this is not a png"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/e_notes.txt", "ignored"), 0);

    EmoteSet set;
    char err[512] = "";
    FILE *warn = fopen("tmp_emotes_warn.txt", "w+");
    CHECK(warn != NULL);
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, NULL, &set, warn, err, sizeof(err)), 0);
    CHECK_INT_EQ(set.count, 2);
    if (set.count == 2) {
        const Emote *a = &set.items[0];
        CHECK(strstr(a->path, "a_partial.png") != NULL);
        CHECK_INT_EQ(a->frame_count, 1);
        CHECK(a->durations != NULL && a->durations[0] == 0.0);
        CHECK(emote_frame_alpha(a, 0) == a->alpha);
        CHECK_INT_EQ(a->w, 4);
        CHECK_INT_EQ(a->h, 3);
        CHECK_INT_EQ(a->alpha[1 * 4 + 1], 255);
        CHECK_INT_EQ(a->alpha[1 * 4 + 2], 128);
        CHECK_INT_EQ(a->alpha[2 * 4 + 3], 127);
        CHECK_INT_EQ(a->alpha[0], 0);
        /* alpha >= 0.5 means >= 128: (1,1) and (2,1), not the 127 pixel. */
        CHECK_INT_EQ(a->box.x0, 1);
        CHECK_INT_EQ(a->box.y0, 1);
        CHECK_INT_EQ(a->box.x1, 3);
        CHECK_INT_EQ(a->box.y1, 2);

        const Emote *b = &set.items[1];
        CHECK(strstr(b->path, "b_rgb.PNG") != NULL);
        CHECK_INT_EQ(b->box.x0, 0);
        CHECK_INT_EQ(b->box.x1, 3);
        CHECK_INT_EQ(b->box.y1, 2);
    }
    /* Both skipped files are named in warnings. */
    if (warn != NULL) {
        char buf[2048];
        rewind(warn);
        size_t n = fread(buf, 1, sizeof(buf) - 1, warn);
        buf[n] = '\0';
        CHECK(strstr(buf, "c_clear.png") != NULL);
        CHECK(strstr(buf, "d_bad.png") != NULL);
        CHECK(strstr(buf, "e_notes.txt") == NULL);
        fclose(warn);
        remove("tmp_emotes_warn.txt");
    }
    emotes_free(&set);

    /* A lower threshold makes the 127 pixel visible. */
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.1, NULL, &set, NULL, err, sizeof(err)), 0);
    if (set.count >= 1) {
        CHECK_INT_EQ(set.items[0].box.x1, 4);
        CHECK_INT_EQ(set.items[0].box.y1, 3);
    }
    emotes_free(&set);
    cleanup();
}

static void test_missing_folder(void) {
    cleanup();
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir("tmp_does_not_exist_dir", 0.5, NULL, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "tmp_does_not_exist_dir") != NULL);
    CHECK(strstr(err, "does not exist") != NULL);
}

static void test_empty_folder(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(EMPTY_DIR), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir(EMPTY_DIR, 0.5, NULL, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "no .png or .avif files") != NULL);
    cleanup();
}

static void test_nothing_loadable(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/c_clear.png", PNG_TRANSPARENT, sizeof(PNG_TRANSPARENT)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/d_bad.png", "nope"), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir(DIR, 0.5, NULL, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "none of the 2 .png or .avif files") != NULL);
    cleanup();
}

static char *read_warnings(FILE *warn, char *buf, size_t len) {
    rewind(warn);
    size_t n = fread(buf, 1, len - 1, warn);
    buf[n] = '\0';
    return buf;
}

#ifdef EMOTE_HAVE_LIBAVIF
static void write_avif_folder(void) {
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/a_partial.png", PNG_PARTIAL, sizeof(PNG_PARTIAL)), 0);
    CHECK_INT_EQ(fs_write(DIR "/f_static.avif", AVIF_STATIC, sizeof(AVIF_STATIC)), 0);
    CHECK_INT_EQ(fs_write(DIR "/g_deep.AVIF", AVIF_STATIC10, sizeof(AVIF_STATIC10)), 0);
    CHECK_INT_EQ(fs_write(DIR "/h_anim.avif", AVIF_ANIM, sizeof(AVIF_ANIM)), 0);
    CHECK_INT_EQ(fs_write(DIR "/i_opaque.avif", AVIF_OPAQUE, sizeof(AVIF_OPAQUE)), 0);
    CHECK_INT_EQ(fs_write(DIR "/j_clear.avif", AVIF_CLEAR, sizeof(AVIF_CLEAR)), 0);
    CHECK_INT_EQ(fs_write(DIR "/k_clear_anim.avif", AVIF_ANIM_CLEAR, sizeof(AVIF_ANIM_CLEAR)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/l_bad.avif", "this is not an avif"), 0);
}

#endif

/* Same alpha as PNG_PARTIAL, whatever the format or depth. */
static void check_partial_alpha(const Emote *e) {
    CHECK_INT_EQ(e->frame_count, 1);
    CHECK_INT_EQ(e->w, 4);
    CHECK_INT_EQ(e->h, 3);
    if (e->w == 4 && e->h == 3) {
        CHECK_INT_EQ(e->alpha[0], 0);
        CHECK_INT_EQ(e->alpha[1 * 4 + 1], 255);
        CHECK_INT_EQ(e->alpha[1 * 4 + 2], 128);
        CHECK_INT_EQ(e->alpha[2 * 4 + 3], 127);
    }
    CHECK_INT_EQ(e->box.x0, 1);
    CHECK_INT_EQ(e->box.y0, 1);
    CHECK_INT_EQ(e->box.x1, 3);
    CHECK_INT_EQ(e->box.y1, 2);
}

#ifdef EMOTE_HAVE_LIBAVIF
static void test_load_avif(void) {
    cleanup();
    write_avif_folder();

    EmoteSet set;
    char err[512] = "";
    FILE *warn = fopen("tmp_emotes_warn.txt", "w+");
    CHECK(warn != NULL);
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, NULL, &set, warn, err, sizeof(err)), 0);
    /* Kept, in sorted order: the PNG, the static, 10-bit, animated and opaque
     * AVIFs. Skipped: the transparent static and animated AVIFs, the corrupt one. */
    CHECK_INT_EQ(set.count, 5);
    if (set.count == 5) {
        CHECK(strstr(set.items[0].path, "a_partial.png") != NULL);
        check_partial_alpha(&set.items[0]);

        /* A static AVIF behaves like the PNG. */
        const Emote *st = &set.items[1];
        CHECK(strstr(st->path, "f_static.avif") != NULL);
        check_partial_alpha(st);
        CHECK(st->durations[0] == 0.0);

        /* 10-bit alpha is rounded to 8 bits: the same values. */
        CHECK(strstr(set.items[2].path, "g_deep.AVIF") != NULL);
        check_partial_alpha(&set.items[2]);

        const Emote *an = &set.items[3];
        CHECK(strstr(an->path, "h_anim.avif") != NULL);
        CHECK_INT_EQ(an->frame_count, 3);
        CHECK_INT_EQ(an->w, 4);
        CHECK_INT_EQ(an->h, 3);
        if (an->frame_count == 3) {
            CHECK_NEAR(an->durations[0], 0.100, 1e-9);
            CHECK_NEAR(an->durations[1], 0.250, 1e-9);
            CHECK_NEAR(an->durations[2], 0.001, 1e-9); /* raw: app.c applies the minimum */
            const uint8_t *f0 = emote_frame_alpha(an, 0);
            const uint8_t *f1 = emote_frame_alpha(an, 1);
            const uint8_t *f2 = emote_frame_alpha(an, 2);
            CHECK_INT_EQ(f0[1 * 4 + 1], 255);
            CHECK_INT_EQ(f0[1 * 4 + 2], 255);
            CHECK_INT_EQ(f0[0], 0);
            CHECK_INT_EQ(f1[0], 255);
            CHECK_INT_EQ(f1[1], 255);
            CHECK_INT_EQ(f1[1 * 4 + 1], 0);
            /* The empty frame is kept and draws nothing. */
            int any = 0;
            for (int i = 0; i < 12; i++) {
                any |= f2[i];
            }
            CHECK_INT_EQ(any, 0);
        }
        /* Union of [1,3)x[1,2) and [0,2)x[0,1). */
        CHECK_INT_EQ(an->box.x0, 0);
        CHECK_INT_EQ(an->box.y0, 0);
        CHECK_INT_EQ(an->box.x1, 3);
        CHECK_INT_EQ(an->box.y1, 2);

        /* No alpha plane: fully opaque, like an RGB PNG. */
        const Emote *op = &set.items[4];
        CHECK(strstr(op->path, "i_opaque.avif") != NULL);
        CHECK_INT_EQ(op->w, 3);
        CHECK_INT_EQ(op->h, 2);
        CHECK_INT_EQ(op->box.x0, 0);
        CHECK_INT_EQ(op->box.y0, 0);
        CHECK_INT_EQ(op->box.x1, 3);
        CHECK_INT_EQ(op->box.y1, 2);
    }
    if (warn != NULL) {
        char buf[4096];
        read_warnings(warn, buf, sizeof(buf));
        CHECK(strstr(buf, "'" DIR "/j_clear.avif': no pixel has alpha >= 0.5 (the image is "
                          "transparent)") != NULL);
        CHECK(strstr(buf, "'" DIR "/k_clear_anim.avif': no pixel in any of its 2 frames has "
                          "alpha >= 0.5 (every frame is transparent)") != NULL);
        CHECK(strstr(buf, "warning: skipping '" DIR "/l_bad.avif': ") != NULL);
        CHECK(strstr(buf, "h_anim.avif") == NULL);
        fclose(warn);
        remove("tmp_emotes_warn.txt");
    }
    emotes_free(&set);
    cleanup();
}

/* Regression: lossy inter frames need more than Emscripten's default 64 KB
 * stack in libaom's decoder; with too small a stack the web build corrupts
 * memory and crashes here. */
static void test_load_avif_with_inter_frames(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/m_motion.avif", AVIF_MOTION, sizeof(AVIF_MOTION)), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, NULL, &set, NULL, err, sizeof(err)), 0);
    CHECK_INT_EQ(set.count, 1);
    if (set.count == 1) {
        const Emote *e = &set.items[0];
        CHECK_INT_EQ(e->frame_count, 8);
        CHECK_INT_EQ(e->w, 128);
        CHECK_INT_EQ(e->h, 128);
        for (int f = 0; f < e->frame_count && f < 8; f++) {
            CHECK_NEAR(e->durations[f], 0.080, 1e-9);
            /* Every frame has its circle: the center row is visible. */
            const uint8_t *a = emote_frame_alpha(e, f);
            int visible = 0;
            for (int x = 0; x < 128; x++) {
                visible += a[64 * 128 + x] >= 128;
            }
            CHECK(visible > 20);
        }
    }
    emotes_free(&set);
    cleanup();
}

static void test_nothing_loadable_avif(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/j_clear.avif", AVIF_CLEAR, sizeof(AVIF_CLEAR)), 0);
    CHECK_INT_EQ(fs_write(DIR "/k_clear_anim.avif", AVIF_ANIM_CLEAR, sizeof(AVIF_ANIM_CLEAR)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/l_bad.avif", "nope"), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir(DIR, 0.5, NULL, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "none of the 3 .png or .avif files") != NULL);
    cleanup();
}

#endif /* EMOTE_HAVE_LIBAVIF */

/* A stand-in for the web page's decoder, by file name: "anim" gives 3 frames
 * of 4x3 (frame 0: (1,1)-(2,1) at 255; frame 1: (0,0)-(1,0); frame 2 empty)
 * with durations 0.1, 0.25 and 0.001 s; "clear" gives 2 transparent frames;
 * "fail" fails with a reason; "empty" reports a 0x0 image. */
static int fake_calls;
static int fake_decoder(const char *path, int *w, int *h, int *frames, uint8_t **alpha,
                        double **durations, char *why, size_t whylen) {
    fake_calls++;
    if (strstr(path, "fail") != NULL) {
        snprintf(why, whylen, "the browser said no");
        return -1;
    }
    int n = strstr(path, "anim") != NULL ? 3 : 2;
    *w = strstr(path, "empty") != NULL ? 0 : 4;
    *h = 3;
    *frames = n;
    *alpha = (uint8_t *)calloc((size_t)(12 * n), 1);
    *durations = (double *)calloc((size_t)n, sizeof(double));
    if (strstr(path, "anim") != NULL) {
        (*alpha)[1 * 4 + 1] = 255;
        (*alpha)[1 * 4 + 2] = 200;
        (*alpha)[12 + 0] = 255;
        (*alpha)[12 + 1] = 128;
        (*durations)[0] = 0.100;
        (*durations)[1] = 0.250;
        (*durations)[2] = 0.001;
    }
    return 0;
}

static void test_external_avif_decoder(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/a_partial.png", PNG_PARTIAL, sizeof(PNG_PARTIAL)), 0);
    /* The decoder works by name: the files' contents don't matter. */
    CHECK_INT_EQ(fs_write_text(DIR "/h_anim.avif", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/j_clear.avif", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/l_fail.avif", "x"), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/m_empty.avif", "x"), 0);

    EmoteSet set;
    char err[512] = "";
    FILE *warn = fopen("tmp_emotes_warn.txt", "w+");
    CHECK(warn != NULL);
    fake_calls = 0;
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, fake_decoder, &set, warn, err, sizeof(err)), 0);
    CHECK_INT_EQ(fake_calls, 4); /* AVIFs only; the PNG is decoded as before */
    CHECK_INT_EQ(set.count, 2);
    if (set.count == 2) {
        CHECK(strstr(set.items[0].path, "a_partial.png") != NULL);
        check_partial_alpha(&set.items[0]);

        const Emote *an = &set.items[1];
        CHECK(strstr(an->path, "h_anim.avif") != NULL);
        CHECK_INT_EQ(an->frame_count, 3);
        CHECK_INT_EQ(an->w, 4);
        CHECK_INT_EQ(an->h, 3);
        if (an->frame_count == 3) {
            CHECK_NEAR(an->durations[0], 0.100, 1e-9);
            CHECK_NEAR(an->durations[1], 0.250, 1e-9);
            CHECK_NEAR(an->durations[2], 0.001, 1e-9); /* raw: app.c applies the minimum */
            CHECK_INT_EQ(emote_frame_alpha(an, 1)[0], 255);
        }
        /* Union of [1,3)x[1,2) and [0,2)x[0,1), as for a libavif AVIF. */
        CHECK_INT_EQ(an->box.x0, 0);
        CHECK_INT_EQ(an->box.y0, 0);
        CHECK_INT_EQ(an->box.x1, 3);
        CHECK_INT_EQ(an->box.y1, 2);
    }
    if (warn != NULL) {
        char buf[4096];
        read_warnings(warn, buf, sizeof(buf));
        CHECK(strstr(buf, "warning: skipping '" DIR "/j_clear.avif': no pixel in any of its 2 "
                          "frames has alpha >= 0.5 (every frame is transparent)\n") != NULL);
        CHECK(strstr(buf, "warning: skipping '" DIR "/l_fail.avif': the browser said no\n") !=
              NULL);
        CHECK(strstr(buf, "warning: skipping '" DIR "/m_empty.avif': the image is empty\n") !=
              NULL);
        CHECK(strstr(buf, "h_anim.avif") == NULL);
        fclose(warn);
        remove("tmp_emotes_warn.txt");
    }
    emotes_free(&set);
    cleanup();
}

#ifndef EMOTE_HAVE_LIBAVIF
/* Without libavif and without a decoder, an AVIF is skipped; PNGs still load. */
static void test_no_avif_decoder(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/a_partial.png", PNG_PARTIAL, sizeof(PNG_PARTIAL)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/h_anim.avif", "x"), 0);
    EmoteSet set;
    char err[512] = "";
    FILE *warn = fopen("tmp_emotes_warn.txt", "w+");
    CHECK(warn != NULL);
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, NULL, &set, warn, err, sizeof(err)), 0);
    CHECK_INT_EQ(set.count, 1);
    if (warn != NULL) {
        char buf[4096];
        read_warnings(warn, buf, sizeof(buf));
        CHECK(strstr(buf, "warning: skipping '" DIR "/h_anim.avif': AVIF decoding is not "
                          "available in this build\n") != NULL);
        fclose(warn);
        remove("tmp_emotes_warn.txt");
    }
    emotes_free(&set);
    cleanup();
}
#endif

int main(void) {
    RUN(test_load_mixed_folder);
    RUN(test_missing_folder);
    RUN(test_empty_folder);
    RUN(test_nothing_loadable);
#ifdef EMOTE_HAVE_LIBAVIF
    RUN(test_load_avif);
    RUN(test_load_avif_with_inter_frames);
    RUN(test_nothing_loadable_avif);
#else
    RUN(test_no_avif_decoder);
#endif
    RUN(test_external_avif_decoder);
    return TEST_EXIT();
}
