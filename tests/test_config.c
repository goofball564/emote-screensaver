#include "test_fs.h"

#include "config.h"
#include "test_util.h"

#define INI "tmp_config_test.ini"
#define INI2 "tmp_config_test2.ini"
#define NO_FILE "tmp_config_does_not_exist.ini"

#define ARGC(a) ((int)(sizeof(a) / sizeof((a)[0])))

static ConfigStatus load(Config *cfg, int argc, char **argv, const char *def, char *err) {
    err[0] = '\0';
    return config_load(cfg, argc, argv, def, err, 512);
}

static void test_defaults(void) {
    Config c;
    config_defaults(&c);
    CHECK_INT_EQ(c.width, 1920);
    CHECK_INT_EQ(c.height, 1080);
    CHECK_INT_EQ(c.sprite_size, 224);
    CHECK(c.speed == 200.0);
    CHECK(c.switch_interval == 30.0);
    CHECK(c.background.r == 128 && c.background.g == 128 && c.background.b == 128);
    CHECK(c.alpha_threshold == 0.5);
    CHECK(strcmp(c.assets_dir, "assets") == 0);

    /* No args, missing default file: silently the defaults. */
    char *argv[] = {"prog"};
    char err[512];
    CHECK_INT_EQ(load(&c, ARGC(argv), argv, NO_FILE, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 1920);
    CHECK(c.speed == 200.0);
}

static void test_ini_parsing(void) {
    Config c;
    config_defaults(&c);
    char err[512];
    const char *text = "# comment\n"
                       "; also a comment\n"
                       "\n"
                       "  width = 800  \r\n"
                       "height=600\n"
                       "background = #00ff7F\n"
                       "speed = 12.5\n"
                       "assets_dir = my emotes/dir\n"
                       "switch_interval = 2\n"
                       "alpha_threshold = 1\n"
                       "sprite_size = 100"; /* no trailing newline */
    CHECK_INT_EQ(config_parse_ini(&c, text, "t.ini", err, sizeof(err)), 0);
    CHECK_INT_EQ(c.width, 800);
    CHECK_INT_EQ(c.height, 600);
    CHECK(c.background.r == 0x00 && c.background.g == 0xff && c.background.b == 0x7f);
    CHECK(c.speed == 12.5);
    CHECK(strcmp(c.assets_dir, "my emotes/dir") == 0);
    CHECK(c.switch_interval == 2.0);
    CHECK(c.alpha_threshold == 1.0);
    CHECK_INT_EQ(c.sprite_size, 100);
}

static void test_precedence(void) {
    CHECK_INT_EQ(fs_write_text(INI, "width = 1000\nheight = 700\nspeed = 50\n"), 0);
    Config c;
    char err[512];

    /* defaults -> file */
    char *a1[] = {"prog"};
    CHECK_INT_EQ(load(&c, ARGC(a1), a1, INI, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 1000);
    CHECK_INT_EQ(c.height, 700);
    CHECK(c.speed == 50.0);
    CHECK_INT_EQ(c.sprite_size, 224); /* untouched default */

    /* file -> flags (both flag forms) */
    char *a2[] = {"prog", "--width", "1200", "--speed=75.5", "--background=#102030"};
    CHECK_INT_EQ(load(&c, ARGC(a2), a2, INI, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 1200);
    CHECK_INT_EQ(c.height, 700);
    CHECK(c.speed == 75.5);
    CHECK(c.background.r == 0x10 && c.background.g == 0x20 && c.background.b == 0x30);

    /* --config replaces the default path; flags still win over it. */
    CHECK_INT_EQ(fs_write_text(INI2, "width = 640\nheight = 480\n"), 0);
    char *a3[] = {"prog", "--height", "500", "--config", INI2};
    CHECK_INT_EQ(load(&c, ARGC(a3), a3, INI, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 640);
    CHECK_INT_EQ(c.height, 500);
    CHECK(c.speed == 200.0); /* INI (the default path) was not read */

    char *a4[] = {"prog", ("--config=" INI2), "--sprite-size", "300"};
    CHECK_INT_EQ(load(&c, ARGC(a4), a4, NULL, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 640);
    CHECK_INT_EQ(c.sprite_size, 300);

    /* Last flag wins. */
    char *a5[] = {"prog", "--speed", "1", "--speed", "2"};
    CHECK_INT_EQ(load(&c, ARGC(a5), a5, NULL, err), CONFIG_OK);
    CHECK(c.speed == 2.0);

    /* All flags map to their keys. */
    char *a6[] = {"prog", "--width",      "900", "--height",          "800", "--sprite-size",
                  "64",   "--speed",      "10",  "--switch-interval", "0.5", "--alpha-threshold",
                  "0.25", "--assets-dir", "x/y"};
    CHECK_INT_EQ(load(&c, ARGC(a6), a6, NULL, err), CONFIG_OK);
    CHECK_INT_EQ(c.width, 900);
    CHECK_INT_EQ(c.height, 800);
    CHECK_INT_EQ(c.sprite_size, 64);
    CHECK(c.speed == 10.0);
    CHECK(c.switch_interval == 0.5);
    CHECK(c.alpha_threshold == 0.25);
    CHECK(strcmp(c.assets_dir, "x/y") == 0);

    remove(INI);
    remove(INI2);
}

static void test_help(void) {
    Config c;
    char err[512];
    char *a1[] = {"prog", "--width", "5", "--help"};
    CHECK_INT_EQ(load(&c, ARGC(a1), a1, NULL, err), CONFIG_HELP);
    char *a2[] = {"prog", "-h"};
    CHECK_INT_EQ(load(&c, ARGC(a2), a2, NULL, err), CONFIG_HELP);
}

static void expect_flag_error(char **argv, int argc, const char *needle) {
    Config c;
    char err[512];
    CHECK_INT_EQ(load(&c, argc, argv, NULL, err), CONFIG_ERROR);
    if (strstr(err, needle) == NULL) {
        fprintf(stderr, "  error message '%s' does not mention '%s'\n", err, needle);
        test_failures++;
    }
}

static void test_flag_errors(void) {
    char *a1[] = {"prog", "--bogus", "1"};
    expect_flag_error(a1, ARGC(a1), "--bogus");
    char *a2[] = {"prog", "--sprite_size", "100"}; /* underscore form is not a flag */
    expect_flag_error(a2, ARGC(a2), "--sprite_size");
    char *a3[] = {"prog", "--speed", "-5"};
    expect_flag_error(a3, ARGC(a3), "speed");
    char *a4[] = {"prog", "--speed", "0"};
    expect_flag_error(a4, ARGC(a4), "speed");
    char *a5[] = {"prog", "--background", "#80808"};
    expect_flag_error(a5, ARGC(a5), "#80808");
    char *a6[] = {"prog", "--background", "808080"};
    expect_flag_error(a6, ARGC(a6), "background");
    char *a7[] = {"prog", "--background", "#GG0000"};
    expect_flag_error(a7, ARGC(a7), "#GG0000");
    char *a8[] = {"prog", "--width", "12abc"};
    expect_flag_error(a8, ARGC(a8), "12abc");
    char *a9[] = {"prog", "--width", "-1920"};
    expect_flag_error(a9, ARGC(a9), "width");
    char *a10[] = {"prog", "--width"};
    expect_flag_error(a10, ARGC(a10), "needs a value");
    char *a11[] = {"prog", "--alpha-threshold", "0"};
    expect_flag_error(a11, ARGC(a11), "alpha_threshold");
    char *a12[] = {"prog", "--alpha-threshold", "1.5"};
    expect_flag_error(a12, ARGC(a12), "alpha_threshold");
    char *a13[] = {"prog", "--switch-interval", "nan"};
    expect_flag_error(a13, ARGC(a13), "switch_interval");
    char *a14[] = {"prog", "stray"};
    expect_flag_error(a14, ARGC(a14), "stray");
    char *a15[] = {"prog", "--config", NO_FILE};
    expect_flag_error(a15, ARGC(a15), NO_FILE);
    char *a16[] = {"prog", "--config"};
    expect_flag_error(a16, ARGC(a16), "--config");
    char *a17[] = {"prog", "--sprite-size", "1000", "--height", "720"};
    expect_flag_error(a17, ARGC(a17), "sprite_size");
    char *a18[] = {"prog", "--assets-dir="};
    expect_flag_error(a18, ARGC(a18), "assets_dir");
    char *a19[] = {"prog", "--speed", ""};
    expect_flag_error(a19, ARGC(a19), "speed");
    char *a20[] = {"prog", "--width", " 5"};
    expect_flag_error(a20, ARGC(a20), "width");
}

static void expect_ini_error(const char *text, const char *needle) {
    Config c;
    config_defaults(&c);
    char err[512] = "";
    CHECK(config_parse_ini(&c, text, "f.ini", err, sizeof(err)) != 0);
    if (strstr(err, needle) == NULL) {
        fprintf(stderr, "  error message '%s' does not mention '%s'\n", err, needle);
        test_failures++;
    }
}

static void test_ini_errors(void) {
    expect_ini_error("width = 10\nbogus = 1\n", "f.ini:2: unknown key 'bogus'");
    expect_ini_error("speed = -1\n", "f.ini:1: invalid value for speed");
    expect_ini_error("background = #12345\n", "invalid value for background");
    expect_ini_error("background = #808080 # gray\n", "background"); /* no inline comments */
    expect_ini_error("[section]\n", "f.ini:1: sections are not supported");
    expect_ini_error("\n\njust some words\n", "f.ini:3: expected 'key = value'");
    expect_ini_error("width =\n", "width");
    expect_ini_error("height = 1.5\n", "height");
    expect_ini_error("sprite-size = 10\n", "unknown key 'sprite-size'");

    /* An error in the file surfaces through config_load with the file name. */
    CHECK_INT_EQ(fs_write_text(INI, "width = 800\nspeed = fast\n"), 0);
    Config c;
    char err[512];
    char *argv[] = {"prog"};
    CHECK_INT_EQ(load(&c, ARGC(argv), argv, INI, err), CONFIG_ERROR);
    CHECK(strstr(err, INI ":2:") != NULL);
    remove(INI);
}

static void test_hex(void) {
    Rgb8 c;
    CHECK_INT_EQ(config_parse_hex_color("#808080", &c), 0);
    CHECK(c.r == 128 && c.g == 128 && c.b == 128);
    CHECK_INT_EQ(config_parse_hex_color("#aBcDeF", &c), 0);
    CHECK(c.r == 0xab && c.g == 0xcd && c.b == 0xef);
    CHECK(config_parse_hex_color("#8080800", &c) != 0);
    CHECK(config_parse_hex_color("#fff", &c) != 0);
    CHECK(config_parse_hex_color("", &c) != 0);
    CHECK(config_parse_hex_color("#80 080", &c) != 0);
}

int main(void) {
    RUN(test_defaults);
    RUN(test_ini_parsing);
    RUN(test_precedence);
    RUN(test_help);
    RUN(test_flag_errors);
    RUN(test_ini_errors);
    RUN(test_hex);
    return TEST_EXIT();
}
