/* Visible-pixel bounding box and sprite-square layout. No GL/GLFW. */
#ifndef EMOTE_BBOX_H
#define EMOTE_BBOX_H

#include <stdint.h>

#include "physics.h"

/* Half-open pixel box [x0, x1) x [y0, y1). empty is 1 if nothing is visible. */
typedef struct PixelBox {
    int x0, y0, x1, y1;
    int empty;
} PixelBox;

/* Smallest alpha byte b with b/255 >= threshold: the same test the fragment
 * shader applies at texel centers. */
uint8_t bbox_threshold_byte(double threshold);

/* Bounding box of pixels with alpha >= min_alpha. alpha is w*h bytes, rows
 * top to bottom. */
PixelBox bbox_from_alpha(const uint8_t *alpha, int w, int h, uint8_t min_alpha);

/* Where an img_w x img_h image is drawn inside a sprite square of edge
 * sprite_size: scaled to fit with aspect ratio kept, centered. Relative to the
 * square's top-left. */
Rect bbox_fit_rect(int img_w, int img_h, double sprite_size);

/* The collision box (visible pixels) in the same coordinates as fit_rect. */
Rect bbox_to_sprite(PixelBox box, int img_w, int img_h, double sprite_size);

#endif
