#include "color.h"

#include <math.h>

static double wrap_hue(double h) {
    h = fmod(h, 360.0);
    if (h < 0.0) {
        h += 360.0;
    }
    if (h >= 360.0) {
        h = 0.0;
    }
    return h;
}

static uint8_t to_byte(double x) {
    double b = floor(x * 255.0 + 0.5);
    if (b < 0.0) {
        b = 0.0;
    }
    if (b > 255.0) {
        b = 255.0;
    }
    return (uint8_t)b;
}

Rgb8 color_hsv_to_rgb8(double h, double s, double v) {
    h = wrap_hue(h);
    double c = v * s;
    double hp = h / 60.0;
    double x = c * (1.0 - fabs(fmod(hp, 2.0) - 1.0));
    double r = 0.0, g = 0.0, b = 0.0;
    switch ((int)hp) {
    case 0:
        r = c, g = x;
        break;
    case 1:
        r = x, g = c;
        break;
    case 2:
        g = c, b = x;
        break;
    case 3:
        g = x, b = c;
        break;
    case 4:
        r = x, b = c;
        break;
    default:
        r = c, b = x;
        break;
    }
    double m = v - c;
    Rgb8 out = {to_byte(r + m), to_byte(g + m), to_byte(b + m)};
    return out;
}

void color_rgb8_to_hsv(Rgb8 c, double *h, double *s, double *v) {
    double r = c.r / 255.0, g = c.g / 255.0, b = c.b / 255.0;
    double mx = fmax(r, fmax(g, b));
    double mn = fmin(r, fmin(g, b));
    double d = mx - mn;
    double hue = 0.0;
    if (d > 0.0) {
        if (mx == r) {
            hue = 60.0 * fmod((g - b) / d, 6.0);
        } else if (mx == g) {
            hue = 60.0 * ((b - r) / d + 2.0);
        } else {
            hue = 60.0 * ((r - g) / d + 4.0);
        }
    }
    *h = wrap_hue(hue);
    *s = mx > 0.0 ? d / mx : 0.0;
    *v = mx;
}

double color_hue_distance(double a, double b) {
    double d = fmod(fabs(a - b), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}

void color_picker_init(ColorPicker *p, Rgb8 background) {
    double h, s, v;
    color_rgb8_to_hsv(background, &h, &s, &v);
    p->have_prev = 0;
    p->prev_hue = 0.0;
    p->avoid_bg = s >= COLOR_BG_HUE_MIN_SAT && v >= COLOR_BG_HUE_MIN_VAL;
    p->bg_hue = h;
}

typedef struct Arc {
    double lo, hi; /* [lo, hi) within [0, 360) */
} Arc;

/* Add the arc [center - r, center + r] (wrapped) as one or two non-wrapping arcs. */
static int add_excluded(Arc *arcs, int n, double center, double r) {
    double lo = wrap_hue(center - r);
    double hi = lo + 2.0 * r;
    if (hi <= 360.0) {
        arcs[n++] = (Arc){lo, hi};
    } else {
        arcs[n++] = (Arc){lo, 360.0};
        arcs[n++] = (Arc){0.0, hi - 360.0};
    }
    return n;
}

/* Uniform hue over [0, 360) minus the excluded arcs. */
static double pick_hue(Rng *rng, Arc *ex, int n) {
    /* Sort excluded arcs by start (n <= 4: insertion sort). */
    for (int i = 1; i < n; i++) {
        Arc a = ex[i];
        int j = i - 1;
        while (j >= 0 && ex[j].lo > a.lo) {
            ex[j + 1] = ex[j];
            j--;
        }
        ex[j + 1] = a;
    }
    /* Complement: allowed arcs. */
    Arc ok[8];
    int m = 0;
    double cursor = 0.0;
    for (int i = 0; i < n; i++) {
        if (ex[i].lo > cursor) {
            ok[m++] = (Arc){cursor, ex[i].lo};
        }
        if (ex[i].hi > cursor) {
            cursor = ex[i].hi;
        }
    }
    if (cursor < 360.0) {
        ok[m++] = (Arc){cursor, 360.0};
    }
    double total = 0.0;
    for (int i = 0; i < m; i++) {
        total += ok[i].hi - ok[i].lo;
    }
    if (m == 0 || total <= 0.0) {
        return rng_range(rng, 0.0, 360.0); /* unreachable: at most 240 deg excluded */
    }
    double u = rng_range(rng, 0.0, total);
    for (int i = 0; i < m; i++) {
        double len = ok[i].hi - ok[i].lo;
        if (u < len) {
            return wrap_hue(ok[i].lo + u);
        }
        u -= len;
    }
    return wrap_hue(ok[m - 1].hi - 1e-9);
}

SpriteColor color_pick(ColorPicker *p, Rng *rng) {
    Arc ex[4];
    int n = 0;
    if (p->have_prev) {
        n = add_excluded(ex, n, p->prev_hue, COLOR_MIN_HUE_DIST);
    }
    if (p->avoid_bg) {
        n = add_excluded(ex, n, p->bg_hue, COLOR_MIN_HUE_DIST);
    }
    SpriteColor c;
    c.hue = pick_hue(rng, ex, n);
    double s = rng_range(rng, COLOR_MIN_SAT, 1.0);
    double v = rng_range(rng, COLOR_MIN_VAL, 1.0);
    c.rgb = color_hsv_to_rgb8(c.hue, s, v);
    p->have_prev = 1;
    p->prev_hue = c.hue;
    return c;
}
