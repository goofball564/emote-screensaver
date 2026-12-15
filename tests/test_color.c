#include "color.h"
#include "test_util.h"

#define ITER 100000

static int rgb_eq(Rgb8 c, int r, int g, int b) { return c.r == r && c.g == g && c.b == b; }

static void test_hsv_known_values(void) {
    CHECK(rgb_eq(color_hsv_to_rgb8(0, 1, 1), 255, 0, 0));
    CHECK(rgb_eq(color_hsv_to_rgb8(60, 1, 1), 255, 255, 0));
    CHECK(rgb_eq(color_hsv_to_rgb8(120, 1, 1), 0, 255, 0));
    CHECK(rgb_eq(color_hsv_to_rgb8(180, 1, 1), 0, 255, 255));
    CHECK(rgb_eq(color_hsv_to_rgb8(240, 1, 1), 0, 0, 255));
    CHECK(rgb_eq(color_hsv_to_rgb8(300, 1, 1), 255, 0, 255));
    CHECK(rgb_eq(color_hsv_to_rgb8(360, 1, 1), 255, 0, 0));
    CHECK(rgb_eq(color_hsv_to_rgb8(-120, 1, 1), 0, 0, 255));
    CHECK(rgb_eq(color_hsv_to_rgb8(0, 0, 128.0 / 255.0), 128, 128, 128));

    double h, s, v;
    Rgb8 gray = {128, 128, 128};
    color_rgb8_to_hsv(gray, &h, &s, &v);
    CHECK_NEAR(s, 0.0, 1e-12);
    Rgb8 green = {0, 255, 0};
    color_rgb8_to_hsv(green, &h, &s, &v);
    CHECK_NEAR(h, 120.0, 1e-9);
    CHECK_NEAR(s, 1.0, 1e-12);
    CHECK_NEAR(v, 1.0, 1e-12);
}

static void test_hue_distance(void) {
    CHECK_NEAR(color_hue_distance(10, 350), 20.0, 1e-12);
    CHECK_NEAR(color_hue_distance(350, 10), 20.0, 1e-12);
    CHECK_NEAR(color_hue_distance(0, 180), 180.0, 1e-12);
    CHECK_NEAR(color_hue_distance(90, 90), 0.0, 1e-12);
}

static void check_vivid(SpriteColor c) {
    double h, s, v;
    color_rgb8_to_hsv(c.rgb, &h, &s, &v);
    /* Quantization to 8 bits moves S/V by well under 0.01. */
    CHECK(s >= COLOR_MIN_SAT - 0.01);
    CHECK(v >= COLOR_MIN_VAL - 0.01);
    /* Far from any gray: channel spread >= 0.8 * 0.9 * 255 ~ 183. */
    int mx = c.rgb.r > c.rgb.g ? c.rgb.r : c.rgb.g;
    mx = mx > c.rgb.b ? mx : c.rgb.b;
    int mn = c.rgb.r < c.rgb.g ? c.rgb.r : c.rgb.g;
    mn = mn < c.rgb.b ? mn : c.rgb.b;
    CHECK(mx - mn >= 182);
}

static void test_gray_background(void) {
    Rng rng;
    rng_seed(&rng, 42);
    ColorPicker p;
    Rgb8 gray = {128, 128, 128};
    color_picker_init(&p, gray);
    CHECK_INT_EQ(p.avoid_bg, 0);

    SpriteColor prev = color_pick(&p, &rng);
    check_vivid(prev);
    double min_dist = 360.0;
    int buckets[12] = {0};
    for (int i = 0; i < ITER; i++) {
        SpriteColor c = color_pick(&p, &rng);
        check_vivid(c);
        double d = color_hue_distance(c.hue, prev.hue);
        if (d < min_dist) {
            min_dist = d;
        }
        CHECK(c.hue >= 0.0 && c.hue < 360.0);
        buckets[(int)(c.hue / 30.0)]++;
        prev = c;
        if (test_failures > 20) {
            return;
        }
    }
    CHECK(min_dist >= COLOR_MIN_HUE_DIST - 1e-9);
    CHECK(min_dist < COLOR_MIN_HUE_DIST + 1.0); /* the boundary is reachable */
    for (int i = 0; i < 12; i++) {
        CHECK(buckets[i] > ITER / 12 / 2); /* every hue region is used */
    }
}

static void test_visible_hue_change(void) {
    /* After quantization, consecutive colors still differ by >= ~60 degrees. */
    Rng rng;
    rng_seed(&rng, 7);
    ColorPicker p;
    Rgb8 gray = {128, 128, 128};
    color_picker_init(&p, gray);
    SpriteColor prev = color_pick(&p, &rng);
    for (int i = 0; i < ITER; i++) {
        SpriteColor c = color_pick(&p, &rng);
        double h1, h2, s, v;
        color_rgb8_to_hsv(prev.rgb, &h1, &s, &v);
        color_rgb8_to_hsv(c.rgb, &h2, &s, &v);
        CHECK(color_hue_distance(h1, h2) >= COLOR_MIN_HUE_DIST - 1.0);
        CHECK(!rgb_eq(c.rgb, prev.rgb.r, prev.rgb.g, prev.rgb.b));
        prev = c;
        if (test_failures > 20) {
            return;
        }
    }
}

static void test_colored_background_hue_avoided(void) {
    Rgb8 bgs[] = {{0, 255, 0}, {0, 177, 64}, {0, 0, 255}, {255, 0, 255}};
    for (int k = 0; k < 4; k++) {
        Rng rng;
        rng_seed(&rng, 1000u + (uint64_t)k);
        ColorPicker p;
        color_picker_init(&p, bgs[k]);
        CHECK_INT_EQ(p.avoid_bg, 1);
        double prev_hue = -1.0;
        for (int i = 0; i < ITER / 4; i++) {
            SpriteColor c = color_pick(&p, &rng);
            CHECK(color_hue_distance(c.hue, p.bg_hue) >= COLOR_MIN_HUE_DIST - 1e-9);
            if (prev_hue >= 0.0) {
                CHECK(color_hue_distance(c.hue, prev_hue) >= COLOR_MIN_HUE_DIST - 1e-9);
            }
            prev_hue = c.hue;
            if (test_failures > 20) {
                return;
            }
        }
    }
}

static void test_dull_background_not_avoided(void) {
    ColorPicker p;
    Rgb8 dull[] = {{128, 128, 128}, {0, 0, 0}, {255, 255, 255}, {120, 128, 128}, {20, 0, 0}};
    for (int i = 0; i < 5; i++) {
        color_picker_init(&p, dull[i]);
        CHECK_INT_EQ(p.avoid_bg, 0);
    }
}

static void test_deterministic_with_seed(void) {
    Rng a, b;
    rng_seed(&a, 5);
    rng_seed(&b, 5);
    ColorPicker pa, pb;
    Rgb8 gray = {128, 128, 128};
    color_picker_init(&pa, gray);
    color_picker_init(&pb, gray);
    for (int i = 0; i < 100; i++) {
        SpriteColor ca = color_pick(&pa, &a);
        SpriteColor cb = color_pick(&pb, &b);
        CHECK(ca.hue == cb.hue);
        CHECK(rgb_eq(ca.rgb, cb.rgb.r, cb.rgb.g, cb.rgb.b));
    }
}

int main(void) {
    RUN(test_hsv_known_values);
    RUN(test_hue_distance);
    RUN(test_gray_background);
    RUN(test_visible_hue_change);
    RUN(test_colored_background_hue_avoided);
    RUN(test_dull_background_not_avoided);
    RUN(test_deterministic_with_seed);
    return TEST_EXIT();
}
