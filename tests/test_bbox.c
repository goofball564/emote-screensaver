#include <string.h>

#include "bbox.h"
#include "test_util.h"

static void test_threshold_byte(void) {
    CHECK_INT_EQ(bbox_threshold_byte(0.5), 128); /* 128/255 >= 0.5 > 127/255 */
    CHECK_INT_EQ(bbox_threshold_byte(1.0), 255);
    CHECK_INT_EQ(bbox_threshold_byte(1e-6), 1);
    CHECK_INT_EQ(bbox_threshold_byte(100.0 / 255.0), 100);
    /* Agrees with the shader's test (sampled byte/255 >= threshold). */
    for (int i = 1; i <= 1000; i++) {
        double t = i / 1000.0;
        int b = bbox_threshold_byte(t);
        CHECK(b / 255.0 >= t - 1e-12);
        CHECK((b - 1) / 255.0 < t);
    }
}

static void test_known_box(void) {
    enum { W = 8, H = 6 };
    uint8_t a[W * H];
    memset(a, 0, sizeof(a));
    a[1 * W + 2] = 255;
    a[4 * W + 6] = 200;
    a[3 * W + 3] = 128;
    a[0 * W + 7] = 127; /* just below 0.5: not visible */
    PixelBox b = bbox_from_alpha(a, W, H, bbox_threshold_byte(0.5));
    CHECK_INT_EQ(b.empty, 0);
    CHECK_INT_EQ(b.x0, 2);
    CHECK_INT_EQ(b.y0, 1);
    CHECK_INT_EQ(b.x1, 7);
    CHECK_INT_EQ(b.y1, 5);
}

static void test_single_pixel(void) {
    uint8_t a[9] = {0, 0, 0, 0, 255, 0, 0, 0, 0};
    PixelBox b = bbox_from_alpha(a, 3, 3, 128);
    CHECK_INT_EQ(b.empty, 0);
    CHECK_INT_EQ(b.x0, 1);
    CHECK_INT_EQ(b.y0, 1);
    CHECK_INT_EQ(b.x1, 2);
    CHECK_INT_EQ(b.y1, 2);
}

static void test_fully_transparent(void) {
    uint8_t a[16 * 16];
    memset(a, 0, sizeof(a));
    CHECK_INT_EQ(bbox_from_alpha(a, 16, 16, 1).empty, 1);
    memset(a, 127, sizeof(a)); /* translucent everywhere, below threshold */
    CHECK_INT_EQ(bbox_from_alpha(a, 16, 16, 128).empty, 1);
}

static void test_fully_opaque(void) {
    uint8_t a[5 * 3];
    memset(a, 255, sizeof(a));
    PixelBox b = bbox_from_alpha(a, 5, 3, 128);
    CHECK_INT_EQ(b.x0, 0);
    CHECK_INT_EQ(b.y0, 0);
    CHECK_INT_EQ(b.x1, 5);
    CHECK_INT_EQ(b.y1, 3);
}

static void test_fit_square(void) {
    Rect r = bbox_fit_rect(112, 112, 224.0);
    CHECK_NEAR(r.x, 0.0, 1e-12);
    CHECK_NEAR(r.y, 0.0, 1e-12);
    CHECK_NEAR(r.w, 224.0, 1e-12);
    CHECK_NEAR(r.h, 224.0, 1e-12);
}

static void test_fit_wide_and_tall(void) {
    Rect wide = bbox_fit_rect(200, 100, 224.0);
    CHECK_NEAR(wide.w, 224.0, 1e-12);
    CHECK_NEAR(wide.h, 112.0, 1e-12);
    CHECK_NEAR(wide.x, 0.0, 1e-12);
    CHECK_NEAR(wide.y, 56.0, 1e-12);

    Rect tall = bbox_fit_rect(50, 100, 224.0);
    CHECK_NEAR(tall.w, 112.0, 1e-12);
    CHECK_NEAR(tall.h, 224.0, 1e-12);
    CHECK_NEAR(tall.x, 56.0, 1e-12);
    CHECK_NEAR(tall.y, 0.0, 1e-12);
}

static void test_box_to_sprite(void) {
    /* 112x112 emote, visible area [10, 100) x [20, 90): scaled 2x. */
    PixelBox pb = {10, 20, 100, 90, 0};
    Rect r = bbox_to_sprite(pb, 112, 112, 224.0);
    CHECK_NEAR(r.x, 20.0, 1e-12);
    CHECK_NEAR(r.y, 40.0, 1e-12);
    CHECK_NEAR(r.w, 180.0, 1e-12);
    CHECK_NEAR(r.h, 140.0, 1e-12);

    /* Non-square: 200x100 is drawn 224x112 at y=56, scale 1.12. */
    PixelBox wide = {0, 0, 200, 100, 0};
    Rect w = bbox_to_sprite(wide, 200, 100, 224.0);
    CHECK_NEAR(w.x, 0.0, 1e-12);
    CHECK_NEAR(w.y, 56.0, 1e-12);
    CHECK_NEAR(w.w, 224.0, 1e-12);
    CHECK_NEAR(w.h, 112.0, 1e-12);
}

int main(void) {
    RUN(test_threshold_byte);
    RUN(test_known_box);
    RUN(test_single_pixel);
    RUN(test_fully_transparent);
    RUN(test_fully_opaque);
    RUN(test_fit_square);
    RUN(test_fit_wide_and_tall);
    RUN(test_box_to_sprite);
    return TEST_EXIT();
}
