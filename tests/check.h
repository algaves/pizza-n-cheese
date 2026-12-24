/* CHECK instead of assert, so the tests also run in release builds. */
#ifndef TESTS_CHECK_H
#define TESTS_CHECK_H

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define CHECK(condition) check((condition), #condition, __LINE__)
#define CLOSE(a, b, tolerance) \
    check_close((a), (b), (tolerance), #a " ~ " #b, __LINE__)

static int failures = 0;

static inline void check(bool ok, const char *text, int line)
{
    if (!ok) {
        printf("line %d: failed: %s\n", line, text);
        failures++;
    }
}

static inline void check_close(double a, double b, double tolerance,
                               const char *text, int line)
{
    if (!(fabs(a - b) <= tolerance)) {
        printf("line %d: failed: %s (%.9g vs %.9g)\n", line, text, a, b);
        failures++;
    }
}

static inline int report(void)
{
    if (failures != 0) {
        printf("%d checks failed\n", failures);
        return EXIT_FAILURE;
    }
    puts("all checks passed");

    return EXIT_SUCCESS;
}

#endif
