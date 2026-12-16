#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define DIMENSION_MAX 16384
#define CONFIG_FILE_MAX (1024 * 1024)

typedef enum KeyType {
    KEY_INT,
    KEY_POSITIVE_DOUBLE,
    KEY_THRESHOLD,
    KEY_BACKGROUND,
    KEY_PATH
} KeyType;

typedef struct KeyInfo {
    const char *key; /* INI key; the flag is "--" + key with '_' -> '-' */
    KeyType type;
    size_t offset;
    const char *help;
} KeyInfo;

static const KeyInfo KEYS[] = {
    {"width", KEY_INT, offsetof(Config, width), "window width in pixels"},
    {"height", KEY_INT, offsetof(Config, height), "window height in pixels"},
    {"sprite_size", KEY_INT, offsetof(Config, sprite_size), "emote square size in pixels"},
    {"speed", KEY_POSITIVE_DOUBLE, offsetof(Config, speed), "diagonal speed in pixels/second"},
    {"switch_interval", KEY_POSITIVE_DOUBLE, offsetof(Config, switch_interval),
     "seconds between emote switches"},
    {"background", KEY_BACKGROUND, offsetof(Config, background),
     "background (key) color, #RRGGBB, or 'transparent' (web build only)"},
    {"alpha_threshold", KEY_THRESHOLD, offsetof(Config, alpha_threshold),
     "alpha cutoff for the silhouette, in (0, 1]"},
    {"assets_dir", KEY_PATH, offsetof(Config, assets_dir),
     "folder with .png/.avif emotes (relative to the working directory)"},
};
#define KEY_COUNT (sizeof(KEYS) / sizeof(KEYS[0]))

static void set_err(char *err, size_t errlen, const char *fmt, ...) {
    if (err == NULL || errlen == 0) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errlen, fmt, ap);
    va_end(ap);
}

void config_defaults(Config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->width = 1920;
    cfg->height = 1080;
    cfg->sprite_size = 224;
    cfg->speed = 200.0;
    cfg->switch_interval = 30.0;
    cfg->background.r = 0x80;
    cfg->background.g = 0x80;
    cfg->background.b = 0x80;
    cfg->alpha_threshold = 0.5;
    strcpy(cfg->assets_dir, "assets");
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

int config_parse_hex_color(const char *s, Rgb8 *out) {
    if (s == NULL || s[0] != '#' || strlen(s) != 7) {
        return -1;
    }
    int v[6];
    for (int i = 0; i < 6; i++) {
        v[i] = hex_digit(s[i + 1]);
        if (v[i] < 0) {
            return -1;
        }
    }
    out->r = (uint8_t)(v[0] * 16 + v[1]);
    out->g = (uint8_t)(v[2] * 16 + v[3]);
    out->b = (uint8_t)(v[4] * 16 + v[5]);
    return 0;
}

static int parse_int(const char *s, long *out) {
    if (*s == '\0' || isspace((unsigned char)*s)) {
        return -1;
    }
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return -1;
    }
    *out = v;
    return 0;
}

static int parse_double(const char *s, double *out) {
    if (*s == '\0' || isspace((unsigned char)*s)) {
        return -1;
    }
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || end == s || *end != '\0' || !isfinite(v)) {
        return -1;
    }
    *out = v;
    return 0;
}

/* ASCII-only, like the rest of the parser (strcasecmp is POSIX, not C11). */
static int equals_ignore_case(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

static const KeyInfo *find_key(const char *key) {
    for (size_t i = 0; i < KEY_COUNT; i++) {
        if (strcmp(KEYS[i].key, key) == 0) {
            return &KEYS[i];
        }
    }
    return NULL;
}

/* "--sprite-size" -> KeyInfo for "sprite_size". Only the dashed form matches. */
static const KeyInfo *find_flag(const char *flag, size_t len) {
    for (size_t i = 0; i < KEY_COUNT; i++) {
        const char *k = KEYS[i].key;
        if (strlen(k) != len) {
            continue;
        }
        size_t j = 0;
        for (; j < len; j++) {
            char want = k[j] == '_' ? '-' : k[j];
            if (flag[j] != want) {
                break;
            }
        }
        if (j == len) {
            return &KEYS[i];
        }
    }
    return NULL;
}

static int apply(Config *cfg, const KeyInfo *info, const char *value, char *err, size_t errlen) {
    char *base = (char *)cfg;
    switch (info->type) {
    case KEY_INT: {
        long v = 0;
        if (parse_int(value, &v) != 0 || v < 1 || v > DIMENSION_MAX) {
            set_err(err, errlen, "invalid value for %s: '%s' (must be a whole number from 1 to %d)",
                    info->key, value, DIMENSION_MAX);
            return -1;
        }
        *(int *)(base + info->offset) = (int)v;
        return 0;
    }
    case KEY_POSITIVE_DOUBLE: {
        double v = 0.0;
        if (parse_double(value, &v) != 0 || !(v > 0.0)) {
            set_err(err, errlen, "invalid value for %s: '%s' (must be a number greater than 0)",
                    info->key, value);
            return -1;
        }
        *(double *)(base + info->offset) = v;
        return 0;
    }
    case KEY_THRESHOLD: {
        double v = 0.0;
        if (parse_double(value, &v) != 0 || !(v > 0.0) || v > 1.0) {
            set_err(err, errlen,
                    "invalid value for %s: '%s' (must be a number greater than 0 and at most 1)",
                    info->key, value);
            return -1;
        }
        *(double *)(base + info->offset) = v;
        return 0;
    }
    case KEY_BACKGROUND: {
        if (equals_ignore_case(value, "transparent")) {
#ifdef __EMSCRIPTEN__
            cfg->background_transparent = 1;
            return 0;
#else
            set_err(err, errlen,
                    "invalid value for %s: '%s' (transparent is only supported in the web build)",
                    info->key, value);
            return -1;
#endif
        }
        Rgb8 c;
        if (config_parse_hex_color(value, &c) != 0) {
            set_err(err, errlen, "invalid value for %s: '%s' (must be a hex color like #808080)",
                    info->key, value);
            return -1;
        }
        *(Rgb8 *)(base + info->offset) = c;
        cfg->background_transparent = 0;
        return 0;
    }
    case KEY_PATH: {
        size_t len = strlen(value);
        if (len == 0) {
            set_err(err, errlen, "invalid value for %s: must not be empty", info->key);
            return -1;
        }
        if (len >= CONFIG_PATH_MAX) {
            set_err(err, errlen, "invalid value for %s: path is too long", info->key);
            return -1;
        }
        memcpy(base + info->offset, value, len + 1);
        return 0;
    }
    }
    set_err(err, errlen, "internal error: bad key type");
    return -1;
}

int config_set(Config *cfg, const char *key, const char *value, char *err, size_t errlen) {
    const KeyInfo *info = find_key(key);
    if (info == NULL) {
        set_err(err, errlen, "unknown key '%s'", key);
        return -1;
    }
    return apply(cfg, info, value, err, errlen);
}

static char *trim(char *s) {
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return s;
}

int config_parse_ini(Config *cfg, const char *text, const char *source, char *err, size_t errlen) {
    size_t len = strlen(text);
    char *buf = (char *)malloc(len + 1);
    if (buf == NULL) {
        set_err(err, errlen, "%s: out of memory", source);
        return -1;
    }
    memcpy(buf, text, len + 1);

    int rc = 0;
    int lineno = 0;
    char *line = buf;
    while (line != NULL) {
        char *next = strchr(line, '\n');
        if (next != NULL) {
            *next++ = '\0';
        }
        lineno++;
        char *s = trim(line);
        line = next;

        /* Comments only at the start of a line: '#' is part of color values. */
        if (*s == '\0' || *s == '#' || *s == ';') {
            continue;
        }
        if (*s == '[') {
            set_err(err, errlen, "%s:%d: sections are not supported: '%s'", source, lineno, s);
            rc = -1;
            break;
        }
        char *eq = strchr(s, '=');
        if (eq == NULL) {
            set_err(err, errlen, "%s:%d: expected 'key = value', got '%s'", source, lineno, s);
            rc = -1;
            break;
        }
        *eq = '\0';
        char *key = trim(s);
        char *value = trim(eq + 1);
        char msg[512];
        if (config_set(cfg, key, value, msg, sizeof(msg)) != 0) {
            set_err(err, errlen, "%s:%d: %s", source, lineno, msg);
            rc = -1;
            break;
        }
    }
    free(buf);
    return rc;
}

int config_validate(const Config *cfg, char *err, size_t errlen) {
    int min_side = cfg->width < cfg->height ? cfg->width : cfg->height;
    if (cfg->sprite_size > min_side) {
        set_err(err, errlen,
                "sprite_size (%d) must not be larger than the window's shorter side (%d)",
                cfg->sprite_size, min_side);
        return -1;
    }
    return 0;
}

/* Returns 1 if the file was read, 0 if it could not be opened, -1 on error. */
static int read_file(const char *path, char **out, char *err, size_t errlen) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    char *buf = (char *)malloc(CONFIG_FILE_MAX + 1);
    if (buf == NULL) {
        fclose(f);
        set_err(err, errlen, "%s: out of memory", path);
        return -1;
    }
    size_t n = fread(buf, 1, CONFIG_FILE_MAX + 1, f);
    int failed = ferror(f);
    fclose(f);
    if (failed) {
        free(buf);
        set_err(err, errlen, "%s: could not read file", path);
        return -1;
    }
    if (n > CONFIG_FILE_MAX) {
        free(buf);
        set_err(err, errlen, "%s: file is too large", path);
        return -1;
    }
    buf[n] = '\0';
    if (memchr(buf, '\0', n) != NULL) {
        free(buf);
        set_err(err, errlen, "%s: not a text file", path);
        return -1;
    }
    *out = buf;
    return 1;
}

static int is_flag(const char *arg, const char *name, const char **inline_value) {
    size_t n = strlen(name);
    if (strncmp(arg, name, n) != 0) {
        return 0;
    }
    if (arg[n] == '\0') {
        *inline_value = NULL;
        return 1;
    }
    if (arg[n] == '=') {
        *inline_value = arg + n + 1;
        return 1;
    }
    return 0;
}

ConfigStatus config_load(Config *cfg, int argc, char **argv, const char *default_path, char *err,
                         size_t errlen) {
    config_defaults(cfg);

    /* Pass 1: --help and --config. */
    const char *config_path = NULL;
    for (int i = 1; i < argc; i++) {
        const char *v = NULL;
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            return CONFIG_HELP;
        }
        if (is_flag(argv[i], "--config", &v)) {
            if (v == NULL) {
                if (i + 1 >= argc) {
                    set_err(err, errlen, "option '--config' needs a value");
                    return CONFIG_ERROR;
                }
                v = argv[++i];
            }
            if (*v == '\0') {
                set_err(err, errlen, "option '--config' needs a non-empty path");
                return CONFIG_ERROR;
            }
            config_path = v;
        }
    }

    /* Config file. */
    const char *path = config_path != NULL ? config_path : default_path;
    if (path != NULL) {
        char *text = NULL;
        int r = read_file(path, &text, err, errlen);
        if (r < 0) {
            return CONFIG_ERROR;
        }
        if (r == 0 && config_path != NULL) {
            set_err(err, errlen, "config file '%s' could not be opened", config_path);
            return CONFIG_ERROR;
        }
        if (r == 1) {
            int rc = config_parse_ini(cfg, text, path, err, errlen);
            free(text);
            if (rc != 0) {
                return CONFIG_ERROR;
            }
        }
    }

    /* Pass 2: flags override the file. */
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *v = NULL;
        if (is_flag(arg, "--config", &v)) {
            if (v == NULL) {
                i++;
            }
            continue;
        }
        if (strncmp(arg, "--", 2) != 0) {
            set_err(err, errlen, "unexpected argument '%s' (see --help)", arg);
            return CONFIG_ERROR;
        }
        const char *name = arg + 2;
        const char *eq = strchr(name, '=');
        size_t name_len = eq != NULL ? (size_t)(eq - name) : strlen(name);
        const KeyInfo *info = find_flag(name, name_len);
        if (info == NULL) {
            set_err(err, errlen, "unknown option '%.*s' (see --help)", (int)(name_len + 2), arg);
            return CONFIG_ERROR;
        }
        if (eq != NULL) {
            v = eq + 1;
        } else {
            if (i + 1 >= argc) {
                set_err(err, errlen, "option '%s' needs a value", arg);
                return CONFIG_ERROR;
            }
            v = argv[++i];
        }
        char msg[512];
        if (apply(cfg, info, v, msg, sizeof(msg)) != 0) {
            set_err(err, errlen, "option '--%.*s': %s", (int)name_len, name, msg);
            return CONFIG_ERROR;
        }
    }

    if (config_validate(cfg, err, errlen) != 0) {
        return CONFIG_ERROR;
    }
    return CONFIG_OK;
}

int config_load_pairs(Config *cfg, int count, char **kv, FILE *warn, char *err, size_t errlen) {
    config_defaults(cfg);
    for (int i = 0; i < count; i++) {
        const char *key = kv[2 * i];
        const char *value = kv[2 * i + 1];
        if (strcmp(key, "width") == 0 || strcmp(key, "height") == 0) {
            if (warn != NULL) {
                fprintf(warn,
                        "warning: URL parameter '%s' is ignored on the web (the page fills the "
                        "viewport)\n",
                        key);
            }
            continue;
        }
        if (strcmp(key, "assets_dir") == 0 || strcmp(key, "config") == 0) {
            set_err(err, errlen,
                    "URL parameter '%s' is not available in the web build (emotes are baked in "
                    "at build time)",
                    key);
            return -1;
        }
        const KeyInfo *info = find_key(key);
        if (info == NULL) {
            set_err(err, errlen, "unknown URL parameter '%s'", key);
            return -1;
        }
        char msg[512];
        if (apply(cfg, info, value, msg, sizeof(msg)) != 0) {
            set_err(err, errlen, "URL parameter '%s': %s", key, msg);
            return -1;
        }
    }
    return 0;
}

static void print_default(FILE *out, const Config *d, const KeyInfo *info) {
    const char *base = (const char *)d;
    switch (info->type) {
    case KEY_INT:
        fprintf(out, "%d", *(const int *)(base + info->offset));
        break;
    case KEY_POSITIVE_DOUBLE:
    case KEY_THRESHOLD:
        fprintf(out, "%g", *(const double *)(base + info->offset));
        break;
    case KEY_BACKGROUND: {
        const Rgb8 *c = (const Rgb8 *)(base + info->offset);
        fprintf(out, "#%02X%02X%02X", c->r, c->g, c->b);
        break;
    }
    case KEY_PATH:
        fprintf(out, "%s", base + info->offset);
        break;
    }
}

void config_print_usage(FILE *out, const char *prog) {
    Config d;
    config_defaults(&d);
    fprintf(out,
            "Usage: %s [options]\n"
            "\n"
            "Bounces a single-color emote silhouette over a flat background, for chroma\n"
            "keying in OBS. Keys: Esc quits, N skips to the next emote.\n"
            "\n"
            "Options (each can also be set as 'key = value' in the config file):\n",
            prog);
    for (size_t i = 0; i < KEY_COUNT; i++) {
        char flag[64];
        size_t j = 0;
        for (; KEYS[i].key[j] != '\0' && j < sizeof(flag) - 1; j++) {
            flag[j] = KEYS[i].key[j] == '_' ? '-' : KEYS[i].key[j];
        }
        flag[j] = '\0';
        fprintf(out, "  --%-18s %s (default: ", flag, KEYS[i].help);
        print_default(out, &d, &KEYS[i]);
        fprintf(out, ")\n");
    }
    fprintf(out,
            "  --%-18s read settings from this file (must exist)\n"
            "  --%-18s show this help\n"
            "\n"
            "Without --config, '%s' in the current directory is read if it exists.\n"
            "Precedence: built-in defaults, then the config file, then flags.\n"
            "Flags accept both '--key value' and '--key=value'.\n",
            "config <path>", "help", CONFIG_DEFAULT_PATH);
}
