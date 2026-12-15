/* emote-screensaver: window, GL context and main loop. All simulation logic
 * lives in the GL-free modules (physics, color, playlist, ...). */
#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "bbox.h"
#include "color.h"
#include "config.h"
#include "emotes.h"
#include "physics.h"
#include "playlist.h"
#include "render.h"
#include "rng.h"

#define PROG "emote-screensaver"

typedef struct App {
    Config cfg;
    EmoteSet emotes;
    Rect *fit;   /* per emote: drawn image rect inside the sprite square */
    Rect *boxes; /* per emote: collision box inside the sprite square */
    Playlist playlist;
    int current;
    Body body;
    ColorPicker picker;
    SpriteColor color;
    Rng rng;
    double switch_timer;
    int skip_requested;
    int win_w, win_h; /* window coordinates */
    int fb_w, fb_h;   /* framebuffer pixels */
} App;

static void on_glfw_error(int code, const char *desc) {
    fprintf(stderr, PROG ": GLFW error %d: %s\n", code, desc);
}

static void on_key(GLFWwindow *window, int key, int scancode, int action, int mods) {
    (void)scancode;
    (void)mods;
    App *app = (App *)glfwGetWindowUserPointer(window);
    if (action != GLFW_PRESS) {
        return;
    }
    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    } else if (key == GLFW_KEY_N) {
        app->skip_requested = 1;
    }
}

static void on_window_size(GLFWwindow *window, int w, int h) {
    App *app = (App *)glfwGetWindowUserPointer(window);
    app->win_w = w;
    app->win_h = h;
    if (w > 0 && h > 0) {
        physics_clamp(&app->body, app->boxes[app->current], w, h);
    }
}

static void on_framebuffer_size(GLFWwindow *window, int w, int h) {
    App *app = (App *)glfwGetWindowUserPointer(window);
    app->fb_w = w;
    app->fb_h = h;
}

static int round_px(double v) { return (int)floor(v + 0.5); }

static void draw(const App *app, const Renderer *r) {
    if (app->win_w <= 0 || app->win_h <= 0 || app->fb_w <= 0 || app->fb_h <= 0) {
        return; /* minimized */
    }
    /* Window coordinates -> framebuffer pixels (HiDPI). Origin and size are
     * rounded separately so the size, and with it the silhouette's exact
     * shape, is the same in every frame. */
    double sx = (double)app->fb_w / app->win_w;
    double sy = (double)app->fb_h / app->win_h;
    Rect fit = app->fit[app->current];
    int x = round_px((app->body.x + fit.x) * sx);
    int y = round_px((app->body.y + fit.y) * sy);
    int w = round_px(fit.w * sx);
    int h = round_px(fit.h * sy);
    render_frame(r, app->fb_w, app->fb_h, app->cfg.background, app->current, x, y, w, h,
                 app->color.rgb, (float)app->cfg.alpha_threshold);
}

static GLFWwindow *create_window(const Config *cfg) {
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE); /* required on macOS */
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    /* Keying safety: plain 8-bit RGBA, no MSAA, no sRGB, opaque. */
    glfwWindowHint(GLFW_RED_BITS, 8);
    glfwWindowHint(GLFW_GREEN_BITS, 8);
    glfwWindowHint(GLFW_BLUE_BITS, 8);
    glfwWindowHint(GLFW_ALPHA_BITS, 8);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_FALSE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    /* Sizes are window coordinates: points on macOS/Wayland, pixels on
     * Windows/X11 (GLFW_SCALE_TO_MONITOR stays off). */
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_FALSE);
    return glfwCreateWindow(cfg->width, cfg->height, PROG, NULL, NULL);
}

static int prepare_layout(App *app) {
    int n = app->emotes.count;
    app->fit = (Rect *)malloc(sizeof(Rect) * (size_t)n);
    app->boxes = (Rect *)malloc(sizeof(Rect) * (size_t)n);
    if (app->fit == NULL || app->boxes == NULL) {
        return -1;
    }
    double size = app->cfg.sprite_size;
    for (int i = 0; i < n; i++) {
        const Emote *e = &app->emotes.items[i];
        app->fit[i] = bbox_fit_rect(e->w, e->h, size);
        app->boxes[i] = bbox_to_sprite(e->box, e->w, e->h, size);
    }
    return 0;
}

static void switch_emote(App *app) {
    app->switch_timer = 0.0;
    if (app->emotes.count <= 1) {
        return;
    }
    app->current = playlist_next(&app->playlist, &app->rng);
    /* Position and velocity carry on; only pull the new box back inside. */
    physics_clamp(&app->body, app->boxes[app->current], app->win_w, app->win_h);
}

int main(int argc, char **argv) {
    static App app; /* zero-initialized */
    char err[1024];

    ConfigStatus cs = config_load(&app.cfg, argc, argv, CONFIG_DEFAULT_PATH, err, sizeof(err));
    if (cs == CONFIG_HELP) {
        config_print_usage(stdout, PROG);
        return 0;
    }
    if (cs == CONFIG_ERROR) {
        fprintf(stderr, PROG ": error: %s\n", err);
        return 2;
    }

    if (emotes_load_dir(app.cfg.assets_dir, app.cfg.alpha_threshold, &app.emotes, stderr, err,
                        sizeof(err)) != 0) {
        fprintf(stderr, PROG ": error: %s\n", err);
        return 1;
    }
    printf(PROG ": loaded %d emote%s from '%s'\n", app.emotes.count,
           app.emotes.count == 1 ? "" : "s", app.cfg.assets_dir);
    fflush(stdout);

    int exit_code = 1;
    GLFWwindow *window = NULL;
    Renderer renderer = {0};
    int renderer_ready = 0;

    if (prepare_layout(&app) != 0) {
        fprintf(stderr, PROG ": error: out of memory\n");
        goto cleanup;
    }

    glfwSetErrorCallback(on_glfw_error);
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE); /* keep the working directory */
    if (!glfwInit()) {
        fprintf(stderr, PROG ": error: could not initialize GLFW\n");
        goto cleanup;
    }

    rng_seed(&app.rng, (uint64_t)time(NULL) ^ (uint64_t)glfwGetTimerValue());
    if (playlist_init(&app.playlist, app.emotes.count, &app.rng) != 0) {
        fprintf(stderr, PROG ": error: out of memory\n");
        goto cleanup;
    }
    app.current = playlist_current(&app.playlist);

    window = create_window(&app.cfg);
    if (window == NULL) {
        fprintf(stderr, PROG ": error: could not create an OpenGL 3.3 core window\n");
        goto cleanup;
    }
    glfwMakeContextCurrent(window);
    if (gladLoadGL(glfwGetProcAddress) == 0) {
        fprintf(stderr, PROG ": error: could not load OpenGL functions\n");
        goto cleanup;
    }
    glfwSwapInterval(1);

    if (render_init(&renderer, err, sizeof(err)) != 0) {
        fprintf(stderr, PROG ": error: %s\n", err);
        goto cleanup;
    }
    renderer_ready = 1;
    render_check_framebuffer(stderr);
    if (render_upload_emotes(&renderer, &app.emotes, err, sizeof(err)) != 0) {
        fprintf(stderr, PROG ": error: %s\n", err);
        goto cleanup;
    }

    glfwGetWindowSize(window, &app.win_w, &app.win_h);
    glfwGetFramebufferSize(window, &app.fb_w, &app.fb_h);
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, on_key);
    glfwSetWindowSizeCallback(window, on_window_size);
    glfwSetFramebufferSizeCallback(window, on_framebuffer_size);

    physics_init(&app.body, app.boxes[app.current], app.win_w, app.win_h, app.cfg.speed, &app.rng);
    color_picker_init(&app.picker, app.cfg.background);
    app.color = color_pick(&app.picker, &app.rng);

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        double now = glfwGetTime();
        double dt = now - last;
        last = now;
        if (dt < 0.0) {
            dt = 0.0;
        }
        if (dt > PHYSICS_MAX_DT) {
            dt = PHYSICS_MAX_DT;
        }

        app.switch_timer += dt;
        if (app.skip_requested || app.switch_timer >= app.cfg.switch_interval) {
            app.skip_requested = 0;
            switch_emote(&app);
        }
        if (app.win_w > 0 && app.win_h > 0 &&
            physics_step(&app.body, app.boxes[app.current], app.win_w, app.win_h, dt, NULL, NULL)) {
            app.color = color_pick(&app.picker, &app.rng);
        }

        draw(&app, &renderer);
        glfwSwapBuffers(window);
    }
    exit_code = 0;

cleanup:
    if (renderer_ready) {
        render_shutdown(&renderer);
    }
    if (window != NULL) {
        glfwDestroyWindow(window);
    }
    glfwTerminate();
    playlist_free(&app.playlist);
    free(app.fit);
    free(app.boxes);
    emotes_free(&app.emotes);
    return exit_code;
}
