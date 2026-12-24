#ifndef TEST_COMMON_H_
#define TEST_COMMON_H_

#include <stdio.h>
#include <stdlib.h>

static int g_test_passed = 0;
static int g_test_failed = 0;
static int g_test_cur_failed = 0;

#define EXPECT(cond)                                                           \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            g_test_cur_failed = 1;                                             \
        }                                                                      \
    } while (0)

#define ASSERT(cond)                                                           \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            g_test_cur_failed = 1;                                             \
            return;                                                            \
        }                                                                      \
    } while (0)

#define RUN_TEST(fn)                                                           \
    do {                                                                       \
        g_test_cur_failed = 0;                                                 \
        fn();                                                                  \
        if (g_test_cur_failed) {                                               \
            fprintf(stderr, "[FAIL] %s\n", #fn);                               \
            g_test_failed++;                                                   \
        } else {                                                               \
            printf("[PASS] %s\n", #fn);                                        \
            g_test_passed++;                                                   \
        }                                                                      \
    } while (0)

#define TEST_SUMMARY()                                                         \
    do {                                                                       \
        printf("\nSummary: %d passed, %d failed\n", g_test_passed,             \
               g_test_failed);                                                 \
        return g_test_failed ? EXIT_FAILURE : EXIT_SUCCESS;                    \
    } while (0)

#endif // TEST_COMMON_H_
