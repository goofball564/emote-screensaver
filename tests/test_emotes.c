#include "test_fs.h"

#include <stdlib.h>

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
    const char *files[] = {DIR "/a_partial.png", DIR "/b_rgb.PNG", DIR "/c_clear.png",
                           DIR "/d_bad.png", DIR "/e_notes.txt"};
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
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.5, &set, warn, err, sizeof(err)), 0);
    CHECK_INT_EQ(set.count, 2);
    if (set.count == 2) {
        const Emote *a = &set.items[0];
        CHECK(strstr(a->path, "a_partial.png") != NULL);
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
    CHECK_INT_EQ(emotes_load_dir(DIR, 0.1, &set, NULL, err, sizeof(err)), 0);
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
    CHECK(emotes_load_dir("tmp_does_not_exist_dir", 0.5, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "tmp_does_not_exist_dir") != NULL);
    CHECK(strstr(err, "does not exist") != NULL);
}

static void test_empty_folder(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(EMPTY_DIR), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir(EMPTY_DIR, 0.5, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "no .png files") != NULL);
    cleanup();
}

static void test_nothing_loadable(void) {
    cleanup();
    CHECK_INT_EQ(fs_mkdir(DIR), 0);
    CHECK_INT_EQ(fs_write(DIR "/c_clear.png", PNG_TRANSPARENT, sizeof(PNG_TRANSPARENT)), 0);
    CHECK_INT_EQ(fs_write_text(DIR "/d_bad.png", "nope"), 0);
    EmoteSet set;
    char err[512] = "";
    CHECK(emotes_load_dir(DIR, 0.5, &set, NULL, err, sizeof(err)) != 0);
    CHECK(strstr(err, "none of the 2 .png files") != NULL);
    cleanup();
}

int main(void) {
    RUN(test_load_mixed_folder);
    RUN(test_missing_folder);
    RUN(test_empty_folder);
    RUN(test_nothing_loadable);
    return TEST_EXIT();
}
