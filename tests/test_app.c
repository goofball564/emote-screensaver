#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "test_util.h"

#define EPS 1e-9

/* An App with `count` fake emotes (layout data only; no pixels), started in a
 * W x H window with framebuffer scale `scale`. */
static void make_app(App *app, int count, double w, double h, double scale, int start) {
    memset(app, 0, sizeof(*app));
    config_defaults(&app->cfg);
    app->emotes.items = (Emote *)calloc((size_t)count, sizeof(Emote));
    app->emotes.count = count;
    for (int i = 0; i < count; i++) {
        Emote *e = &app->emotes.items[i];
        e->w = 112 + 8 * i;
        e->h = 112;
        e->frame_count = 1;
        e->durations = (double *)calloc(1, sizeof(double));
        e->box.x0 = 4;
        e->box.y0 = 6;
        e->box.x1 = e->w - 4;
        e->box.y1 = e->h - 2;
    }
    CHECK_INT_EQ(app_init(app, 1234), 0);
    app_set_window_size(app, w, h);
    app->fb_w = (int)floor(w * scale + 0.5);
    app->fb_h = (int)floor(h * scale + 0.5);
    if (start) {
        app_start(app);
    }
}

/* Turns emote i into an animation with these stored durations (seconds). */
static void make_animated(App *app, int i, int frames, const double *durations) {
    Emote *e = &app->emotes.items[i];
    free(e->durations);
    e->durations = (double *)malloc(sizeof(double) * (size_t)frames);
    memcpy(e->durations, durations, sizeof(double) * (size_t)frames);
    e->frame_count = frames;
}

static int box_inside(const App *app) {
    Rect box = app->boxes[app->current];
    double l = app->body.x + box.x, t = app->body.y + box.y;
    return l >= -EPS && t >= -EPS && l + box.w <= app->win_w + EPS && t + box.h <= app->win_h + EPS;
}

static void test_init(void) {
    App app;
    make_app(&app, 3, 1920, 1080, 1.0, 0);
    CHECK_INT_EQ(app.started, 0);
    CHECK(app.current >= 0 && app.current < 3);
    CHECK(app.fit != NULL && app.boxes != NULL);
    for (int i = 0; i < 3; i++) {
        /* Fitted into the 224 square, centered. */
        CHECK(app.fit[i].w <= 224.0 + EPS && app.fit[i].h <= 224.0 + EPS);
        CHECK(app.boxes[i].w > 0.0 && app.boxes[i].h > 0.0);
    }
    PixelRect r;
    CHECK_INT_EQ(app_sprite_rect(&app, &r), 0); /* not started: nothing to draw */

    /* Before the start, a resize just stores the size. */
    app.body.x = 5000.0;
    app_set_window_size(&app, 800, 600);
    CHECK(app.body.x == 5000.0);
    CHECK(app.win_w == 800.0 && app.win_h == 600.0);

    app_start(&app);
    CHECK_INT_EQ(app.started, 1);
    CHECK(box_inside(&app));
    CHECK_INT_EQ(app_sprite_rect(&app, &r), 1);
    app_free(&app);
    CHECK(app.fit == NULL && app.emotes.items == NULL);
}

static void test_dt_is_clamped(void) {
    App a, b;
    make_app(&a, 2, 1920, 1080, 1.0, 1);
    make_app(&b, 2, 1920, 1080, 1.0, 1);
    a.cfg.switch_interval = b.cfg.switch_interval = 1000.0;
    /* Away from the walls so neither steps bounces. */
    a.body.x = b.body.x = 800.0;
    a.body.y = b.body.y = 400.0;

    app_frame(&a, 10.0);
    app_frame(&b, PHYSICS_MAX_DT);
    CHECK_NEAR(a.body.x, b.body.x, EPS);
    CHECK_NEAR(a.body.y, b.body.y, EPS);
    CHECK_NEAR(a.switch_timer, PHYSICS_MAX_DT, EPS);

    double x = a.body.x;
    app_frame(&a, -3.0);
    CHECK(a.body.x == x);
    CHECK_NEAR(a.switch_timer, PHYSICS_MAX_DT, EPS);
    app_frame(&a, nan(""));
    CHECK(a.body.x == x);
    CHECK_NEAR(a.switch_timer, PHYSICS_MAX_DT, EPS);
    app_free(&a);
    app_free(&b);
}

static void test_switch_timer(void) {
    App app;
    make_app(&app, 2, 1920, 1080, 1.0, 1);
    app.cfg.switch_interval = 1.0;
    int first = app.current;
    for (int i = 0; i < 3; i++) {
        app_frame(&app, 0.25);
    }
    CHECK_INT_EQ(app.current, first);
    app_frame(&app, 0.25); /* reaches 1.0 */
    CHECK(app.current != first);
    CHECK_NEAR(app.switch_timer, 0.0, EPS);
    CHECK(box_inside(&app));
    app_free(&app);
}

static void test_skip(void) {
    App app;
    make_app(&app, 2, 1920, 1080, 1.0, 1);
    app_frame(&app, 0.1);
    int first = app.current;
    app.skip_requested = 1;
    app_frame(&app, 0.0);
    CHECK(app.current != first);
    CHECK_INT_EQ(app.skip_requested, 0);
    CHECK_NEAR(app.switch_timer, 0.0, EPS);

    /* With one emote a skip only resets the timer. */
    App one;
    make_app(&one, 1, 1920, 1080, 1.0, 1);
    app_frame(&one, 0.2);
    one.skip_requested = 1;
    app_frame(&one, 0.0);
    CHECK_INT_EQ(one.current, 0);
    CHECK_NEAR(one.switch_timer, 0.0, EPS);
    app_free(&app);
    app_free(&one);
}

static void test_color_changes_on_bounce_only(void) {
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 1);
    Rect box = app.boxes[0];
    app.body.x = 800.0;
    app.body.y = 400.0;
    app.body.vx = 100.0;
    app.body.vy = 100.0;
    SpriteColor before = app.color;
    app_frame(&app, 0.1);
    CHECK(app.color.hue == before.hue);

    app.body.x = 1920.0 - box.x - box.w - 1.0; /* 1 px from the right wall */
    app_frame(&app, 0.1);
    CHECK(app.body.vx < 0.0);
    CHECK(color_hue_distance(app.color.hue, before.hue) >= COLOR_MIN_HUE_DIST - EPS);
    app_free(&app);
}

static void test_resize_clamps(void) {
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 1);
    app.body.x = 1600.0;
    app.body.y = 800.0;
    app_set_window_size(&app, 640, 480);
    CHECK(box_inside(&app));

    /* Minimized (0 x 0): stored, nothing moves, nothing is drawn. */
    double x = app.body.x;
    app_set_window_size(&app, 0, 0);
    app_frame(&app, 0.1);
    CHECK(app.body.x == x);
    PixelRect r;
    CHECK_INT_EQ(app_sprite_rect(&app, &r), 0);
    app_free(&app);
}

/* The drawn size must not depend on the position, at any scale. */
static void check_rect_size_is_stable(double w, double h, double scale) {
    App app;
    make_app(&app, 2, w, h, scale, 1);
    Rect fit = app.fit[app.current];
    PixelRect r0;
    CHECK_INT_EQ(app_sprite_rect(&app, &r0), 1);
    CHECK_INT_EQ(r0.w, (int)floor(fit.w * app.fb_w / w + 0.5));
    CHECK_INT_EQ(r0.h, (int)floor(fit.h * app.fb_h / h + 0.5));
    app.cfg.switch_interval = 1000.0;
    for (int i = 0; i < 2000; i++) {
        app_frame(&app, 0.013);
        PixelRect r;
        CHECK_INT_EQ(app_sprite_rect(&app, &r), 1);
        CHECK_INT_EQ(r.w, r0.w);
        CHECK_INT_EQ(r.h, r0.h);
        /* The image rect may overhang (transparent padding); the visible box may not. */
        CHECK(box_inside(&app));
    }
    app_free(&app);
}

static void test_sprite_rect(void) {
    check_rect_size_is_stable(1920, 1080, 1.0);
    check_rect_size_is_stable(1280.8, 720.8, 1.25); /* fractional CSS viewport */
    check_rect_size_is_stable(960, 540, 2.0);
    check_rect_size_is_stable(1366, 768, 1.5);

    /* Scale 1: the rect is the window rect, rounded. */
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 1);
    app.body.x = 100.4;
    app.body.y = 50.6;
    Rect fit = app.fit[0];
    PixelRect r;
    CHECK_INT_EQ(app_sprite_rect(&app, &r), 1);
    CHECK_INT_EQ(r.x, (int)floor(100.4 + fit.x + 0.5));
    CHECK_INT_EQ(r.y, (int)floor(50.6 + fit.y + 0.5));

    /* Scale 2: everything doubles. */
    app.fb_w = 3840;
    app.fb_h = 2160;
    CHECK_INT_EQ(app_sprite_rect(&app, &r), 1);
    CHECK_INT_EQ(r.x, (int)floor((100.4 + fit.x) * 2.0 + 0.5));
    CHECK_INT_EQ(r.w, (int)floor(fit.w * 2.0 + 0.5));
    app_free(&app);
}

static void test_transparent_starts_from_gray(void) {
    Rgb8 green = {0, 255, 0};
    App app;

    /* Opaque green background: green's hue is avoided. */
    memset(&app, 0, sizeof(app));
    config_defaults(&app.cfg);
    app.cfg.background = green;
    app.emotes.items = (Emote *)calloc(1, sizeof(Emote));
    app.emotes.count = 1;
    app.emotes.items[0].w = app.emotes.items[0].h = 10;
    app.emotes.items[0].box.x1 = app.emotes.items[0].box.y1 = 10;
    CHECK_INT_EQ(app_init(&app, 7), 0);
    CHECK_INT_EQ(app.picker.avoid_bg, 1);
    app_free(&app);

    /* Transparent: no background hue, whatever background holds. */
    memset(&app, 0, sizeof(app));
    config_defaults(&app.cfg);
    app.cfg.background = green;
    app.cfg.background_transparent = 1;
    app.emotes.items = (Emote *)calloc(1, sizeof(Emote));
    app.emotes.count = 1;
    app.emotes.items[0].w = app.emotes.items[0].h = 10;
    app.emotes.items[0].box.x1 = app.emotes.items[0].box.y1 = 10;
    CHECK_INT_EQ(app_init(&app, 7), 0);
    CHECK_INT_EQ(app.picker.avoid_bg, 0);
    app_set_window_size(&app, 1920, 1080);
    app_start(&app);
    /* The previous-hue rule still applies. */
    double prev = app.color.hue;
    for (int i = 0; i < 200; i++) {
        SpriteColor c = color_pick(&app.picker, &app.rng);
        CHECK(color_hue_distance(c.hue, prev) >= COLOR_MIN_HUE_DIST - EPS);
        prev = c.hue;
    }
    app_free(&app);
}

/* Exact binary fractions, so the frame boundaries are hit exactly. */
#define STEP (1.0 / 64.0)

static void run_steps(App *app, int n) {
    for (int i = 0; i < n; i++) {
        app_frame(app, STEP);
    }
}

static void test_animation_uses_file_durations_and_loops(void) {
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 0);
    const double d[] = {0.125, 0.25, 0.0625}; /* 8, 16 and 4 steps */
    make_animated(&app, 0, 3, d);
    app.cfg.switch_interval = 0.5; /* a single emote: switching changes nothing */
    app_start(&app);
    CHECK_INT_EQ(app.frame, 0);

    run_steps(&app, 7);
    CHECK_INT_EQ(app.frame, 0);
    run_steps(&app, 1);
    CHECK_INT_EQ(app.frame, 1);
    run_steps(&app, 15);
    CHECK_INT_EQ(app.frame, 1);
    run_steps(&app, 1);
    CHECK_INT_EQ(app.frame, 2);
    run_steps(&app, 3);
    CHECK_INT_EQ(app.frame, 2);
    run_steps(&app, 1);
    CHECK_INT_EQ(app.frame, 0); /* looped */
    CHECK_NEAR(app.frame_elapsed, 0.0, EPS);

    /* Past the switch interval (0.4375 s so far, then more): the single
     * emote's animation keeps going instead of restarting. */
    run_steps(&app, 9);
    CHECK_INT_EQ(app.current, 0);
    CHECK_INT_EQ(app.frame, 1);

    /* dt is clamped like the physics: 10 s advances only 0.25 s. */
    app.frame = 0;
    app.frame_elapsed = 0.0;
    app_frame(&app, 10.0);
    CHECK_INT_EQ(app.frame, 1);
    CHECK_NEAR(app.frame_elapsed, 0.125, EPS);
    app_free(&app);
}

static void test_animation_restarts_when_shown(void) {
    App app;
    make_app(&app, 2, 1920, 1080, 1.0, 0);
    const double d[] = {0.125, 0.125, 0.125};
    make_animated(&app, 0, 3, d);
    make_animated(&app, 1, 3, d);
    app.cfg.switch_interval = 1000.0;
    app_start(&app);

    /* Skip (N) mid-animation: the next emote starts at frame 0, and the
     * frame's dt is not spent on it. */
    run_steps(&app, 9);
    CHECK_INT_EQ(app.frame, 1);
    int first = app.current;
    app.skip_requested = 1;
    app_frame(&app, 0.2);
    CHECK(app.current != first);
    CHECK_INT_EQ(app.frame, 0);
    CHECK_NEAR(app.frame_elapsed, 0.0, EPS);
    run_steps(&app, 1);
    CHECK_NEAR(app.frame_elapsed, STEP, EPS);

    /* The switch interval, mid-frame: also immediate, also frame 0. */
    run_steps(&app, 16);
    CHECK_INT_EQ(app.frame, 2);
    app.cfg.switch_interval = 0.01;
    int second = app.current;
    app_frame(&app, STEP);
    CHECK(app.current != second);
    CHECK_INT_EQ(app.frame, 0);
    CHECK_NEAR(app.frame_elapsed, 0.0, EPS);

    /* A (re)start begins at frame 0 too. */
    app.frame = 2;
    app.frame_elapsed = 0.1;
    app_start(&app);
    CHECK_INT_EQ(app.frame, 0);
    CHECK_NEAR(app.frame_elapsed, 0.0, EPS);
    app_free(&app);
}

static void test_min_frame_duration(void) {
    CHECK_NEAR(app_frame_duration(0.0), APP_MIN_FRAME_DURATION, EPS);
    CHECK_NEAR(app_frame_duration(0.001), APP_MIN_FRAME_DURATION, EPS);
    CHECK_NEAR(app_frame_duration(0.010), APP_MIN_FRAME_DURATION, EPS);
    CHECK_NEAR(app_frame_duration(-1.0), APP_MIN_FRAME_DURATION, EPS);
    CHECK_NEAR(app_frame_duration(nan("")), APP_MIN_FRAME_DURATION, EPS);
    CHECK_NEAR(app_frame_duration(0.011), 0.011, EPS);
    CHECK_NEAR(app_frame_duration(0.02), 0.02, EPS);
    CHECK_NEAR(app_frame_duration(2.5), 2.5, EPS);

    /* In the animation: 0 and 1 ms frames are shown for 0.1 s each. */
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 0);
    const double d[] = {0.0, 0.001};
    make_animated(&app, 0, 2, d);
    app_start(&app);
    app_frame(&app, 0.0625);
    CHECK_INT_EQ(app.frame, 0);
    app_frame(&app, 0.0625);
    CHECK_INT_EQ(app.frame, 1);
    CHECK_NEAR(app.frame_elapsed, 0.025, 1e-12);
    app_frame(&app, 0.0625);
    CHECK_INT_EQ(app.frame, 1);
    app_frame(&app, 0.0625);
    CHECK_INT_EQ(app.frame, 0);
    app_free(&app);
}

static void test_animation_keeps_box_and_rect(void) {
    App app;
    make_app(&app, 1, 1280, 720, 1.5, 0);
    const double d[] = {0.125, 0.125, 0.125, 0.125};
    make_animated(&app, 0, 4, d);
    app_start(&app);
    Rect box = app.boxes[0];
    PixelRect first;
    CHECK_INT_EQ(app_sprite_rect(&app, &first), 1);
    int seen[4] = {0, 0, 0, 0};
    for (int i = 0; i < 200; i++) {
        app_frame(&app, 1.0 / 60.0);
        seen[app.frame] = 1;
        CHECK(memcmp(&app.boxes[app.current], &box, sizeof(box)) == 0);
        PixelRect r;
        CHECK_INT_EQ(app_sprite_rect(&app, &r), 1);
        CHECK_INT_EQ(r.w, first.w);
        CHECK_INT_EQ(r.h, first.h);
        CHECK(box_inside(&app));
    }
    CHECK(seen[0] && seen[1] && seen[2] && seen[3]);
    app_free(&app);
}

static void test_static_emote_stays_on_frame_0(void) {
    App app;
    make_app(&app, 1, 1920, 1080, 1.0, 1);
    run_steps(&app, 100);
    CHECK_INT_EQ(app.frame, 0);
    app_free(&app);
}

int main(void) {
    RUN(test_init);
    RUN(test_dt_is_clamped);
    RUN(test_switch_timer);
    RUN(test_skip);
    RUN(test_color_changes_on_bounce_only);
    RUN(test_resize_clamps);
    RUN(test_sprite_rect);
    RUN(test_transparent_starts_from_gray);
    RUN(test_animation_uses_file_durations_and_loops);
    RUN(test_animation_restarts_when_shown);
    RUN(test_min_frame_duration);
    RUN(test_animation_keeps_box_and_rect);
    RUN(test_static_emote_stays_on_frame_0);
    return TEST_EXIT();
}
