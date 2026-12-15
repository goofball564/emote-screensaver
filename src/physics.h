/* Sprite motion and wall bouncing, in window coordinates. No GL/GLFW. */
#ifndef EMOTE_PHYSICS_H
#define EMOTE_PHYSICS_H

#include "rng.h"

/* Frames longer than this (window drag, system sleep) are shortened to it. */
#define PHYSICS_MAX_DT 0.25

typedef struct Rect {
    double x, y, w, h;
} Rect;

/* The sprite square's top-left corner and its velocity. */
typedef struct Body {
    double x, y;
    double vx, vy;
} Body;

/* box is the collision box relative to the sprite square's top-left. */

/* Random position with the box fully inside the bounds, moving along a random
 * diagonal at `speed` (the diagonal speed, so each axis gets speed/sqrt(2)). */
void physics_init(Body *b, Rect box, double bounds_w, double bounds_h, double speed, Rng *rng);

/* Advance by dt seconds (clamped to [0, PHYSICS_MAX_DT]). An axis whose box
 * crosses a wall reflects the overshoot back inside and flips that velocity
 * component; the box always ends up inside the bounds. Returns 1 if any axis
 * bounced this step (a corner hit is one bounce), else 0. The flip flags, if
 * not NULL, report which axes bounced. */
int physics_step(Body *b, Rect box, double bounds_w, double bounds_h, double dt, int *flipped_x,
                 int *flipped_y);

/* Move the body so its box is inside the bounds; velocity is unchanged. Used
 * after an emote switch (different box) or a window size change. */
void physics_clamp(Body *b, Rect box, double bounds_w, double bounds_h);

#endif
