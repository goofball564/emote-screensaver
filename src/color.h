/* Vivid sprite colors. No GL/GLFW. */
#ifndef EMOTE_COLOR_H
#define EMOTE_COLOR_H

#include "config.h"
#include "rng.h"

#define COLOR_MIN_SAT 0.8
#define COLOR_MIN_VAL 0.9
/* A new hue is at least this far from the previous one, and (for a colored
 * background) from the background's hue. */
#define COLOR_MIN_HUE_DIST 60.0
/* Backgrounds with saturation and value at or above these count as having a
 * hue worth avoiding. Gray (#808080) has saturation 0, so it does not. */
#define COLOR_BG_HUE_MIN_SAT 0.2
#define COLOR_BG_HUE_MIN_VAL 0.2

typedef struct SpriteColor {
    double hue; /* degrees, [0, 360) */
    Rgb8 rgb;   /* quantized: exactly what is drawn */
} SpriteColor;

typedef struct ColorPicker {
    int have_prev;
    double prev_hue;
    int avoid_bg;
    double bg_hue;
} ColorPicker;

/* h in degrees (any value, wrapped), s and v in [0, 1]. Rounds to nearest. */
Rgb8 color_hsv_to_rgb8(double h, double s, double v);

/* Inverse, for tests and the background check. h in [0, 360). */
void color_rgb8_to_hsv(Rgb8 c, double *h, double *s, double *v);

/* Shortest distance between two hues, in [0, 180]. */
double color_hue_distance(double a, double b);

void color_picker_init(ColorPicker *p, Rgb8 background);

/* Random vivid color: S in [0.8, 1], V in [0.9, 1], hue uniform over the hues
 * at least 60 degrees from the previous pick and from the background's hue. */
SpriteColor color_pick(ColorPicker *p, Rng *rng);

#endif
