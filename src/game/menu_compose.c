/*
 * Composes a window of the menu by docs/plans/interface.md, "The order of
 * drawing": the pieces in dots, enlarged by repeating pixels, and then the
 * words and the logo at the window's size.
 */
#include <stdio.h>

#include "menu_internal.h"

static bool is_words(const char *line)
{
    return strncmp(line, "text ", 5) == 0 || strncmp(line, "sign ", 5) == 0 ||
           strncmp(line, "stamped ", 8) == 0 || strncmp(line, "logo ", 5) == 0 ||
           strncmp(line, "mark ", 5) == 0;
}

/* One pass over lines: the pieces, or else the words. */
static void run(_PC_COMPOSING *c, const char *lines, bool words)
{
    const char *next;

    for (; *lines != '\0'; lines = next) {
        const char *end = strchr(lines, '\n');
        char line[128];
        const size_t length = end != NULL ? (size_t)(end - lines)
                                          : strlen(lines);

        next = lines + length + (end != NULL);
        snprintf(line, sizeof(line), "%.*s", (int)length, lines);
        if (is_words(line) != words) {
            continue;
        }
        if (words) {
            _pc_put_words(c->menu, c->out, c->d, line);
        } else {
            _pc_put_pieces(c, line);
        }
    }
}

/* One window over what c->out has: false without memory. */
static bool put_layer(_PC_COMPOSING *c, const PC_DRIVE_SCENE *scene,
                      PC_MENU_WINDOW window)
{
    static const _PC_PIECE_RULE plain;
    static _PC_LINES lines; /* too large for the stack */
    PC_IMAGE *large;

    lines.length = 0;
    lines.text[0] = '\0';
    _pc_write_menu(&lines, scene, window);
    c->dots = pc_create_image(
        (pc_get_image_width(c->out) + c->d.k - 1) / c->d.k,
        (pc_get_image_height(c->out) + c->d.k - 1) / c->d.k);
    if (c->dots == NULL) {
        return false;
    }
    run(c, _pc_menu_layouts[window], false);
    run(c, lines.text, false);
    large = _pc_create_enlarged_image(c->dots, c->d.k);
    pc_destroy_image(c->dots);
    if (large == NULL) {
        return false;
    }
    _pc_blend_piece(c->out, large, &plain, 0, 0, 0, 0);
    pc_destroy_image(large);
    run(c, _pc_menu_layouts[window], true);
    run(c, lines.text, true);
    return true;
}

PC_IMAGE *_pc_compose_menu(PC_DRIVE_SCENE *scene, int width, int height)
{
    const PC_MENU_WINDOW window = scene->menu.window;
    static _PC_COMPOSING c;
    char path[1024];

    c.menu = &scene->menu;
    c.d = _pc_get_dots(width, height);
    if (!pc_get_asset_path(path, sizeof(path), "ui/pieces.txt") ||
        !pc_read_text_file(path, c.rules, sizeof(c.rules))) {
        return NULL;
    }
    c.out = pc_create_image(width, height);
    if (c.out != NULL &&
        ((window == PC_MENU_QUIT && !put_layer(&c, scene, PC_MENU_MAIN)) ||
         !put_layer(&c, scene, window))) {
        pc_destroy_image(c.out);
        c.out = NULL;
    }
    return c.out;
}
