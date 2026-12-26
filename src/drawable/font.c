/* Bitmap fonts: each glyph is a rectangle copied from one texture. */
#include "pc/font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc/graphics.h"
#include "pc/image.h"
#include "pc/system.h"
#include "pc/texture.h"

#define FIRST 32 /* the printable ASCII */
#define COUNT 95

struct PC_FONT {
    PC_TEXTURE *texture;
    struct {
        int x, y, width, height;
    } glyphs[COUNT];
};

static bool read_glyphs(PC_FONT *font, const char *name)
{
    char path[1024], text[4096];
    const char *line;
    int code, x, y, width, height, found = 0;

    if (snprintf(path, sizeof(path), "%s.txt", name) >= (int)sizeof(path) ||
        !pc_read_text_file(path, text, sizeof(text))) {
        return false;
    }
    for (line = text; line != NULL; line = strchr(line, '\n')) {
        line += *line == '\n';
        if (sscanf(line, "%d %d %d %d %d", &code, &x, &y, &width, &height) ==
                5 &&
            code >= FIRST && code < FIRST + COUNT) {
            font->glyphs[code - FIRST].x = x;
            font->glyphs[code - FIRST].y = y;
            font->glyphs[code - FIRST].width = width;
            font->glyphs[code - FIRST].height = height;
            found++;
        }
    }

    return found == COUNT;
}

static void tint(PC_IMAGE *image, PC_COLOR color)
{
    int x, y, pitch;
    uint8_t *pixels = pc_get_image_pixels(image, &pitch);

    for (y = 0; y < pc_get_image_height(image); y++) {
        for (x = 0; x < pc_get_image_width(image); x++) {
            uint8_t *p = pixels + (size_t)y * pitch + 4 * (size_t)x;

            p[0] = (uint8_t)(p[0] * color.r / 255);
            p[1] = (uint8_t)(p[1] * color.g / 255);
            p[2] = (uint8_t)(p[2] * color.b / 255);
            p[3] = (uint8_t)(p[3] * color.a / 255);
        }
    }
}

PC_FONT *pc_load_font(PC_GRAPHICS *g, const char *name, PC_COLOR color)
{
    PC_FONT *font = calloc(1, sizeof(*font));
    PC_IMAGE *image = NULL;
    char path[1024];

    if (font != NULL && read_glyphs(font, name) &&
        snprintf(path, sizeof(path), "%s.png", name) < (int)sizeof(path)) {
        image = pc_load_image(path);
    }
    if (image != NULL) {
        tint(image, color);
        font->texture = pc_create_texture(g, image);
        pc_destroy_image(image);
    }
    if (font != NULL && font->texture == NULL) {
        free(font);
        return NULL;
    }

    return font;
}

void pc_destroy_font(PC_FONT *font)
{
    if (font != NULL) {
        pc_destroy_texture(font->texture);
        free(font);
    }
}

void pc_draw_font_text(PC_GRAPHICS *g, const PC_FONT *font, int x, int y,
                       const char *text)
{
    const float w = (float)pc_get_texture_width(font->texture);
    const float h = (float)pc_get_texture_height(font->texture);
    const int digit = font->glyphs['0' - FIRST].width;

    for (; *text != '\0'; text++) {
        const int code = (unsigned char)*text - FIRST;
        int advance, left;

        if (code < 0 || code >= COUNT) {
            continue;
        }
        advance = *text >= '0' && *text <= '9' ? digit
                                               : font->glyphs[code].width;
        left = x + (advance - font->glyphs[code].width) / 2;
        pc_copy_texture_part(
            g, font->texture, font->glyphs[code].x / w,
            font->glyphs[code].y / h,
            (font->glyphs[code].x + font->glyphs[code].width) / w,
            (font->glyphs[code].y + font->glyphs[code].height) / h,
            (float)left, (float)y, (float)(left + font->glyphs[code].width),
            (float)(y + font->glyphs[code].height));
        x += advance;
    }
}
