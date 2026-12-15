#include "physics.h"

#include <math.h>
#include <stddef.h>

/* The allowed range for the square's coordinate on one axis is [lo, hi]. If
 * the box is as large as the window on that axis, the range collapses to lo. */
static void axis_range(double offset, double size, double bound, double *lo, double *hi) {
    *lo = -offset;
    *hi = bound - size - offset;
    if (*hi < *lo) {
        *hi = *lo;
    }
}

static double clampd(double v, double lo, double hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static int step_axis(double *pos, double *vel, double offset, double size, double bound,
                     double dt) {
    double lo, hi;
    axis_range(offset, size, bound, &lo, &hi);
    if (hi <= lo) {
        /* No room to move on this axis: pin it, never "bounce" every frame. */
        *pos = lo;
        return 0;
    }
    double p = *pos + *vel * dt;
    int flipped = 0;
    if (p < lo) {
        p = lo + (lo - p);
        *vel = fabs(*vel);
        flipped = 1;
    } else if (p > hi) {
        p = hi - (p - hi);
        *vel = -fabs(*vel);
        flipped = 1;
    }
    *pos = clampd(p, lo, hi);
    return flipped;
}

void physics_init(Body *b, Rect box, double bounds_w, double bounds_h, double speed, Rng *rng) {
    double lo, hi;
    axis_range(box.x, box.w, bounds_w, &lo, &hi);
    b->x = rng_range(rng, lo, hi);
    axis_range(box.y, box.h, bounds_h, &lo, &hi);
    b->y = rng_range(rng, lo, hi);

    double axis_speed = speed / sqrt(2.0);
    b->vx = (rng_u32(rng) & 1u) ? axis_speed : -axis_speed;
    b->vy = (rng_u32(rng) & 1u) ? axis_speed : -axis_speed;
}

int physics_step(Body *b, Rect box, double bounds_w, double bounds_h, double dt, int *flipped_x,
                 int *flipped_y) {
    if (!(dt > 0.0)) {
        dt = 0.0;
    }
    if (dt > PHYSICS_MAX_DT) {
        dt = PHYSICS_MAX_DT;
    }
    int fx = step_axis(&b->x, &b->vx, box.x, box.w, bounds_w, dt);
    int fy = step_axis(&b->y, &b->vy, box.y, box.h, bounds_h, dt);
    if (flipped_x != NULL) {
        *flipped_x = fx;
    }
    if (flipped_y != NULL) {
        *flipped_y = fy;
    }
    return fx || fy;
}

void physics_clamp(Body *b, Rect box, double bounds_w, double bounds_h) {
    double lo, hi;
    axis_range(box.x, box.w, bounds_w, &lo, &hi);
    b->x = clampd(b->x, lo, hi);
    axis_range(box.y, box.h, bounds_h, &lo, &hi);
    b->y = clampd(b->y, lo, hi);
}
