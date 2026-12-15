/* Per-frame screensaver logic shared by the desktop (main.c) and web
 * (main_web.c) entry points: emote switching, motion, color changes and the
 * sprite's framebuffer rect. No GL/GLFW/HTML5. */
#ifndef EMOTE_APP_H
#define EMOTE_APP_H

#include <stdint.h>

#include "color.h"
#include "config.h"
#include "emotes.h"
#include "physics.h"
#include "playlist.h"
#include "rng.h"

typedef struct App {
    Config cfg;
    EmoteSet emotes; /* owned: freed by app_free */
    Rect *fit;       /* per emote: drawn image rect inside the sprite square */
    Rect *boxes;     /* per emote: collision box inside the sprite square */
    Playlist playlist;
    int current;
    Body body;
    ColorPicker picker;
    SpriteColor color;
    Rng rng;
    double switch_timer;
    int skip_requested;
    int started;         /* app_start has run */
    double win_w, win_h; /* window coordinates (CSS pixels on the web) */
    int fb_w, fb_h;      /* framebuffer pixels */
} App;

/* A rect in framebuffer pixels, top-left origin. */
typedef struct PixelRect {
    int x, y, w, h;
} PixelRect;

/* Set app->cfg and app->emotes (at least one emote) first. Seeds the RNG,
 * lays out every emote in the sprite square, and creates the playlist and the
 * color picker (from neutral gray when the background is transparent).
 * Returns 0 on success, -1 if out of memory. */
int app_init(App *app, uint64_t seed);

/* Random start position and the first color. Needs a window size that fits
 * the sprite square (set with app_set_window_size). */
void app_start(App *app);

/* New window size, in window coordinates. Once started, the sprite is pulled
 * back inside (positions carry on). Zero sizes (minimized) are stored as is. */
void app_set_window_size(App *app, double w, double h);

/* One frame: dt (seconds) is clamped to [0, PHYSICS_MAX_DT], then the switch
 * timer / skip request, the physics step and the color change on a bounce. */
void app_frame(App *app, double dt);

/* Where to draw the current emote. Origin and size are rounded separately, so
 * the size (and the silhouette's shape) is the same in every frame. Returns 0
 * when there is nothing to draw (minimized, not started), else 1. */
int app_sprite_rect(const App *app, PixelRect *out);

void app_free(App *app);

#endif
