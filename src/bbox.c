#include "bbox.h"

#include <math.h>

uint8_t bbox_threshold_byte(double threshold) {
    double b = ceil(threshold * 255.0 - 1e-9);
    if (b < 1.0) {
        b = 1.0; /* threshold > 0, so alpha 0 is never visible */
    }
    if (b > 255.0) {
        b = 255.0;
    }
    return (uint8_t)b;
}

PixelBox bbox_from_alpha(const uint8_t *alpha, int w, int h, uint8_t min_alpha) {
    PixelBox box = {w, h, 0, 0, 1};
    for (int y = 0; y < h; y++) {
        const uint8_t *row = alpha + (long)y * w;
        for (int x = 0; x < w; x++) {
            if (row[x] >= min_alpha) {
                if (x < box.x0) {
                    box.x0 = x;
                }
                if (x + 1 > box.x1) {
                    box.x1 = x + 1;
                }
                if (y < box.y0) {
                    box.y0 = y;
                }
                if (y + 1 > box.y1) {
                    box.y1 = y + 1;
                }
                box.empty = 0;
            }
        }
    }
    if (box.empty) {
        box.x0 = box.y0 = box.x1 = box.y1 = 0;
    }
    return box;
}

static double fit_scale(int img_w, int img_h, double sprite_size) {
    int longest = img_w > img_h ? img_w : img_h;
    return sprite_size / (double)longest;
}

Rect bbox_fit_rect(int img_w, int img_h, double sprite_size) {
    double s = fit_scale(img_w, img_h, sprite_size);
    Rect r;
    r.w = img_w * s;
    r.h = img_h * s;
    r.x = (sprite_size - r.w) * 0.5;
    r.y = (sprite_size - r.h) * 0.5;
    return r;
}

Rect bbox_to_sprite(PixelBox box, int img_w, int img_h, double sprite_size) {
    Rect fit = bbox_fit_rect(img_w, img_h, sprite_size);
    double s = fit_scale(img_w, img_h, sprite_size);
    Rect r;
    r.x = fit.x + box.x0 * s;
    r.y = fit.y + box.y0 * s;
    r.w = (box.x1 - box.x0) * s;
    r.h = (box.y1 - box.y0) * s;
    return r;
}
