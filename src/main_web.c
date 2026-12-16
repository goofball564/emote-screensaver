/* emote-screensaver, web entry point (Emscripten): WebGL2 context, main loop
 * and input (html5.h). The per-frame logic is shared with the desktop build
 * (app.c). Settings come from the URL query, which web/shell.html passes as
 * key/value pairs in argv. The page markup, the error element, the canvas
 * sizing (ResizeObserver) and AVIF decoding (the browser's ImageDecoder) live
 * in web/shell.html.
 *
 * Startup: main() reads the settings and asks the page to decode every AVIF
 * in the assets folder (in parallel, asynchronously), then returns. When all
 * are done, the page calls emote_web_start(), which loads the emotes (taking
 * the AVIF frames the page decoded), uploads them and starts the main loop. */
#define _POSIX_C_SOURCE 200809L

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "app.h"
#include "config.h"
#include "dirlist.h"
#include "emotes.h"
#include "render.h"

#define PROG "emote-screensaver"
#define CANVAS "#canvas"

/* Thin calls into the helpers defined in web/shell.html. In EM_JS bodies,
 * use double-quoted strings and no ===/!== (the C preprocessor and
 * clang-format see them as C tokens). */
EM_JS(void, ui_show_error, (const char *text), { emoteUi.showError(UTF8ToString(text)); });
EM_JS(void, ui_hide_error, (void), { emoteUi.hideError(); });
EM_JS(void, ui_set_background, (const char *css), { emoteUi.setBackground(UTF8ToString(css)); });

/* Start decoding these AVIF files (paths separated by '\n', possibly none);
 * _emote_web_start is called once every one is decoded or has failed. */
EM_JS(void, ui_decode_avifs, (const char *paths), {
    var list = UTF8ToString(paths).split("\n").filter(function(p) { return p.length > 0; });
    emoteAvif.decodeAll(
        list, function(p) { return FS.readFile(p); }, function() { _emote_web_start(); });
});

/* The page's result for one AVIF, copied into malloc'd buffers (see
 * EmoteAvifDecoder); the page then drops its copy. */
EM_JS_DEPS(emote_take_avif, "$stringToUTF8");
EM_JS(int, ui_take_avif,
      (const char *path, int *w, int *h, int *frames, uint8_t **alpha, double **durations,
       char *why, int whylen),
      {
          var r = emoteAvif.take(UTF8ToString(path));
          if (typeof r.error == "string") {
              stringToUTF8(r.error, why, whylen);
              return -1;
          }
          var a = _malloc(Math.max(r.alpha.length, 1));
          var d = _malloc(Math.max(r.durations.length * 8, 8));
          if (!a || !d) {
              _free(a);
              _free(d);
              stringToUTF8("out of memory", why, whylen);
              return -1;
          }
          HEAPU8.set(r.alpha, a);
          HEAPF64.set(r.durations, d >> 3);
          HEAP32[w >> 2] = r.w;
          HEAP32[h >> 2] = r.h;
          HEAP32[frames >> 2] = r.frames;
          HEAPU32[alpha >> 2] = a;
          HEAPU32[durations >> 2] = d;
          return 0;
      });

static App app; /* zero-initialized */
static Renderer renderer;
static double last_time;
static int too_small; /* the viewport-too-small error is shown */

/* Latest size from the ResizeObserver, applied at the start of the next
 * frame (see emote_web_resize). */
static int resize_pending;
static int pending_fb_w, pending_fb_h;
static double pending_css_w, pending_css_h;

/* Same wording as the desktop's "emote-screensaver: error: ...", on the page
 * and in the console (stderr is console.error). */
static void fatal(const char *msg, const char *hint) {
    char text[1400];
    snprintf(text, sizeof(text), PROG ": error: %s%s%s", msg, hint != NULL ? "\n" : "",
             hint != NULL ? hint : "");
    fprintf(stderr, "%s\n", text);
    ui_show_error(text);
}

/* Called by the shell's ResizeObserver with the canvas size in device pixels
 * (exact, from devicePixelContentBoxSize where supported) and in CSS pixels.
 * Setting canvas.width here would clear the canvas after this frame was drawn
 * and show one blank frame, so it waits for the next animation frame. */
EMSCRIPTEN_KEEPALIVE void emote_web_resize(int fb_w, int fb_h, double css_w, double css_h) {
    pending_fb_w = fb_w;
    pending_fb_h = fb_h;
    pending_css_w = css_w;
    pending_css_h = css_h;
    resize_pending = 1;
}

static void apply_size(int fb_w, int fb_h, double css_w, double css_h) {
    if (fb_w < 1) {
        fb_w = 1;
    }
    if (fb_h < 1) {
        fb_h = 1;
    }
    emscripten_set_canvas_element_size(CANVAS, fb_w, fb_h);
    app.fb_w = fb_w;
    app.fb_h = fb_h;
    app_set_window_size(&app, css_w, css_h);
}

static int take_avif(const char *path, int *w, int *h, int *frames, uint8_t **alpha,
                     double **durations, char *why, size_t whylen) {
    return ui_take_avif(path, w, h, frames, alpha, durations, why, (int)whylen);
}

static EM_BOOL on_key(int type, const EmscriptenKeyboardEvent *e, void *user) {
    (void)type;
    (void)user;
    /* Physical key, like GLFW_KEY_N on the desktop. Esc does nothing here. */
    if (strcmp(e->code, "KeyN") == 0 && !e->ctrlKey && !e->altKey && !e->metaKey) {
        if (!e->repeat) {
            app.skip_requested = 1;
        }
        return EM_TRUE;
    }
    return EM_FALSE;
}

static void frame(void) {
    double now = emscripten_get_now() / 1000.0;
    double dt = now - last_time;
    last_time = now;

    if (resize_pending) {
        resize_pending = 0;
        apply_size(pending_fb_w, pending_fb_h, pending_css_w, pending_css_h);
    }

    /* The sprite square must fit in the viewport. Browser Sources can report
     * a tiny size while loading, so this recovers once the page is resized. */
    Config view = app.cfg;
    view.width = (int)floor(app.win_w);
    view.height = (int)floor(app.win_h);
    char err[512];
    if (config_validate(&view, err, sizeof(err)) != 0) {
        if (!too_small) {
            too_small = 1;
            fatal(err, NULL);
        }
        /* Background only: no stale sprite under the message. */
        render_frame(&renderer, app.fb_w, app.fb_h, app.cfg.background,
                     app.cfg.background_transparent, -1, 0, 0, 0, 0, 0, app.color.rgb,
                     (float)app.cfg.alpha_threshold);
        return;
    }
    if (too_small) {
        too_small = 0;
        ui_hide_error();
    }
    if (!app.started) {
        app_start(&app);
        dt = 0.0;
    }

    app_frame(&app, dt);
    PixelRect rect = {0, 0, 0, 0};
    int index = app_sprite_rect(&app, &rect) ? app.current : -1;
    render_frame(&renderer, app.fb_w, app.fb_h, app.cfg.background, app.cfg.background_transparent,
                 index, app.frame, rect.x, rect.y, rect.w, rect.h, app.color.rgb,
                 (float)app.cfg.alpha_threshold);
}

static int create_context(int transparent) {
    EmscriptenWebGLContextAttributes want;
    emscripten_webgl_init_context_attributes(&want);
    /* Keying safety: no MSAA, no depth/stencil, a fresh buffer every frame,
     * opaque unless the transparent background was asked for. */
    want.alpha = transparent ? EM_TRUE : EM_FALSE;
    want.premultipliedAlpha = EM_TRUE;
    want.depth = EM_FALSE;
    want.stencil = EM_FALSE;
    want.antialias = EM_FALSE;
    want.preserveDrawingBuffer = EM_FALSE;
    want.majorVersion = 2;
    want.minorVersion = 0;
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx = emscripten_webgl_create_context(CANVAS, &want);
    if (ctx <= 0) {
        return -1;
    }
    emscripten_webgl_make_context_current(ctx);

    /* What the browser actually gave us. */
    EmscriptenWebGLContextAttributes got;
    if (emscripten_webgl_get_context_attributes(ctx, &got) == EMSCRIPTEN_RESULT_SUCCESS) {
        if (got.antialias) {
            fprintf(stderr, "warning: the browser gave an antialiased WebGL context; edges may "
                            "look soft\n");
        }
        if (!got.alpha != !want.alpha) {
            fprintf(stderr, "warning: the WebGL context's alpha is %s, not %s as requested\n",
                    got.alpha ? "on" : "off", want.alpha ? "on" : "off");
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    char err[1024];

    /* argv[1..] are the URL query's key/value pairs. */
    int pairs = (argc - 1) / 2;
    if (config_load_pairs(&app.cfg, pairs, argv + 1, stderr, err, sizeof(err)) != 0) {
        fatal(err, NULL);
        return 0;
    }
    char css[16];
    if (app.cfg.background_transparent) {
        snprintf(css, sizeof(css), "transparent");
    } else {
        snprintf(css, sizeof(css), "#%02X%02X%02X", app.cfg.background.r, app.cfg.background.g,
                 app.cfg.background.b);
    }
    ui_set_background(css);

    /* Emotes are preloaded into /assets at build time. Without any, the build
     * preloads nothing; create the folder so the message says it is empty. */
    mkdir(app.cfg.assets_dir, 0755);

    /* The browser decodes the AVIFs; the rest of startup waits for it. If the
     * folder can't be listed, emote_web_start reports why. */
    PathList list;
    char *paths = NULL;
    if (dirlist_images(app.cfg.assets_dir, &list) == DIRLIST_OK) {
        size_t len = 1;
        for (int i = 0; i < list.count; i++) {
            len += strlen(list.paths[i]) + 1;
        }
        paths = (char *)malloc(len);
        if (paths != NULL) {
            paths[0] = '\0';
            for (int i = 0; i < list.count; i++) {
                if (dirlist_has_avif_extension(list.paths[i])) {
                    strcat(paths, list.paths[i]);
                    strcat(paths, "\n");
                }
            }
        }
        pathlist_free(&list);
    }
    ui_decode_avifs(paths != NULL ? paths : "");
    free(paths);
    return 0;
}

/* Called by the page once every AVIF is decoded (or has failed). */
EMSCRIPTEN_KEEPALIVE void emote_web_start(void) {
    char err[1024];
    if (emotes_load_dir(app.cfg.assets_dir, app.cfg.alpha_threshold, take_avif, &app.emotes, stderr,
                        err, sizeof(err)) != 0) {
        fatal(err, "Emotes are baked in at build time: add PNG or AVIF files to assets/ (or set "
                   "EMOTE_WEB_ASSETS_DIR) and rebuild.");
        return;
    }
    printf(PROG ": loaded %d emote%s\n", app.emotes.count, app.emotes.count == 1 ? "" : "s");

    if (create_context(app.cfg.background_transparent) != 0) {
        fatal("could not create a WebGL2 context (WebGL2 is unavailable or disabled in this "
              "browser)",
              NULL);
        return;
    }
    if (render_init(&renderer, err, sizeof(err)) != 0) {
        fatal(err, NULL);
        return;
    }
    render_check_framebuffer(stderr);
    if (render_upload_emotes(&renderer, &app.emotes, err, sizeof(err)) != 0) {
        fatal(err, NULL);
        return;
    }

    last_time = emscripten_get_now() / 1000.0;
    if (app_init(&app, (uint64_t)time(NULL) ^ (uint64_t)(last_time * 1e6)) != 0) {
        fatal("out of memory", NULL);
        return;
    }

    /* First size until the ResizeObserver reports the exact one. */
    double css_w = 0.0, css_h = 0.0;
    emscripten_get_element_css_size(CANVAS, &css_w, &css_h);
    double dpr = emscripten_get_device_pixel_ratio();
    apply_size((int)floor(css_w * dpr + 0.5), (int)floor(css_h * dpr + 0.5), css_w, css_h);

    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, on_key);
    emscripten_set_main_loop(frame, 0, EM_FALSE);
}
