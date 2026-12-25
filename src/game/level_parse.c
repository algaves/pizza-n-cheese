/* Reads the level file. The format is in pc/level.h. */
#include <stdio.h>
#include <string.h>

#include "level_internal.h"

#define LINE_SIZE 128 /* a statement, without its comment */
#define MAX_WORDS 9   /* one more than a road can have */

/* Returns what is wrong with the line, or NULL. It cuts the line up. */
static const char *parse_line(_PC_PARSER *p, char *line, int number)
{
    char *words[MAX_WORDS];
    char *word = strtok(line, " \t\r");
    int count = 0;

    while (word != NULL && count < MAX_WORDS) {
        words[count++] = word;
        word = strtok(NULL, " \t\r");
    }
    if (count == 0) {
        return NULL;
    }
    if (p->road != NULL) {
        return _pc_continue_road(p, words, count);
    }
    if (strcmp(words[0], "zone") == 0) {
        return _pc_add_zone(p->level, words, count);
    }
    if (strcmp(words[0], "building") == 0) {
        return _pc_add_building(p->level, words, count);
    }
    if (strcmp(words[0], "parked") == 0) {
        return _pc_add_parked(p->level, words, count);
    }
    if (strcmp(words[0], "traffic") == 0) {
        return _pc_set_traffic(p->level, words, count);
    }
    if (strcmp(words[0], "road") == 0) {
        return _pc_start_road(p, words, count, number);
    }
    return "expected: zone, building, parked, traffic or road";
}

bool pc_parse_level(PC_LEVEL *level, const char *text, char *error,
                    size_t error_size)
{
    _PC_PARSER p = {level, NULL, 0};
    const char *problem = NULL;
    char line[LINE_SIZE];
    int number = 0;

    memset(level, 0, sizeof(*level));
    while (*text != '\0' && problem == NULL) {
        const size_t length = strcspn(text, "\n");
        const size_t used = strcspn(text, "#\n"); /* without the comment */

        number++;
        if (used >= sizeof(line)) {
            problem = "line too long";
        } else {
            memcpy(line, text, used);
            line[used] = '\0';
            problem = parse_line(&p, line, number);
        }
        text += length + (text[length] == '\n');
    }
    if (problem == NULL && p.road != NULL) {
        number = p.road_line;
        problem = "unterminated road: no close or end";
    }
    if (problem != NULL) {
        snprintf(error, error_size, "line %d: %s", number, problem);
        return false;
    }
    return true;
}
