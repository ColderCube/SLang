#ifndef UTILS_H_
#define UTILS_H_

#include <stdio.h>
#include <stdlib.h>

#define UNUSED(x) ((void)(x))

#define TODO(msg)                                                              \
    do {                                                                       \
        fprintf(stderr, "%s:%d: TODO (%s): %s\n", __FILE__, __LINE__,          \
                __func__, (msg));                                              \
        abort();                                                               \
    } while (0)

#define TODOF(fmt, ...)                                                        \
    do {                                                                       \
        fprintf(stderr, "%s:%d: TODO (%s): " fmt "\n", __FILE__, __LINE__,     \
                __func__, __VA_ARGS__);                                        \
        abort();                                                               \
    } while (0)

#define UNREACHABLE(msg)                                                       \
    do {                                                                       \
        fprintf(stderr, "%s:%d: UNREACHABLE (%s): %s\n", __FILE__, __LINE__,   \
                __func__, (msg));                                              \
        abort();                                                               \
    } while (0)

#define ERR(msg)                                                               \
    do {                                                                       \
        fprintf(stderr, "%s:%d: ERROR (%s): %s\n", __FILE__, __LINE__,         \
                __func__, (msg));                                              \
        exit(EXIT_FAILURE);                                                    \
    } while (0)

#define ERRF(fmt, ...)                                                         \
    do {                                                                       \
        fprintf(stderr, "%s:%d: ERROR (%s): " fmt "\n", __FILE__, __LINE__,    \
                __func__, __VA_ARGS__);                                        \
        exit(EXIT_FAILURE);                                                    \
    } while (0)

#endif // UTILS_H_
