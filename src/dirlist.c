#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "dirlist.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Case-insensitive check that name ends with ext (ext is lowercase). */
static int has_extension(const char *name, const char *ext) {
    size_t n = strlen(name);
    size_t el = strlen(ext);
    if (n < el) {
        return 0;
    }
    const char *tail = name + n - el;
    for (size_t i = 0; i < el; i++) {
        if (tolower((unsigned char)tail[i]) != ext[i]) {
            return 0;
        }
    }
    return 1;
}

int dirlist_has_avif_extension(const char *name) { return has_extension(name, ".avif"); }

int dirlist_has_image_extension(const char *name) {
    return has_extension(name, ".png") || dirlist_has_avif_extension(name);
}

static FILE *open_read(const char *path);

int dirlist_read_file(const char *path, unsigned char **data, size_t *len) {
    *data = NULL;
    *len = 0;
    FILE *f = open_read(path);
    if (f == NULL) {
        return -1;
    }
    size_t cap = 0, n = 0;
    unsigned char *buf = NULL;
    for (;;) {
        if (n == cap) {
            size_t ncap = cap == 0 ? 65536 : cap * 2;
            unsigned char *nb = (unsigned char *)realloc(buf, ncap);
            if (nb == NULL) {
                free(buf);
                fclose(f);
                return -1;
            }
            buf = nb;
            cap = ncap;
        }
        size_t got = fread(buf + n, 1, cap - n, f);
        n += got;
        if (got == 0) {
            break;
        }
    }
    int failed = ferror(f);
    fclose(f);
    if (failed) {
        free(buf);
        return -1;
    }
    *data = buf;
    *len = n;
    return 0;
}

static char *join_path(const char *dir, const char *name) {
    size_t dl = strlen(dir);
    size_t nl = strlen(name);
    int need_sep = dl > 0 && dir[dl - 1] != '/' && dir[dl - 1] != '\\';
    char *p = (char *)malloc(dl + (size_t)need_sep + nl + 1);
    if (p == NULL) {
        return NULL;
    }
    memcpy(p, dir, dl);
    if (need_sep) {
        p[dl] = '/';
    }
    memcpy(p + dl + need_sep, name, nl + 1);
    return p;
}

static int push_path(PathList *list, int *cap, char *path) {
    if (list->count == *cap) {
        int ncap = *cap == 0 ? 16 : *cap * 2;
        char **np = (char **)realloc(list->paths, sizeof(char *) * (size_t)ncap);
        if (np == NULL) {
            return -1;
        }
        list->paths = np;
        *cap = ncap;
    }
    list->paths[list->count++] = path;
    return 0;
}

static int cmp_str(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

void pathlist_free(PathList *list) {
    for (int i = 0; i < list->count; i++) {
        free(list->paths[i]);
    }
    free(list->paths);
    list->paths = NULL;
    list->count = 0;
}

#ifdef _WIN32

static wchar_t *utf8_to_wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc(sizeof(wchar_t) * (size_t)n);
    if (w != NULL && MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n) <= 0) {
        free(w);
        return NULL;
    }
    return w;
}

static char *wide_to_utf8(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) {
        return NULL;
    }
    char *s = (char *)malloc((size_t)n);
    if (s != NULL && WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL) <= 0) {
        free(s);
        return NULL;
    }
    return s;
}

static FILE *open_read(const char *path) {
    wchar_t *wpath = utf8_to_wide(path);
    if (wpath == NULL) {
        return NULL;
    }
    FILE *f = _wfopen(wpath, L"rb");
    free(wpath);
    return f;
}

DirListStatus dirlist_images(const char *dir, PathList *out) {
    out->paths = NULL;
    out->count = 0;
    wchar_t *wdir = utf8_to_wide(dir);
    if (wdir == NULL) {
        return DIRLIST_ERROR;
    }
    DWORD attrs = GetFileAttributesW(wdir);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        free(wdir);
        return DIRLIST_NOT_FOUND;
    }
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        free(wdir);
        return DIRLIST_NOT_A_DIR;
    }

    size_t wl = wcslen(wdir);
    wchar_t *pattern = (wchar_t *)malloc(sizeof(wchar_t) * (wl + 3));
    if (pattern == NULL) {
        free(wdir);
        return DIRLIST_ERROR;
    }
    memcpy(pattern, wdir, sizeof(wchar_t) * wl);
    pattern[wl] = L'\\';
    pattern[wl + 1] = L'*';
    pattern[wl + 2] = L'\0';
    free(wdir);

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? DIRLIST_OK : DIRLIST_ERROR;
    }
    int cap = 0;
    DirListStatus status = DIRLIST_OK;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        char *name = wide_to_utf8(fd.cFileName);
        if (name == NULL) {
            status = DIRLIST_ERROR;
            break;
        }
        if (dirlist_has_image_extension(name)) {
            char *path = join_path(dir, name);
            if (path == NULL || push_path(out, &cap, path) != 0) {
                free(path);
                free(name);
                status = DIRLIST_ERROR;
                break;
            }
        }
        free(name);
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    if (status != DIRLIST_OK) {
        pathlist_free(out);
        return status;
    }
    if (out->count > 1) {
        qsort(out->paths, (size_t)out->count, sizeof(char *), cmp_str);
    }
    return DIRLIST_OK;
}

int dirlist_cwd(char *buf, size_t len) {
    wchar_t wbuf[4096];
    DWORD n = GetCurrentDirectoryW(4096, wbuf);
    if (n == 0 || n >= 4096) {
        return -1;
    }
    char *s = wide_to_utf8(wbuf);
    if (s == NULL) {
        return -1;
    }
    size_t sl = strlen(s);
    if (sl >= len) {
        free(s);
        return -1;
    }
    memcpy(buf, s, sl + 1);
    free(s);
    return 0;
}

#else /* POSIX */

static FILE *open_read(const char *path) { return fopen(path, "rb"); }

DirListStatus dirlist_images(const char *dir, PathList *out) {
    out->paths = NULL;
    out->count = 0;
    struct stat st;
    if (stat(dir, &st) != 0) {
        return errno == ENOENT || errno == ENOTDIR ? DIRLIST_NOT_FOUND : DIRLIST_ERROR;
    }
    if (!S_ISDIR(st.st_mode)) {
        return DIRLIST_NOT_A_DIR;
    }
    DIR *d = opendir(dir);
    if (d == NULL) {
        return DIRLIST_ERROR;
    }
    int cap = 0;
    DirListStatus status = DIRLIST_OK;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!dirlist_has_image_extension(e->d_name)) {
            continue;
        }
        char *path = join_path(dir, e->d_name);
        if (path == NULL) {
            status = DIRLIST_ERROR;
            break;
        }
        /* d_type is not reliable on every filesystem: stat (follows links). */
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
            free(path);
            continue;
        }
        if (push_path(out, &cap, path) != 0) {
            free(path);
            status = DIRLIST_ERROR;
            break;
        }
    }
    closedir(d);

    if (status != DIRLIST_OK) {
        pathlist_free(out);
        return status;
    }
    if (out->count > 1) {
        qsort(out->paths, (size_t)out->count, sizeof(char *), cmp_str);
    }
    return DIRLIST_OK;
}

int dirlist_cwd(char *buf, size_t len) { return getcwd(buf, len) != NULL ? 0 : -1; }

#endif
