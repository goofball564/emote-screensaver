/* OpenGL 3.3 core (desktop) / WebGL2 (web) drawing: flat background + one
 * hard-edged silhouette. Requires a current context (and glad loaded on the
 * desktop). */
#ifndef EMOTE_RENDER_H
#define EMOTE_RENDER_H

#include <stddef.h>

#include "config.h"
#include "emotes.h"

typedef struct Renderer {
    unsigned int program;
    unsigned int vao, vbo;
    unsigned int *textures; /* one GL_R8 alpha texture per animation frame, emote
                               after emote */
    int texture_count;
    int *first_texture; /* per emote: index of its frame 0 in textures */
    int *frame_counts;  /* per emote */
    int emote_count;
    int u_rect, u_fb, u_mask, u_threshold, u_color;
} Renderer;

/* Fixed GL state for keying safety, shaders, quad. 0 on success. */
int render_init(Renderer *r, char *err, size_t errlen);

/* Print warnings for framebuffer properties that would break keying
 * (fewer than 8 bits per channel, multisampling). */
void render_check_framebuffer(FILE *warn);

/* Upload each frame of each emote's alpha as a texture. 0 on success. */
int render_upload_emotes(Renderer *r, const EmoteSet *set, char *err, size_t errlen);

/* Clear to bg (or, if transparent, to fully transparent: web only) and draw animation frame
 * `frame` of emote `index` (-1: none) into the framebuffer-pixel rect (x, y, w, h), top-left
 * origin. Pixels with sampled alpha < threshold are discarded; all others get exactly `color`. */
void render_frame(const Renderer *r, int fb_w, int fb_h, Rgb8 bg, int transparent, int index,
                  int frame, int x, int y, int w, int h, Rgb8 color, float threshold);

void render_shutdown(Renderer *r);

#endif
