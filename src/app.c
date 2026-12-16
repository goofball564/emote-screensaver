#include "app.h"

#include <math.h>
#include <stdlib.h>

#include "bbox.h"

int app_init(App *app, uint64_t seed) {
    int n = app->emotes.count;
    app->fit = (Rect *)malloc(sizeof(Rect) * (size_t)n);
    app->boxes = (Rect *)malloc(sizeof(Rect) * (size_t)n);
    if (app->fit == NULL || app->boxes == NULL) {
        return -1;
    }
    double size = app->cfg.sprite_size;
    for (int i = 0; i < n; i++) {
        const Emote *e = &app->emotes.items[i];
        app->fit[i] = bbox_fit_rect(e->w, e->h, size);
        app->boxes[i] = bbox_to_sprite(e->box, e->w, e->h, size);
    }

    rng_seed(&app->rng, seed);
    if (playlist_init(&app->playlist, n, &app->rng) != 0) {
        return -1;
    }
    app->current = playlist_current(&app->playlist);
    app->frame = 0;
    app->frame_elapsed = 0.0;
    app->switch_timer = 0.0;
    app->skip_requested = 0;
    app->started = 0;

    /* A transparent background has no hue to stay away from. */
    Rgb8 gray = {0x80, 0x80, 0x80};
    color_picker_init(&app->picker, app->cfg.background_transparent ? gray : app->cfg.background);
    return 0;
}

void app_start(App *app) {
    physics_init(&app->body, app->boxes[app->current], app->win_w, app->win_h, app->cfg.speed,
                 &app->rng);
    app->color = color_pick(&app->picker, &app->rng);
    app->frame = 0;
    app->frame_elapsed = 0.0;
    app->started = 1;
}

void app_set_window_size(App *app, double w, double h) {
    app->win_w = w;
    app->win_h = h;
    if (app->started && w > 0.0 && h > 0.0) {
        physics_clamp(&app->body, app->boxes[app->current], w, h);
    }
}

/* Returns 1 if another emote is now shown. */
static int switch_emote(App *app) {
    app->switch_timer = 0.0;
    if (app->emotes.count <= 1) {
        return 0; /* a single emote keeps its animation going */
    }
    app->current = playlist_next(&app->playlist, &app->rng);
    app->frame = 0;
    app->frame_elapsed = 0.0;
    /* Position and velocity carry on; only pull the new box back inside. */
    physics_clamp(&app->body, app->boxes[app->current], app->win_w, app->win_h);
    return 1;
}

double app_frame_duration(double duration) {
    if (!(duration > APP_TINY_FRAME_DURATION)) {
        return APP_MIN_FRAME_DURATION; /* also NaN */
    }
    return duration;
}

static void advance_animation(App *app, double dt) {
    const Emote *e = &app->emotes.items[app->current];
    if (e->frame_count <= 1 || e->durations == NULL) {
        return;
    }
    app->frame_elapsed += dt;
    /* Bounded: dt <= PHYSICS_MAX_DT and every duration is > 10 ms. */
    for (;;) {
        double d = app_frame_duration(e->durations[app->frame]);
        if (app->frame_elapsed < d) {
            break;
        }
        app->frame_elapsed -= d;
        app->frame = (app->frame + 1) % e->frame_count;
    }
}

void app_frame(App *app, double dt) {
    if (!(dt >= 0.0)) {
        dt = 0.0; /* also NaN */
    }
    if (dt > PHYSICS_MAX_DT) {
        dt = PHYSICS_MAX_DT;
    }
    app->switch_timer += dt;
    int switched = 0;
    if (app->skip_requested || app->switch_timer >= app->cfg.switch_interval) {
        app->skip_requested = 0;
        switched = switch_emote(app);
    }
    /* A newly shown emote starts its first frame now; dt was spent on the
     * previous one. */
    if (app->started && !switched) {
        advance_animation(app, dt);
    }
    if (app->started && app->win_w > 0.0 && app->win_h > 0.0 &&
        physics_step(&app->body, app->boxes[app->current], app->win_w, app->win_h, dt, NULL,
                     NULL)) {
        app->color = color_pick(&app->picker, &app->rng);
    }
}

static int round_px(double v) { return (int)floor(v + 0.5); }

int app_sprite_rect(const App *app, PixelRect *out) {
    if (!app->started || app->win_w <= 0.0 || app->win_h <= 0.0 || app->fb_w <= 0 ||
        app->fb_h <= 0) {
        return 0;
    }
    /* Window coordinates -> framebuffer pixels (HiDPI). Origin and size are
     * rounded separately so the size, and with it the silhouette's exact
     * shape, is the same in every frame. */
    double sx = (double)app->fb_w / app->win_w;
    double sy = (double)app->fb_h / app->win_h;
    Rect fit = app->fit[app->current];
    out->x = round_px((app->body.x + fit.x) * sx);
    out->y = round_px((app->body.y + fit.y) * sy);
    out->w = round_px(fit.w * sx);
    out->h = round_px(fit.h * sy);
    return 1;
}

void app_free(App *app) {
    playlist_free(&app->playlist);
    free(app->fit);
    free(app->boxes);
    app->fit = NULL;
    app->boxes = NULL;
    emotes_free(&app->emotes);
}
