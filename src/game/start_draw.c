/*
 * The start window's picture: the pieces composed for the window's size, its
 * nameplate, and the words written each frame.
 */
#include <math.h>

#include "pc/bindings.h"
#include "pc/system.h"

#include "start_internal.h"
#include "ui_internal.h"

#define SIGN_TEXELS 112.0f /* to an em of fonts/sign_112 */
#define SIGN_DOTS 15.3f

static const PC_COLOR ivory = {0xFF, 0xF4, 0xDC, 255};
static const PC_COLOR on_lit = {0x5A, 0x12, 0x06, 255};
static const PC_COLOR on_cream = {0x34, 0x2A, 0x2E, 255};
static const PC_COLOR nameplate = {0xA8, 0x16, 0x0E, 255};

/* What the window has composed and lettered, for the size it had. */
void _pc_forget_start_picture(PC_START *start)
{
    int i;

    pc_destroy_texture(start->frame);
    pc_destroy_texture(start->title);
    start->frame = start->title = NULL;
    for (i = 0; i < 3; i++) {
        pc_destroy_font(start->fonts[i]);
        start->fonts[i] = NULL;
    }
    start->width = start->height = 0;
}

/* Again after the window's size, or the choice, changes. */
static void compose(PC_GRAPHICS *g, PC_START *start, int width, int height)
{
    static const PC_COLOR *const colors[3] = {&ivory, &on_lit, &on_cream};
    const _PC_DOTS d = _pc_get_dots(width, height);
    char rules[4096], path[1024];
    PC_IMAGE *dots = NULL, *large = NULL, *title;
    int i;

    _pc_forget_start_picture(start);
    start->width = width;
    start->height = height;
    start->framed_man = start->man;
    if (pc_get_asset_path(path, sizeof(path), "ui/pieces.txt") &&
        pc_read_text_file(path, rules, sizeof(rules))) {
        dots = _pc_compose_start(start, rules, width, height);
    }
    if (dots != NULL) {
        large = _pc_create_enlarged_image(dots, d.k);
    }
    start->frame = pc_create_texture(g, large);
    pc_destroy_image(large);
    pc_destroy_image(dots);
    if (pc_get_asset_path(path, sizeof(path), "fonts/sign_112")) {
        title = pc_create_text_image(path, nameplate, "CHOOSE YOUR COURIER",
                                     SIGN_DOTS * d.k / SIGN_TEXELS);
        start->title = pc_create_texture(g, title);
        pc_destroy_image(title);
    }
    if (pc_get_asset_path(path, sizeof(path),
                          d.k == 1 ? "fonts/tactical_16"
                                   : "fonts/tactical_25")) {
        for (i = 0; i < 3; i++) {
            start->fonts[i] = pc_load_font(g, path, *colors[i]);
        }
    }
}

/* (x, y): the capitals' middle, in dots; x their left end if not middle. */
static void write_text(PC_GRAPHICS *g, const PC_FONT *font, _PC_DOTS d,
                       float x, float y, bool middle, const char *text)
{
    float left, top;

    if (font == NULL) {
        return;
    }
    left = (d.left + x) * d.k -
           (middle ? pc_get_font_width(font, text) / 2.0f : 0.0f);
    top = (d.top + y) * d.k - pc_get_font_middle(font);
    pc_draw_font_text(g, font, (int)floorf(left + 0.5f),
                      (int)floorf(top + 0.5f), text);
}

static void copy_whole(PC_GRAPHICS *g, const PC_TEXTURE *texture, float left,
                       float top)
{
    if (texture != NULL) {
        pc_copy_texture_part(g, texture, 0.0f, 0.0f, 1.0f, 1.0f, left, top,
                             left + pc_get_texture_width(texture),
                             top + pc_get_texture_height(texture));
    }
}

void _pc_draw_start(PC_GRAPHICS *g, PC_DRIVE_SCENE *scene)
{
    PC_START *start = &scene->start;
    PC_FONT *const *f;
    int width, height, man;
    char left[4], right[4];
    _PC_DOTS d;

    pc_get_graphics_size(g, &width, &height);
    if (width != start->width || height != start->height ||
        start->man != start->framed_man) {
        compose(g, start, width, height);
    }
    f = start->fonts;
    d = _pc_get_dots(width, height);
    pc_set_graphics_view(g, NULL);
    copy_whole(g, start->frame, 0.0f, 0.0f);
    if (start->title != NULL) {
        copy_whole(g, start->title,
                   (d.left + 240) * d.k -
                       pc_get_texture_width(start->title) / 2.0f,
                   (d.top + 45) * d.k -
                       pc_get_texture_height(start->title) / 2.0f);
    }
    for (man = 0; man < 2; man++) {
        const bool lit = (man != 0) == start->man;

        write_text(g, f[lit ? 1 : 2], d, _PC_KEY_X(man) + 43,
                   lit ? 211.5f : 211.1f, true, man ? "MAN" : "WOMAN");
    }
    write_text(g, f[0], d, 127.5f, 270.8f, true,
               pc_get_key_name(PC_BIND_LEFT, left, sizeof(left)));
    write_text(g, f[0], d, 153.8f, 270.8f, true,
               pc_get_key_name(PC_BIND_RIGHT, right, sizeof(right)));
    write_text(g, f[0], d, 171.0f, 271.5f, false, "CHOOSE");
    write_text(g, f[0], d, 283.5f, 270.8f, true, "ENTER");
    write_text(g, f[0], d, 316.5f, 271.5f, false, "START");
}
