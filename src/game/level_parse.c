/* Reads the level file. The format is in pc/level.h. */
#include <stdio.h>
#include <string.h>

#include "level_internal.h"

#define LINE_SIZE 160 /* a statement, without its comment */
#define MAX_WORDS 13  /* one more than people with a full cast have */

bool _pc_is_statement(const char *word)
{
    static const char *const words[] = {
        "zone", "building", "parked", "traffic", "road",
        "sea",  "island",   "area",   "path",    "prop",
        "ramp", "people", "events", "item", "route", "span",
        "split"};
    int i;

    for (i = 0; i < (int)(sizeof(words) / sizeof(words[0])); i++) {
        if (strcmp(word, words[i]) == 0) {
            return true;
        }
    }
    return false;
}

static const char *set_sea(PC_LEVEL *level, int count)
{
    if (count != 1) {
        return "expected: sea";
    }
    if (level->sea) {
        return "there is a sea already";
    }
    level->sea = true;

    return NULL;
}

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
    if (p->shape != NULL) {
        return _pc_continue_shape(p, words, count);
    }
    if (p->route != NULL) {
        return _pc_continue_sea_route(p, words, count);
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
    if (strcmp(words[0], "ramp") == 0) {
        return _pc_add_ramp(p->level, words, count);
    }
    if (strcmp(words[0], "traffic") == 0) {
        return _pc_set_traffic(p->level, words, count);
    }
    if (strcmp(words[0], "people") == 0) {
        return _pc_set_people(p->level, words, count);
    }
    if (strcmp(words[0], "events") == 0) {
        return _pc_set_events(p->level, words, count);
    }
    if (strcmp(words[0], "road") == 0) {
        return _pc_start_road(p, words, count, number);
    }
    if (strcmp(words[0], "sea") == 0) {
        return set_sea(p->level, count);
    }
    if (strcmp(words[0], "island") == 0 || strcmp(words[0], "area") == 0 ||
        strcmp(words[0], "path") == 0) {
        return _pc_start_shape(p, words, count, number);
    }
    if (strcmp(words[0], "prop") == 0) {
        return _pc_add_prop(p->level, words, count);
    }
    if (strcmp(words[0], "route") == 0) {
        return _pc_start_sea_route(p, words, count, number);
    }
    if (strcmp(words[0], "span") == 0) {
        return _pc_add_span(p->level, words, count);
    }
    if (strcmp(words[0], "split") == 0) {
        return _pc_add_split(p->level, words, count);
    }
    if (strcmp(words[0], "item") == 0) {
        return _pc_add_item(p->level, words, count);
    }
    return "expected: zone, building, parked, traffic, road, sea, island, "
           "area, path, prop, item, ramp, people, events, route, span "
           "or split";
}

bool pc_parse_level(PC_LEVEL *level, const char *text, char *error,
                    size_t error_size)
{
    _PC_PARSER p = {level, NULL, NULL, NULL, 0};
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
        number = p.open_line;
        problem = "unterminated road: no close or end";
    }
    if (problem == NULL && p.shape != NULL) {
        number = p.open_line;
        problem = "unterminated island, area or path";
    }
    if (problem == NULL && p.route != NULL) {
        number = p.open_line;
        problem = "unterminated route: no close";
    }
    if (problem != NULL) {
        snprintf(error, error_size, "line %d: %s", number, problem);
        return false;
    }
    return true;
}
