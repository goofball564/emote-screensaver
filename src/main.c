/* emote-screensaver, desktop entry point: window, GL context, main loop and
 * input (GLFW). The per-frame logic is shared with the web build (app.c). */
#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "app.h"
#include "config.h"
#include "emotes.h"
#include "render.h"

#define PROG "emote-screensaver"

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
    app_set_window_size(app, w, h);
}

static void on_framebuffer_size(GLFWwindow *window, int w, int h) {
    App *app = (App *)glfwGetWindowUserPointer(window);
    app->fb_w = w;
    app->fb_h = h;
}

static void draw(const App *app, const Renderer *r) {
    PixelRect rect;
    if (!app_sprite_rect(app, &rect)) {
        return; /* minimized */
    }
    render_frame(r, app->fb_w, app->fb_h, app->cfg.background, 0, app->current, app->frame, rect.x,
                 rect.y, rect.w, rect.h, app->color.rgb, (float)app->cfg.alpha_threshold);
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

    if (emotes_load_dir(app.cfg.assets_dir, app.cfg.alpha_threshold, NULL, &app.emotes, stderr, err,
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

    glfwSetErrorCallback(on_glfw_error);
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE); /* keep the working directory */
    if (!glfwInit()) {
        fprintf(stderr, PROG ": error: could not initialize GLFW\n");
        goto cleanup;
    }

    if (app_init(&app, (uint64_t)time(NULL) ^ (uint64_t)glfwGetTimerValue()) != 0) {
        fprintf(stderr, PROG ": error: out of memory\n");
        goto cleanup;
    }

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

    int win_w = 0, win_h = 0;
    glfwGetWindowSize(window, &win_w, &win_h);
    app_set_window_size(&app, win_w, win_h);
    glfwGetFramebufferSize(window, &app.fb_w, &app.fb_h);
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, on_key);
    glfwSetWindowSizeCallback(window, on_window_size);
    glfwSetFramebufferSizeCallback(window, on_framebuffer_size);

    app_start(&app);

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        double now = glfwGetTime();
        app_frame(&app, now - last);
        last = now;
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
    app_free(&app);
    return exit_code;
}
