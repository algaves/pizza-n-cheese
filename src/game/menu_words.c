/* The menu's words, signs, logo and signature, at the window's own size. */
#include <math.h>
#include <stdio.h>

#include "menu_internal.h"

#define SIGN_TEXELS 112.0f /* to an em of fonts/sign_112 */

/* Over target, its middle at (x, y) pixels; or its left or right end. */
static void put(PC_IMAGE *target, const PC_IMAGE *image, float x, float y,
                char align)
{
    static const _PC_PIECE_RULE plain;
    float left;

    if (image == NULL) {
        return;
    }
    left = x - (align == 'm'   ? pc_get_image_width(image) / 2.0f
                : align == 'r' ? (float)pc_get_image_width(image)
                               : 0.0f);
    _pc_blend_piece(
        target, image, &plain, (int)floorf(left + 0.5f),
        (int)floorf(y - pc_get_image_height(image) / 2.0f + 0.5f), 0, 0);
}

/* The font in that colour, loaded once: its atlas is large to decode. */
static const PC_LETTERS *get_letters(PC_MENU *menu, const char *font,
                                     PC_COLOR color)
{
    char path[1024];
    int i;

    for (i = 0; i < PC_MENU_LETTERS && menu->letters[i].letters; i++) {
        if (strcmp(menu->letters[i].font, font) == 0 &&
            memcmp(&menu->letters[i].color, &color, sizeof(color)) == 0) {
            return menu->letters[i].letters;
        }
    }
    if (i == PC_MENU_LETTERS) { /* another size's: start again */
        while (i > 0) {
            pc_destroy_letters(menu->letters[--i].letters);
            menu->letters[i].letters = NULL;
        }
    }
    if (!pc_get_asset_path(path, sizeof(path), font)) {
        return NULL;
    }
    menu->letters[i].font = font; /* a literal */
    menu->letters[i].color = color;
    menu->letters[i].letters = pc_load_letters(path, color);
    return menu->letters[i].letters;
}

static void put_text(PC_MENU *menu, PC_IMAGE *target, const char *font,
                     PC_COLOR color, float scale, float x, float y,
                     char align, const char *text)
{
    PC_IMAGE *image = pc_create_letters_image(
        get_letters(menu, font, color), text, scale);

    put(target, image, x, y, align);
    pc_destroy_image(image);
}

/* Reduced once for the window's size: the picture is large. */
static void put_picture(PC_IMAGE **kept, const char *file, PC_IMAGE *target,
                        float x, float y, int width, int height)
{
    char path[1024];

    if ((*kept == NULL || pc_get_image_width(*kept) != width) &&
        pc_get_asset_path(path, sizeof(path), file)) {
        PC_IMAGE *full = pc_load_image(path);

        pc_destroy_image(*kept);
        *kept = full != NULL
                         ? pc_create_resized_image(full, width, height)
                         : NULL;
        pc_destroy_image(full);
    }
    put(target, *kept, x, y + height / 2.0f, 'l');
}

void _pc_put_words(PC_MENU *menu, PC_IMAGE *target, _PC_DOTS d,
                   const char *line)
{
    static const PC_COLOR up = {96, 96, 98, 255}, down = {236, 236, 234, 255},
                          in = {30, 28, 32, 255};
    const char *const serif = "fonts/sign_112";
    float x, y, size = 0.0f, width, height;
    unsigned r = 0, g = 0, b = 0;
    char align = 'm';
    PC_COLOR color;
    int at = -1;

    if (sscanf(line, "logo %f %f %f %f", &x, &y, &width, &height) == 4) {
        put_picture(&menu->logo, "ui/logo.png", target, (d.left + x) * d.k,
                    (d.top + y) * d.k, (int)lroundf(width * d.k),
                    (int)lroundf(height * d.k));
        return;
    }
    if (sscanf(line, "mark %f %f %f %f", &x, &y, &width, &height) == 4) {
        put_picture(&menu->mark, "ui/algaves.png", target, (d.left + x) * d.k,
                    (d.top + y) * d.k, (int)lroundf(width * d.k),
                    (int)lroundf(height * d.k));
        return;
    }
    if (sscanf(line, "stamped %f %f %c %f %n", &x, &y, &align, &size, &at) ==
        4) {
        const float scale = size * d.k / SIGN_TEXELS;
        const float left = (d.left + x) * d.k, middle = (d.top + y) * d.k;

        if (at < 0) {
            return;
        }
        put_text(menu, target, serif, up, scale, left, middle - 1.0f, align,
                 line + at);
        put_text(menu, target, serif, down, scale, left, middle + 1.0f, align,
                 line + at);
        put_text(menu, target, serif, in, scale, left, middle, align, line + at);
        return;
    }
    if (sscanf(line, "sign %f %f %c %f #%2x%2x%2x %n", &x, &y, &align, &size,
               &r, &g, &b, &at) != 7 &&
        sscanf(line, "text %f %f %c #%2x%2x%2x %n", &x, &y, &align, &r, &g, &b,
               &at) != 6) {
        return;
    }
    if (at < 0) {
        return;
    }
    color = (PC_COLOR){(uint8_t)r, (uint8_t)g, (uint8_t)b, 255};
    put_text(menu, target,
             size > 0.0f ? serif
             : d.k == 1  ? "fonts/tactical_16"
                         : "fonts/tactical_25",
             color, size > 0.0f ? size * d.k / SIGN_TEXELS : 1.0f,
             (d.left + x) * d.k, (d.top + y) * d.k, align, line + at);
}
