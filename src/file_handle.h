#ifndef FILE_HANDLE_H_
#define FILE_HANDLE_H_

#include <stddef.h>

#include "arena.h"

char *load_content_from_file(Arena *a, const char *file_path, size_t *out_len);

#endif // FILE_HANDLE_H_
