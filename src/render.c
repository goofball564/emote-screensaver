#include "render.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <glad/gl.h>
#endif
#include <stdarg.h>
#include <stdlib.h>

/* The same shader logic on both platforms; only the header differs:
 * GLSL 3.30 core on desktop, GLSL ES 3.00 (WebGL2) with explicit precision on
 * the web. highp keeps pixel positions and the threshold compare exact. */
#ifdef __EMSCRIPTEN__
static const char *SHADER_HEADER = "#version 300 es\n"
                                   "precision highp float;\n"
                                   "precision highp int;\n"
                                   "precision highp sampler2D;\n";
#else
static const char *SHADER_HEADER = "#version 330 core\n";
#endif

/* Vertices are a unit quad; u_rect places it in framebuffer pixels with a
 * top-left origin. uv (0,0) is the image's top-left texel row. */
static const char *VERTEX_SHADER = "layout(location = 0) in vec2 a_pos;\n"
                                   "uniform vec4 u_rect; // x, y, w, h in framebuffer pixels\n"
                                   "uniform vec2 u_fb;   // framebuffer size in pixels\n"
                                   "out vec2 v_uv;\n"
                                   "void main() {\n"
                                   "    vec2 p = u_rect.xy + a_pos * u_rect.zw;\n"
                                   "    vec2 ndc = vec2(p.x / u_fb.x * 2.0 - 1.0,\n"
                                   "                    1.0 - p.y / u_fb.y * 2.0);\n"
                                   "    gl_Position = vec4(ndc, 0.0, 1.0);\n"
                                   "    v_uv = a_pos;\n"
                                   "}\n";

/* Hard edge: linearly filtered alpha, thresholded. Every fragment is either
 * discarded (background stays exact) or written as the exact sprite color,
 * with alpha 1 so the window never turns translucent. Blending is off. */
static const char *FRAGMENT_SHADER = "in vec2 v_uv;\n"
                                     "uniform sampler2D u_mask;\n"
                                     "uniform float u_threshold;\n"
                                     "uniform vec3 u_color;\n"
                                     "out vec4 o_color;\n"
                                     "void main() {\n"
                                     "    if (texture(u_mask, v_uv).r < u_threshold) {\n"
                                     "        discard;\n"
                                     "    }\n"
                                     "    o_color = vec4(u_color, 1.0);\n"
                                     "}\n";

static void set_err(char *err, size_t errlen, const char *fmt, ...) {
    if (err == NULL || errlen == 0) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errlen, fmt, ap);
    va_end(ap);
}

static GLuint compile(GLenum type, const char *src, char *err, size_t errlen) {
    GLuint s = glCreateShader(type);
    const char *parts[2] = {SHADER_HEADER, src};
    glShaderSource(s, 2, parts, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, (GLsizei)sizeof(log), NULL, log);
        set_err(err, errlen, "shader compile failed: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

int render_init(Renderer *r, char *err, size_t errlen) {
    r->program = 0;
    r->vao = r->vbo = 0;
    r->textures = NULL;
    r->texture_count = 0;
    r->first_texture = NULL;
    r->frame_counts = NULL;
    r->emote_count = 0;

    /* Keying safety: nothing may mix sprite color with the background or
     * shift the background value. */
    glDisable(GL_BLEND);
    glDisable(GL_DITHER); /* enabled by default in GL */
#ifndef __EMSCRIPTEN__
    /* Not in WebGL2: there, the context is created with antialias: false and
     * the default framebuffer is never sRGB. */
    glDisable(GL_MULTISAMPLE);
#endif
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
#ifndef __EMSCRIPTEN__
    glDisable(GL_FRAMEBUFFER_SRGB);
#endif
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    GLuint vs = compile(GL_VERTEX_SHADER, VERTEX_SHADER, err, errlen);
    if (vs == 0) {
        return -1;
    }
    GLuint fs = compile(GL_FRAGMENT_SHADER, FRAGMENT_SHADER, err, errlen);
    if (fs == 0) {
        glDeleteShader(vs);
        return -1;
    }
    r->program = glCreateProgram();
    glAttachShader(r->program, vs);
    glAttachShader(r->program, fs);
    glLinkProgram(r->program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(r->program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(r->program, (GLsizei)sizeof(log), NULL, log);
        set_err(err, errlen, "shader link failed: %s", log);
        return -1;
    }
    r->u_rect = glGetUniformLocation(r->program, "u_rect");
    r->u_fb = glGetUniformLocation(r->program, "u_fb");
    r->u_mask = glGetUniformLocation(r->program, "u_mask");
    r->u_threshold = glGetUniformLocation(r->program, "u_threshold");
    r->u_color = glGetUniformLocation(r->program, "u_color");

    static const float quad[] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f};
    glGenVertexArrays(1, &r->vao);
    glGenBuffers(1, &r->vbo);
    glBindVertexArray(r->vao);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);
    glBindVertexArray(0);

    if (glGetError() != GL_NO_ERROR) {
        set_err(err, errlen, "OpenGL error during setup");
        return -1;
    }
    return 0;
}

/* The default framebuffer's color buffer: GLES/WebGL2 only name GL_BACK. */
#ifdef __EMSCRIPTEN__
#define DEFAULT_COLOR_BUFFER GL_BACK
#else
#define DEFAULT_COLOR_BUFFER GL_BACK_LEFT
#endif

void render_check_framebuffer(FILE *warn) {
    while (glGetError() != GL_NO_ERROR) {
    }
    GLint red = 0, green = 0, blue = 0;
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, DEFAULT_COLOR_BUFFER,
                                          GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE, &red);
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, DEFAULT_COLOR_BUFFER,
                                          GL_FRAMEBUFFER_ATTACHMENT_GREEN_SIZE, &green);
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, DEFAULT_COLOR_BUFFER,
                                          GL_FRAMEBUFFER_ATTACHMENT_BLUE_SIZE, &blue);
    if (glGetError() == GL_NO_ERROR && (red < 8 || green < 8 || blue < 8)) {
        fprintf(warn, "warning: framebuffer has %d/%d/%d color bits; colors may not be exact\n",
                (int)red, (int)green, (int)blue);
    }
    GLint sample_buffers = 0;
    glGetIntegerv(GL_SAMPLE_BUFFERS, &sample_buffers);
    if (sample_buffers > 0) {
        /* GL_MULTISAMPLE is disabled, so every sample still gets the same
         * value, but a driver override may be in play. */
        fprintf(warn, "warning: the driver gave a multisampled framebuffer; turn off forced "
                      "antialiasing in the GPU control panel if edges look soft\n");
    }
    while (glGetError() != GL_NO_ERROR) {
    }
}

int render_upload_emotes(Renderer *r, const EmoteSet *set, char *err, size_t errlen) {
    GLint max_size = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
    int total = 0;
    for (int i = 0; i < set->count; i++) {
        total += set->items[i].frame_count;
    }
    r->first_texture = (int *)calloc((size_t)set->count, sizeof(int));
    r->frame_counts = (int *)calloc((size_t)set->count, sizeof(int));
    r->textures = (unsigned int *)calloc((size_t)total, sizeof(unsigned int));
    if (r->first_texture == NULL || r->frame_counts == NULL || r->textures == NULL) {
        set_err(err, errlen, "out of memory");
        return -1;
    }
    r->emote_count = set->count;
    glGenTextures(total, r->textures);
    r->texture_count = total;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    int next = 0;
    for (int i = 0; i < set->count; i++) {
        const Emote *e = &set->items[i];
        if (e->w > max_size || e->h > max_size) {
            set_err(err, errlen, "'%s' is %dx%d, larger than this GPU's limit of %d", e->path, e->w,
                    e->h, (int)max_size);
            return -1;
        }
        r->first_texture[i] = next;
        r->frame_counts[i] = e->frame_count;
        /* Every frame exactly like a PNG: same format, filtering and
         * threshold, so outlines look the same. */
        for (int f = 0; f < e->frame_count; f++) {
            glBindTexture(GL_TEXTURE_2D, r->textures[next++]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, e->w, e->h, 0, GL_RED, GL_UNSIGNED_BYTE,
                         emote_frame_alpha(e, f));
            glGenerateMipmap(GL_TEXTURE_2D);
            /* Linear for smooth upscaled outlines (thresholded in the shader);
             * mipmaps so large sources shrink without aliasing. */
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    if (glGetError() != GL_NO_ERROR) {
        set_err(err, errlen, "OpenGL error while uploading textures");
        return -1;
    }
    return 0;
}

void render_frame(const Renderer *r, int fb_w, int fb_h, Rgb8 bg, int transparent, int index,
                  int frame, int x, int y, int w, int h, Rgb8 color, float threshold) {
    glViewport(0, 0, fb_w, fb_h);
    if (transparent) {
        /* Web only: fully transparent; the sprite is still written at alpha 1. */
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    } else {
        /* byte/255 converts back to exactly byte in an 8-bit unorm framebuffer. */
        glClearColor(bg.r / 255.0f, bg.g / 255.0f, bg.b / 255.0f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT);

    if (index < 0 || index >= r->emote_count || frame < 0 || frame >= r->frame_counts[index]) {
        return;
    }
    glUseProgram(r->program);
    glUniform4f(r->u_rect, (float)x, (float)y, (float)w, (float)h);
    glUniform2f(r->u_fb, (float)fb_w, (float)fb_h);
    glUniform1i(r->u_mask, 0);
    glUniform1f(r->u_threshold, threshold);
    glUniform3f(r->u_color, color.r / 255.0f, color.g / 255.0f, color.b / 255.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->textures[r->first_texture[index] + frame]);
    glBindVertexArray(r->vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

void render_shutdown(Renderer *r) {
    if (r->textures != NULL) {
        glDeleteTextures(r->texture_count, r->textures);
        free(r->textures);
        r->textures = NULL;
    }
    r->texture_count = 0;
    free(r->first_texture);
    free(r->frame_counts);
    r->first_texture = NULL;
    r->frame_counts = NULL;
    r->emote_count = 0;
    if (r->vbo != 0) {
        glDeleteBuffers(1, &r->vbo);
    }
    if (r->vao != 0) {
        glDeleteVertexArrays(1, &r->vao);
    }
    if (r->program != 0) {
        glDeleteProgram(r->program);
    }
    r->vbo = r->vao = r->program = 0;
}
