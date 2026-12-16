#include "emotes.h"

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <avif/avif.h>

#include "dirlist.h"
#include "stb_image.h"

static void set_err(char *err, size_t errlen, const char *fmt, ...) {
    if (err == NULL || errlen == 0) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errlen, fmt, ap);
    va_end(ap);
}

const uint8_t *emote_frame_alpha(const Emote *e, int frame) {
    return e->alpha + (size_t)frame * (size_t)e->w * (size_t)e->h;
}

/* A decoded image before the visibility check. */
typedef struct Decoded {
    int w, h, frame_count;
    uint8_t *alpha;
    double *durations;
} Decoded;

static void decoded_free(Decoded *d) {
    free(d->alpha);
    free(d->durations);
    d->alpha = NULL;
    d->durations = NULL;
}

/* Allocates d->alpha and d->durations (zeroed) for w x h x frames. */
static int decoded_alloc(Decoded *d, int w, int h, int frames, char *why, size_t whylen) {
    d->w = w;
    d->h = h;
    d->frame_count = frames;
    d->alpha = NULL;
    d->durations = NULL;
    if (w <= 0 || h <= 0 || frames <= 0) {
        snprintf(why, whylen, "the image is empty");
        return -1;
    }
    size_t px = (size_t)w * (size_t)h;
    if (px / (size_t)w != (size_t)h || px > SIZE_MAX / (size_t)frames) {
        snprintf(why, whylen, "the image is too large");
        return -1;
    }
    d->alpha = (uint8_t *)malloc(px * (size_t)frames);
    d->durations = (double *)calloc((size_t)frames, sizeof(double));
    if (d->alpha == NULL || d->durations == NULL) {
        decoded_free(d);
        snprintf(why, whylen, "out of memory");
        return -1;
    }
    return 0;
}

static int decode_png(const char *path, Decoded *out, char *why, size_t whylen) {
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (rgba == NULL) {
        snprintf(why, whylen, "%s", stbi_failure_reason());
        return -1;
    }
    if (decoded_alloc(out, w, h, 1, why, whylen) != 0) {
        stbi_image_free(rgba);
        return -1;
    }
    size_t n = (size_t)w * (size_t)h;
    for (size_t i = 0; i < n; i++) {
        out->alpha[i] = rgba[i * 4 + 3];
    }
    stbi_image_free(rgba);
    return 0;
}

static void avif_error(const avifDecoder *dec, avifResult r, char *why, size_t whylen) {
    if (dec != NULL && dec->diag.error[0] != '\0') {
        snprintf(why, whylen, "%s (%s)", avifResultToString(r), dec->diag.error);
    } else {
        snprintf(why, whylen, "%s", avifResultToString(r));
    }
}

/* One decoded frame's alpha into dst (w*h bytes). No alpha plane: opaque.
 * Alpha deeper than 8 bits is rounded to 8 bits, so the threshold means the
 * same as for a PNG. */
static void copy_alpha(const avifImage *img, uint8_t *dst) {
    int w = (int)img->width, h = (int)img->height;
    if (img->alphaPlane == NULL) {
        memset(dst, 255, (size_t)w * (size_t)h);
        return;
    }
    for (int y = 0; y < h; y++) {
        const uint8_t *row = img->alphaPlane + (size_t)y * img->alphaRowBytes;
        uint8_t *out = dst + (size_t)y * (size_t)w;
        if (img->depth <= 8) {
            memcpy(out, row, (size_t)w);
        } else {
            uint32_t max = (1u << img->depth) - 1u;
            const uint16_t *row16 = (const uint16_t *)(const void *)row;
            for (int x = 0; x < w; x++) {
                uint32_t v = row16[x] > max ? max : row16[x];
                out[x] = (uint8_t)((v * 255u + max / 2u) / max);
            }
        }
    }
}

/* Static or animated AVIF: every frame is decoded now, with its duration. */
static int decode_avif(const char *path, Decoded *out, char *why, size_t whylen) {
    unsigned char *data = NULL;
    size_t len = 0;
    if (dirlist_read_file(path, &data, &len) != 0) {
        snprintf(why, whylen, "could not read the file");
        return -1;
    }
    avifDecoder *dec = avifDecoderCreate();
    if (dec == NULL) {
        free(data);
        snprintf(why, whylen, "out of memory");
        return -1;
    }
    dec->maxThreads = 1;
    dec->codecChoice = AVIF_CODEC_CHOICE_AOM;
    dec->ignoreExif = AVIF_TRUE;
    dec->ignoreXMP = AVIF_TRUE;

    int rc = -1;
    avifResult r = avifDecoderSetIOMemory(dec, data, len);
    if (r == AVIF_RESULT_OK) {
        r = avifDecoderParse(dec);
    }
    if (r != AVIF_RESULT_OK) {
        avif_error(dec, r, why, whylen);
        goto done;
    }
    if (dec->image->width > (uint32_t)INT_MAX || dec->image->height > (uint32_t)INT_MAX) {
        snprintf(why, whylen, "the image is too large");
        goto done;
    }
    if (decoded_alloc(out, (int)dec->image->width, (int)dec->image->height, dec->imageCount, why,
                      whylen) != 0) {
        goto done;
    }
    size_t frame_px = (size_t)out->w * (size_t)out->h;
    for (int i = 0; i < out->frame_count; i++) {
        r = avifDecoderNextImage(dec);
        if (r != AVIF_RESULT_OK) {
            avif_error(dec, r, why, whylen);
            decoded_free(out);
            goto done;
        }
        if ((int)dec->image->width != out->w || (int)dec->image->height != out->h) {
            snprintf(why, whylen, "frame %d is %ux%u, not %dx%d like the first frame", i + 1,
                     (unsigned)dec->image->width, (unsigned)dec->image->height, out->w, out->h);
            decoded_free(out);
            goto done;
        }
        copy_alpha(dec->image, out->alpha + (size_t)i * frame_px);
        /* A still image has no timing: 0, like a PNG. */
        out->durations[i] = out->frame_count > 1 ? dec->imageTiming.duration : 0.0;
    }
    rc = 0;

done:
    avifDecoderDestroy(dec);
    free(data);
    return rc;
}

/* Takes ownership of path on success. 0 on success, -1 if skipped. */
static int load_one(char *path, uint8_t min_alpha, double threshold, Emote *out, FILE *warn) {
    Decoded d;
    char why[512];
    int failed = dirlist_has_avif_extension(path) ? decode_avif(path, &d, why, sizeof(why))
                                                  : decode_png(path, &d, why, sizeof(why));
    if (failed) {
        if (warn != NULL) {
            fprintf(warn, "warning: skipping '%s': %s\n", path, why);
        }
        return -1;
    }

    /* One fixed collision box: the union of every frame's visible pixels. A
     * frame with nothing visible just draws nothing. */
    PixelBox box = {0, 0, 0, 0, 1};
    for (int i = 0; i < d.frame_count; i++) {
        const uint8_t *alpha = d.alpha + (size_t)i * (size_t)d.w * (size_t)d.h;
        PixelBox fb = bbox_from_alpha(alpha, d.w, d.h, min_alpha);
        if (fb.empty) {
            continue;
        }
        if (box.empty) {
            box = fb;
        } else {
            box.x0 = fb.x0 < box.x0 ? fb.x0 : box.x0;
            box.y0 = fb.y0 < box.y0 ? fb.y0 : box.y0;
            box.x1 = fb.x1 > box.x1 ? fb.x1 : box.x1;
            box.y1 = fb.y1 > box.y1 ? fb.y1 : box.y1;
        }
    }
    if (box.empty) {
        decoded_free(&d);
        if (warn != NULL) {
            if (d.frame_count > 1) {
                fprintf(warn,
                        "warning: skipping '%s': no pixel in any of its %d frames has alpha >= "
                        "%g (every frame is transparent)\n",
                        path, d.frame_count, threshold);
            } else {
                fprintf(warn,
                        "warning: skipping '%s': no pixel has alpha >= %g (the image is "
                        "transparent)\n",
                        path, threshold);
            }
        }
        return -1;
    }
    out->path = path;
    out->w = d.w;
    out->h = d.h;
    out->frame_count = d.frame_count;
    out->alpha = d.alpha;
    out->durations = d.durations;
    out->box = box;
    return 0;
}

int emotes_load_dir(const char *dir, double alpha_threshold, EmoteSet *out, FILE *warn, char *err,
                    size_t errlen) {
    out->items = NULL;
    out->count = 0;

    PathList list;
    DirListStatus st = dirlist_images(dir, &list);
    if (st != DIRLIST_OK) {
        char cwd[1024];
        if (dirlist_cwd(cwd, sizeof(cwd)) != 0) {
            strcpy(cwd, "?");
        }
        if (st == DIRLIST_NOT_FOUND) {
            set_err(err, errlen,
                    "assets folder '%s' does not exist (relative paths are resolved against "
                    "the current directory, '%s')",
                    dir, cwd);
        } else if (st == DIRLIST_NOT_A_DIR) {
            set_err(err, errlen, "assets path '%s' is not a folder", dir);
        } else {
            set_err(err, errlen, "could not read assets folder '%s'", dir);
        }
        return -1;
    }
    if (list.count == 0) {
        set_err(err, errlen, "no .png or .avif files in assets folder '%s' (add your emotes there)",
                dir);
        return -1;
    }

    out->items = (Emote *)calloc((size_t)list.count, sizeof(Emote));
    if (out->items == NULL) {
        pathlist_free(&list);
        set_err(err, errlen, "out of memory");
        return -1;
    }
    uint8_t min_alpha = bbox_threshold_byte(alpha_threshold);
    for (int i = 0; i < list.count; i++) {
        if (load_one(list.paths[i], min_alpha, alpha_threshold, &out->items[out->count], warn) ==
            0) {
            out->count++;
            list.paths[i] = NULL; /* ownership moved */
        }
    }
    int total = list.count;
    pathlist_free(&list); /* frees the skipped paths; free(NULL) for the rest */

    if (out->count == 0) {
        emotes_free(out);
        set_err(err, errlen,
                "none of the %d .png or .avif file%s in assets folder '%s' could be loaded", total,
                total == 1 ? "" : "s", dir);
        return -1;
    }
    return 0;
}

void emotes_free(EmoteSet *set) {
    for (int i = 0; i < set->count; i++) {
        free(set->items[i].path);
        free(set->items[i].alpha);
        free(set->items[i].durations);
    }
    free(set->items);
    set->items = NULL;
    set->count = 0;
}
