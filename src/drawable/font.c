/* Bitmap fonts: each glyph is a rectangle copied from one texture. */
#include "pc/font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc/graphics.h"
#include "pc/image.h"
#include "pc/system.h"

#include "font_internal.h"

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
            code >= _PC_FIRST_GLYPH && code < _PC_FIRST_GLYPH + _PC_GLYPHS) {
            font->glyphs[code - _PC_FIRST_GLYPH].x = x;
            font->glyphs[code - _PC_FIRST_GLYPH].y = y;
            font->glyphs[code - _PC_FIRST_GLYPH].width = width;
            font->glyphs[code - _PC_FIRST_GLYPH].height = height;
            found++;
        }
    }

    return found == _PC_GLYPHS;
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

static void find_ink(const PC_FONT *font, const PC_IMAGE *image, int *top,
                     int *bottom)
{
    const int h = 'H' - _PC_FIRST_GLYPH;
    int x, y;

    *top = font->glyphs[h].height;
    *bottom = 0;
    for (y = 0; y < font->glyphs[h].height; y++) {
        for (x = 0; x < font->glyphs[h].width; x++) {
            if (pc_get_image_pixel(image, font->glyphs[h].x + x,
                                   font->glyphs[h].y + y).a > 127) {
                *top = y < *top ? y : *top;
                *bottom = y + 1;
            }
        }
    }
}

PC_IMAGE *_pc_load_glyphs(PC_FONT *font, const char *name, PC_COLOR color,
                          int *top, int *bottom)
{
    PC_IMAGE *image = NULL;
    char path[1024];

    if (read_glyphs(font, name) &&
        snprintf(path, sizeof(path), "%s.png", name) < (int)sizeof(path)) {
        image = pc_load_image(path);
    }
    if (image != NULL) {
        tint(image, color);
        find_ink(font, image, top, bottom);
    }

    return image;
}

PC_FONT *pc_load_font(PC_GRAPHICS *g, const char *name, PC_COLOR color)
{
    PC_FONT *font = calloc(1, sizeof(*font));
    PC_IMAGE *image = NULL;
    int top, bottom;

    if (font != NULL) {
        image = _pc_load_glyphs(font, name, color, &top, &bottom);
    }
    if (image != NULL) {
        font->middle = (top + bottom) / 2.0f;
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
    pc_draw_scaled_font_text(g, font, (float)x, (float)y, 1.0f, text);
}

void pc_draw_scaled_font_text(PC_GRAPHICS *g, const PC_FONT *font, float x,
                              float y, float scale, const char *text)
{
    const float w = (float)pc_get_texture_width(font->texture);
    const float h = (float)pc_get_texture_height(font->texture);
    const int digit = font->glyphs['0' - _PC_FIRST_GLYPH].width;

    for (; *text != '\0'; text++) {
        const int code = (unsigned char)*text - _PC_FIRST_GLYPH;
        int advance;
        float left;

        if (code < 0 || code >= _PC_GLYPHS) {
            continue;
        }
        advance = *text >= '0' && *text <= '9' ? digit
                                               : font->glyphs[code].width;
        left = x + (float)((advance - font->glyphs[code].width) / 2) * scale;
        pc_copy_texture_part(
            g, font->texture, font->glyphs[code].x / w,
            font->glyphs[code].y / h,
            (font->glyphs[code].x + font->glyphs[code].width) / w,
            (font->glyphs[code].y + font->glyphs[code].height) / h,
            left, y, left + (float)font->glyphs[code].width * scale,
            y + (float)font->glyphs[code].height * scale);
        x += (float)advance * scale;
    }
}

float pc_get_font_middle(const PC_FONT *font)
{
    return font->middle;
}
