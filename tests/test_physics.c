#include "physics.h"
#include "test_util.h"

#define W 1920.0
#define H 1080.0
#define EPS 1e-9

/* Collision box inside a 224 square, like a typical padded emote. */
static const Rect BOX = {10.0, 20.0, 200.0, 180.0};

static int box_inside(const Body *b, Rect box, double w, double h) {
    double l = b->x + box.x, t = b->y + box.y;
    return l >= -EPS && t >= -EPS && l + box.w <= w + EPS && t + box.h <= h + EPS;
}

static void test_right_edge_flips_x_only(void) {
    Body b = {W - BOX.x - BOX.w - 1.0, 500.0, 100.0, 100.0};
    int fx = 0, fy = 0;
    int bounced = physics_step(&b, BOX, W, H, 0.1, &fx, &fy);
    CHECK_INT_EQ(bounced, 1);
    CHECK_INT_EQ(fx, 1);
    CHECK_INT_EQ(fy, 0);
    CHECK(b.vx < 0.0);
    CHECK(b.vy > 0.0);
    /* Overshoot of 9 px is mirrored back: right edge is 9 px inside. */
    CHECK_NEAR(b.x + BOX.x + BOX.w, W - 9.0, 1e-9);
    CHECK(box_inside(&b, BOX, W, H));
}

static void test_left_edge_flips_x_only(void) {
    Body b = {-BOX.x + 1.0, 500.0, -100.0, -100.0};
    int fx = 0, fy = 0;
    CHECK_INT_EQ(physics_step(&b, BOX, W, H, 0.1, &fx, &fy), 1);
    CHECK_INT_EQ(fx, 1);
    CHECK_INT_EQ(fy, 0);
    CHECK(b.vx > 0.0);
    CHECK(b.vy < 0.0);
    CHECK(box_inside(&b, BOX, W, H));
}

static void test_top_and_bottom_flip_y_only(void) {
    Body top = {500.0, -BOX.y + 1.0, 100.0, -100.0};
    int fx = 0, fy = 0;
    CHECK_INT_EQ(physics_step(&top, BOX, W, H, 0.1, &fx, &fy), 1);
    CHECK_INT_EQ(fx, 0);
    CHECK_INT_EQ(fy, 1);
    CHECK(top.vy > 0.0);
    CHECK(top.vx > 0.0);

    Body bottom = {500.0, H - BOX.y - BOX.h - 1.0, -100.0, 100.0};
    CHECK_INT_EQ(physics_step(&bottom, BOX, W, H, 0.1, &fx, &fy), 1);
    CHECK_INT_EQ(fx, 0);
    CHECK_INT_EQ(fy, 1);
    CHECK(bottom.vy < 0.0);
    CHECK(bottom.vx < 0.0);
    CHECK(box_inside(&bottom, BOX, W, H));
}

static void test_corner_is_one_bounce(void) {
    Body b = {W - BOX.x - BOX.w - 1.0, H - BOX.y - BOX.h - 1.0, 100.0, 100.0};
    int fx = 0, fy = 0;
    int bounced = physics_step(&b, BOX, W, H, 0.1, &fx, &fy);
    CHECK_INT_EQ(bounced, 1); /* one bounce, not two */
    CHECK_INT_EQ(fx, 1);
    CHECK_INT_EQ(fy, 1);
    CHECK(b.vx < 0.0);
    CHECK(b.vy < 0.0);
    CHECK(box_inside(&b, BOX, W, H));
}

static void test_no_bounce_in_open_space(void) {
    Body b = {800.0, 400.0, 141.0, -141.0};
    int fx = 1, fy = 1;
    CHECK_INT_EQ(physics_step(&b, BOX, W, H, 1.0 / 60.0, &fx, &fy), 0);
    CHECK_INT_EQ(fx, 0);
    CHECK_INT_EQ(fy, 0);
    CHECK_NEAR(b.x, 800.0 + 141.0 / 60.0, 1e-9);
    CHECK_NEAR(b.y, 400.0 - 141.0 / 60.0, 1e-9);
}

static void test_touching_edge_is_not_a_bounce(void) {
    /* Moving away from a wall it touches: no bounce. */
    Body b = {-BOX.x, 500.0, 100.0, 100.0};
    CHECK_INT_EQ(physics_step(&b, BOX, W, H, 0.01, NULL, NULL), 0);
}

static void test_large_dt_is_clamped(void) {
    /* A huge frame (e.g. after sleep) must not tunnel or leave the window. */
    double dts[] = {10.0, 1e6, 1e300};
    for (int i = 0; i < 3; i++) {
        Body b = {900.0, 500.0, 5000.0, -5000.0};
        physics_step(&b, BOX, W, H, dts[i], NULL, NULL);
        CHECK(box_inside(&b, BOX, W, H));
    }
    /* dt is capped at PHYSICS_MAX_DT: with 200 px/s that's 50 px. */
    Body b = {900.0, 500.0, 200.0, 0.0};
    physics_step(&b, BOX, W, H, 100.0, NULL, NULL);
    CHECK_NEAR(b.x, 900.0 + 200.0 * PHYSICS_MAX_DT, 1e-9);
}

static void test_fast_speed_never_tunnels(void) {
    /* Overshoot larger than the whole free range: still inside, still flipped. */
    Rect big = {0.0, 0.0, 1000.0, 1000.0};
    Body b = {500.0, 40.0, 1e7, 1e7};
    int fx = 0, fy = 0;
    CHECK_INT_EQ(physics_step(&b, big, W, H, 0.1, &fx, &fy), 1);
    CHECK(box_inside(&b, big, W, H));
    CHECK(b.vx < 0.0);
    CHECK(b.vy < 0.0);
}

static void test_random_walk_stays_inside(void) {
    Rng rng;
    rng_seed(&rng, 1234);
    Body b;
    physics_init(&b, BOX, W, H, 2000.0, &rng);
    int bounces = 0;
    for (int i = 0; i < 100000; i++) {
        double dt = rng_range(&rng, 0.0, 0.3);
        bounces += physics_step(&b, BOX, W, H, dt, NULL, NULL);
        if (!box_inside(&b, BOX, W, H)) {
            CHECK(box_inside(&b, BOX, W, H));
            break;
        }
    }
    CHECK(bounces > 100);
}

static void test_init(void) {
    Rng rng;
    rng_seed(&rng, 99);
    int dirs[4] = {0, 0, 0, 0};
    for (int i = 0; i < 1000; i++) {
        Body b;
        physics_init(&b, BOX, W, H, 200.0, &rng);
        CHECK(box_inside(&b, BOX, W, H));
        /* 45 degrees at 200 px/s diagonal speed. */
        CHECK_NEAR(fabs(b.vx), 200.0 / sqrt(2.0), 1e-9);
        CHECK_NEAR(fabs(b.vy), fabs(b.vx), 1e-12);
        CHECK_NEAR(sqrt(b.vx * b.vx + b.vy * b.vy), 200.0, 1e-9);
        dirs[(b.vx > 0) * 2 + (b.vy > 0)]++;
    }
    for (int i = 0; i < 4; i++) {
        CHECK(dirs[i] > 150); /* all four diagonals happen */
    }
}

static void test_clamp_after_switch(void) {
    /* Small box hugging the right wall; a wider box would stick out. */
    Rect small = {100.0, 100.0, 24.0, 24.0};
    Body b = {W - 124.0, 500.0, 100.0, 100.0};
    CHECK(box_inside(&b, small, W, H));
    Rect wide = {0.0, 0.0, 224.0, 224.0};
    CHECK(!box_inside(&b, wide, W, H));
    double vx = b.vx, vy = b.vy;
    physics_clamp(&b, wide, W, H);
    CHECK(box_inside(&b, wide, W, H));
    CHECK_NEAR(b.x, W - 224.0, 1e-9);
    CHECK_NEAR(b.y, 500.0, 1e-9); /* y untouched */
    CHECK(b.vx == vx && b.vy == vy);
}

static void test_box_as_large_as_window(void) {
    Rect full = {0.0, 0.0, 300.0, 100.0};
    Body b = {0.0, 50.0, 100.0, 100.0};
    int fx = 0, fy = 0;
    for (int i = 0; i < 10; i++) {
        physics_step(&b, full, 300.0, 400.0, 0.1, &fx, &fy);
        CHECK_INT_EQ(fx, 0); /* pinned, never bounces on x */
        CHECK_NEAR(b.x, 0.0, 1e-12);
    }
}

int main(void) {
    RUN(test_right_edge_flips_x_only);
    RUN(test_left_edge_flips_x_only);
    RUN(test_top_and_bottom_flip_y_only);
    RUN(test_corner_is_one_bounce);
    RUN(test_no_bounce_in_open_space);
    RUN(test_touching_edge_is_not_a_bounce);
    RUN(test_large_dt_is_clamped);
    RUN(test_fast_speed_never_tunnels);
    RUN(test_random_walk_stays_inside);
    RUN(test_init);
    RUN(test_clamp_after_switch);
    RUN(test_box_as_large_as_window);
    return TEST_EXIT();
}
