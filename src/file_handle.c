#include "file_handle.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "arena.h"
#include "utils.h"

char *load_content_from_file(Arena *a, const char *file_path, size_t *out_len) {
    if (a == NULL)
        ERR("Arena can't be null");
    if (file_path == NULL)
        ERR("File path shouldn't be null");

    FILE *file = fopen(file_path, "rb");
    if (file == NULL)
        ERRF("Failed to open '%s': %s", file_path, strerror(errno));

    if (fseek(file, 0, SEEK_END) != 0) {
        int err = errno;
        fclose(file);
        ERRF("Failed to seek '%s': %s", file_path, strerror(err));
    }

    long sz = ftell(file);
    if (sz < 0) {
        int err = errno;
        fclose(file);
        ERRF("Failed to get size of '%s': %s", file_path, strerror(err));
    }
    rewind(file);

    size_t len = (size_t)sz;
    char *file_content = (char *)arena_alloc(a, len + 1);
    size_t nread = fread(file_content, 1, len, file);
    int read_err = ferror(file) ? errno : 0;
    fclose(file);

    if (nread != len) {
        ERRF("Failed to read '%s': %s", file_path,
             read_err ? strerror(read_err) : "short read");
    }

    file_content[len] = '\0';
    if (out_len != NULL)
        *out_len = len;
    return file_content;
}
