/* A level file's text. One that does not fit fails; it is not cut short. */
#ifndef TESTS_READ_LEVEL_H
#define TESTS_READ_LEVEL_H

#include "check.h"
#include "pc/level.h"

/* "" on failure. */
static inline const char *read_level_text(const char *path)
{
    static char text[PC_MAX_LEVEL_BYTES];
    FILE *file = fopen(path, "rb");
    size_t length = sizeof(text);

    CHECK(file != NULL);
    if (file != NULL) {
        length = fread(text, 1, sizeof(text), file);
        fclose(file);
        CHECK(length < sizeof(text));
    }
    text[length < sizeof(text) ? length : 0] = '\0';

    return text;
}

#endif
