#include "emotes.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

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

/* Takes ownership of path on success. 0 on success, -1 if skipped. */
static int load_one(char *path, uint8_t min_alpha, double threshold, Emote *out, FILE *warn) {
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (rgba == NULL) {
        if (warn != NULL) {
            fprintf(warn, "warning: skipping '%s': %s\n", path, stbi_failure_reason());
        }
        return -1;
    }
    size_t n = (size_t)w * (size_t)h;
    uint8_t *alpha = (uint8_t *)malloc(n);
    if (alpha == NULL) {
        stbi_image_free(rgba);
        if (warn != NULL) {
            fprintf(warn, "warning: skipping '%s': out of memory\n", path);
        }
        return -1;
    }
    for (size_t i = 0; i < n; i++) {
        alpha[i] = rgba[i * 4 + 3];
    }
    stbi_image_free(rgba);

    PixelBox box = bbox_from_alpha(alpha, w, h, min_alpha);
    if (box.empty) {
        free(alpha);
        if (warn != NULL) {
            fprintf(warn,
                    "warning: skipping '%s': no pixel has alpha >= %g (the image is "
                    "transparent)\n",
                    path, threshold);
        }
        return -1;
    }
    out->path = path;
    out->w = w;
    out->h = h;
    out->alpha = alpha;
    out->box = box;
    return 0;
}

int emotes_load_dir(const char *dir, double alpha_threshold, EmoteSet *out, FILE *warn, char *err,
                    size_t errlen) {
    out->items = NULL;
    out->count = 0;

    PathList list;
    DirListStatus st = dirlist_png(dir, &list);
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
        set_err(err, errlen, "no .png files in assets folder '%s' (add your emotes there)", dir);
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
        set_err(err, errlen, "none of the %d .png file%s in assets folder '%s' could be loaded",
                total, total == 1 ? "" : "s", dir);
        return -1;
    }
    return 0;
}

void emotes_free(EmoteSet *set) {
    for (int i = 0; i < set->count; i++) {
        free(set->items[i].path);
        free(set->items[i].alpha);
    }
    free(set->items);
    set->items = NULL;
    set->count = 0;
}
