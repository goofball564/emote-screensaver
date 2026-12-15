/* Small file-system helpers for tests that need real files. Include this
 * first: it sets the POSIX feature macro before any system header. */
#ifndef EMOTE_TEST_FS_H
#define EMOTE_TEST_FS_H

#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define fs_mkdir(p) _mkdir(p)
#define fs_rmdir(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define fs_mkdir(p) mkdir((p), 0755)
#define fs_rmdir(p) rmdir(p)
#endif

/* Write len bytes; returns 0 on success. */
static int fs_write(const char *path, const void *data, size_t len) {
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    size_t n = len > 0 ? fwrite(data, 1, len, f) : 0;
    int rc = fclose(f);
    return n == len && rc == 0 ? 0 : -1;
}

static int fs_write_text(const char *path, const char *text) {
    return fs_write(path, text, strlen(text));
}

#endif
