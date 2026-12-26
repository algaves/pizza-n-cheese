/* Draws into images with the CPU renderer: no window, no video. */
#include "check.h"
#include "pc/graphics.h"
#include "pc/image.h"
#include "pc/shape.h"
#include "pc/sprite.h"
#include "pc/texture.h"

#define QUARTER 1.57079632679f
#define CHECK_PIXEL(image, x, y, color) \
    check_pixel((image), (x), (y), (color), __LINE__)

static const PC_COLOR black = {0, 0, 0, 255};
static const PC_COLOR white = {255, 255, 255, 255};
static const PC_COLOR red = {255, 0, 0, 255};
static const PC_COLOR green = {0, 255, 0, 255};
static const PC_COLOR blue = {0, 0, 255, 255};

/* Blending rounds differently between SDL's paths. */
static void check_pixel(const PC_IMAGE *image, int x, int y, PC_COLOR want,
                        int line)
{
    const PC_COLOR got = pc_get_image_pixel(image, x, y);

    if (abs(got.r - want.r) > 2 || abs(got.g - want.g) > 2 ||
        abs(got.b - want.b) > 2 || abs(got.a - want.a) > 2) {
        printf("line %d: pixel %d,%d is %d %d %d %d, not %d %d %d %d\n", line,
               x, y, got.r, got.g, got.b, got.a, want.r, want.g, want.b,
               want.a);
        failures++;
    }
}

static void test_shapes(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const float x[3] = {10, 30, 10};
    const float y[3] = {10, 10, 30};
    const float reverse_x[3] = {10, 10, 30};
    const float reverse_y[3] = {10, 30, 10};
    const PC_COLOR half_red = {255, 0, 0, 128};
    const PC_COLOR mixed = {128, 0, 127, 255};
    PC_TRANSFORM view;
    int width = 0, height = 0, i;

    pc_get_graphics_size(g, &width, &height);
    CHECK(width == 64 && height == 64);

    pc_clear_graphics(g, blue);
    CHECK_PIXEL(target, 0, 0, blue);
    CHECK_PIXEL(target, 63, 63, blue);

    pc_draw_filled_polygon(g, x, y, 3, red);
    CHECK_PIXEL(target, 12, 12, red);
    CHECK_PIXEL(target, 28, 28, blue);
    pc_clear_graphics(g, black);
    pc_draw_filled_polygon(g, reverse_x, reverse_y, 3, green);
    CHECK_PIXEL(target, 12, 12, green);
    CHECK_PIXEL(target, 28, 28, black);

    /* Adjacent rectangles at fractional positions leave no seam. */
    pc_clear_graphics(g, black);
    for (i = 0; i < 5; i++) {
        pc_draw_filled_rectangle(g, 0.6f + i * 10.6f, 2.0f,
                                 0.6f + (i + 1) * 10.6f, 8.0f, white);
    }
    for (i = 1; i < 52; i++) {
        CHECK_PIXEL(target, i, 4, white);
    }

    pc_clear_graphics(g, black);
    pc_draw_filled_rectangle(g, 4, 4, 12, 8, red);
    CHECK_PIXEL(target, 4, 4, red);
    CHECK_PIXEL(target, 11, 7, red);
    CHECK_PIXEL(target, 12, 7, black);
    CHECK_PIXEL(target, 11, 8, black);
    pc_draw_line(g, 0, 20.5f, 64, 20.5f, green, 1.0f);
    CHECK_PIXEL(target, 32, 20, green);
    CHECK_PIXEL(target, 32, 19, black);
    CHECK_PIXEL(target, 32, 21, black);

    pc_clear_graphics(g, blue);
    pc_draw_filled_rectangle(g, 0, 0, 32, 32, half_red);
    CHECK_PIXEL(target, 16, 16, mixed);
    CHECK_PIXEL(target, 40, 40, blue);

    pc_identity_transform(&view);
    pc_scale_transform(&view, 2, 2);
    pc_translate_transform(&view, 20, 30);
    pc_set_graphics_view(g, &view);
    pc_clear_graphics(g, black);
    pc_draw_filled_rectangle(g, 0, 0, 5, 5, red);
    CHECK_PIXEL(target, 21, 31, red);
    CHECK_PIXEL(target, 29, 39, red);
    CHECK_PIXEL(target, 19, 31, black);
    CHECK_PIXEL(target, 31, 41, black);
    pc_set_graphics_view(g, NULL);
    pc_draw_filled_rectangle(g, 0, 0, 5, 5, green);
    CHECK_PIXEL(target, 2, 2, green);
}

/* Without indices, the vertices after the last whole triangle are left out. */
static void test_leftover_vertices(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_VERTEX vertices[5] = {
        {10, 10, 0, 0, {255, 0, 0, 255}}, {30, 10, 0, 0, {255, 0, 0, 255}},
        {10, 30, 0, 0, {255, 0, 0, 255}}, {60, 60, 0, 0, {255, 0, 0, 255}},
        {60, 40, 0, 0, {255, 0, 0, 255}},
    };

    pc_clear_graphics(g, black);
    pc_draw_geometry(g, NULL, vertices, 5, NULL, 0);
    CHECK_PIXEL(target, 12, 12, red);
    CHECK_PIXEL(target, 55, 50, black);
}

/* At any slope and offset, a line one pixel thick has no gaps. */
static void test_thin_lines(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    int i, x, y;

    for (i = 0; i < 40; i++) {
        const float start = 5.0f + 0.13f * i;
        int gaps = 0;

        pc_clear_graphics(g, black);
        pc_draw_line(g, -10, start, 74, start + i, white, 1.0f);
        for (x = 0; x < 64; x++) {
            int painted = 0;

            for (y = 0; y < 64; y++) {
                painted += pc_get_image_pixel(target, x, y).r == 255;
            }
            gaps += painted == 0;
        }
        CHECK(gaps == 0);
    }

    /* Triangles round to the nearest pixel. */
    pc_clear_graphics(g, black);
    pc_draw_filled_rectangle(g, 3.7f, 3.7f, 8.7f, 8.7f, white);
    CHECK_PIXEL(target, 3, 3, black);
    CHECK_PIXEL(target, 4, 4, white);
    CHECK_PIXEL(target, 8, 8, white);
}

/* Quadrants: red, green / blue, transparent. */
static void test_sprite(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_COLOR clear = {255, 255, 255, 0};
    PC_IMAGE *image = pc_create_image(16, 16);
    PC_TEXTURE *texture;
    PC_SPRITE sprite;
    int x, y;

    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            pc_put_image_pixel(image, x, y,
                               y < 8 ? (x < 8 ? red : green)
                                     : (x < 8 ? blue : clear));
        }
    }
    texture = pc_create_texture(g, image);
    CHECK(texture != NULL);
    if (texture == NULL) {
        pc_destroy_image(image);
        return;
    }
    CHECK(pc_get_texture_width(texture) == 16);
    CHECK(pc_get_texture_height(texture) == 16);
    pc_init_sprite(&sprite, texture, 32);
    CLOSE(sprite.height, 32, 1e-6);

    pc_clear_graphics(g, black);
    pc_draw_sprite(g, &sprite, 32, 32, 0.0f);
    CHECK_PIXEL(target, 24, 24, red);
    CHECK_PIXEL(target, 40, 24, green);
    CHECK_PIXEL(target, 24, 40, blue);
    CHECK_PIXEL(target, 40, 40, black); /* transparent texels */
    CHECK_PIXEL(target, 12, 12, black);

    /* A quarter turn, clockwise on screen. */
    pc_clear_graphics(g, black);
    pc_draw_sprite(g, &sprite, 32, 32, QUARTER);
    CHECK_PIXEL(target, 40, 24, red);
    CHECK_PIXEL(target, 40, 40, green);
    CHECK_PIXEL(target, 24, 24, blue);
    CHECK_PIXEL(target, 24, 40, black);

    pc_clear_graphics(g, black);
    pc_draw_sprite(g, &sprite, 32, 32, 2 * QUARTER);
    CHECK_PIXEL(target, 40, 40, red);
    CHECK_PIXEL(target, 24, 40, green);

    /*
     * The same quarter turn, split along the other diagonal: SDL's software
     * renderer would take these two triangles for an unrotated rectangle.
     */
    {
        const PC_VERTEX quad[4] = {
            {48, 16, 0, 0, {255, 255, 255, 255}},
            {48, 48, 1, 0, {255, 255, 255, 255}},
            {16, 48, 1, 1, {255, 255, 255, 255}},
            {16, 16, 0, 1, {255, 255, 255, 255}},
        };
        const int indices[6] = {1, 2, 3, 1, 3, 0};

        pc_clear_graphics(g, black);
        pc_draw_geometry(g, texture, quad, 4, indices, 6);
        CHECK_PIXEL(target, 40, 24, red);
        CHECK_PIXEL(target, 40, 40, green);
        CHECK_PIXEL(target, 24, 24, blue);
        CHECK_PIXEL(target, 24, 40, black);
    }

    pc_destroy_texture(texture);

    /* Half transparent texels blend. */
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            const PC_COLOR half_red = {255, 0, 0, 128};

            pc_put_image_pixel(image, x, y, half_red);
        }
    }
    texture = pc_create_texture(g, image);
    CHECK(texture != NULL);
    if (texture != NULL) {
        const PC_COLOR mixed = {128, 0, 127, 255};

        sprite.texture = texture;
        pc_clear_graphics(g, blue);
        pc_draw_sprite(g, &sprite, 32, 32, 0.0f);
        CHECK_PIXEL(target, 32, 30, mixed);
        pc_destroy_texture(texture);
    }
    pc_destroy_image(image);
}

/* A cell of four quadrants, as in test_sprite, beside a plain green one. */
static void test_upright(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_COLOR clear = {255, 255, 255, 0};
    PC_IMAGE *image = pc_create_image(32, 16);
    PC_TEXTURE *texture;
    PC_TRANSFORM view;
    int x, y, wide = 0;

    for (y = 0; y < 16; y++) {
        for (x = 0; x < 32; x++) {
            pc_put_image_pixel(image, x, y,
                               x >= 16 ? green
                               : y < 8 ? (x < 8 ? red : white)
                                       : (x < 8 ? blue : clear));
        }
    }
    texture = pc_create_texture(g, image);
    CHECK(texture != NULL);
    pc_destroy_image(image);
    if (texture == NULL) {
        return;
    }

    /* 10 units at (5, 0): 20 pixels at (32, 42), and it does not turn. */
    pc_identity_transform(&view);
    pc_rotate_transform(&view, QUARTER);
    pc_scale_transform(&view, 2, 2);
    pc_translate_transform(&view, 32, 32);
    pc_set_graphics_view(g, &view);
    pc_clear_graphics(g, black);
    pc_draw_upright_part(g, texture, 5, 0, 10, 0, 0, 0.5f, 1);
    CHECK_PIXEL(target, 24, 34, red);
    CHECK_PIXEL(target, 39, 34, white);
    CHECK_PIXEL(target, 24, 49, blue);
    CHECK_PIXEL(target, 39, 49, black); /* transparent texels */
    CHECK_PIXEL(target, 20, 42, black);
    CHECK_PIXEL(target, 43, 36, black);
    CHECK_PIXEL(target, 27, 30, black);
    CHECK_PIXEL(target, 27, 53, black);
    /* The view is still there. */
    pc_draw_filled_rectangle(g, 14, -1, 16, 1, green);
    CHECK_PIXEL(target, 32, 62, green);
    pc_set_graphics_view(g, NULL);

    /* Cut by the edge, the rest is where it was; outside, nothing. */
    pc_clear_graphics(g, black);
    pc_draw_upright_part(g, texture, 0, 32, 20, 0, 0, 0.5f, 1);
    CHECK_PIXEL(target, 4, 26, white);
    CHECK_PIXEL(target, 4, 38, black);
    CHECK_PIXEL(target, 11, 26, black);
    pc_draw_upright_part(g, texture, 64, 32, 20, 0, 0, 0.5f, 1);
    CHECK_PIXEL(target, 60, 26, red);
    CHECK_PIXEL(target, 60, 38, blue);
    pc_draw_upright_part(g, texture, 80, 32, 20, 0, 0, 0.5f, 1);
    CHECK_PIXEL(target, 63, 20, black);

    /* Never the size of its cell. */
    pc_clear_graphics(g, black);
    pc_draw_upright_part(g, texture, 32, 32, 16, 0.5f, 0, 1, 1);
    for (x = 0; x < 64; x++) {
        wide += pc_get_image_pixel(target, x, 32).g > 200;
    }
    CHECK(wide == 17);
    pc_destroy_texture(texture);
}

/* Written as they are, alpha and all: no blending. */
static void test_opaque(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_COLOR clear_red = {255, 0, 0, 0};
    const PC_VERTEX quad[4] = {
        {8, 8, 0, 0, {255, 255, 255, 255}},
        {40, 8, 1, 0, {255, 255, 255, 255}},
        {40, 40, 1, 1, {255, 255, 255, 255}},
        {8, 40, 0, 1, {255, 255, 255, 255}},
    };
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    PC_IMAGE *image = pc_create_image(16, 16);
    PC_TEXTURE *texture;
    uint8_t *pixels;
    int pitch = 0, x, y;

    pixels = pc_get_image_pixels(image, &pitch);
    CHECK(pitch >= 16 * 4);
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            pixels[y * pitch + 4 * x] = 255; /* red, alpha 0 */
        }
    }
    CHECK_PIXEL(image, 15, 15, clear_red);
    texture = pc_create_opaque_texture(g, image);
    CHECK(texture != NULL);
    if (texture != NULL) {
        pc_clear_graphics(g, blue);
        pc_draw_geometry(g, texture, quad, 4, indices, 6);
        CHECK_PIXEL(target, 20, 30, clear_red);
        CHECK_PIXEL(target, 30, 20, clear_red);
        CHECK_PIXEL(target, 4, 4, blue);
        pc_destroy_texture(texture);
    }
    pc_destroy_image(image);
}

/* White text in a black picture: in window pixels, whatever the view. */
static void test_text(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_COLOR black = {0, 0, 0, 255}, white = {255, 255, 255, 255};
    PC_TRANSFORM view;
    int x, y, lit = 0, outside = 0;

    pc_identity_transform(&view);
    pc_translate_transform(&view, 40.0f, 40.0f);
    pc_set_graphics_view(g, &view);
    pc_clear_graphics(g, black);
    pc_draw_debug_text(g, 2, 2, 2, "8", white);
    pc_set_graphics_view(g, NULL);
    for (y = 0; y < 64; y++) {
        for (x = 0; x < 64; x++) {
            if (pc_get_image_pixel(target, x, y).r > 128) {
                lit++;
                outside += x < 2 || x >= 18 || y < 2 || y >= 18;
            }
        }
    }
    CHECK(lit > 20 && outside == 0);
}

static void test_reduced(void)
{
    const PC_COLOR hidden = {0, 255, 0, 0};
    const PC_COLOR quarter_red = {255, 0, 0, 64};
    const PC_COLOR clear_red = {255, 0, 0, 0};
    const PC_COLOR nothing = {0, 0, 0, 0};
    PC_IMAGE *image = pc_create_image(8, 4);
    PC_IMAGE *small;

    pc_put_image_pixel(image, 0, 0, red);
    pc_put_image_pixel(image, 1, 0, hidden);
    small = pc_create_reduced_image(image, 4);
    CHECK(small != NULL);
    CHECK(pc_get_image_width(small) == 4 && pc_get_image_height(small) == 2);
    CHECK_PIXEL(small, 0, 0, quarter_red);
    CHECK_PIXEL(small, 1, 1, clear_red); /* next to it */
    CHECK_PIXEL(small, 3, 0, nothing);
    pc_destroy_image(small);

    small = pc_create_reduced_image(image, 5);
    CHECK(pc_get_image_width(small) == 8);
    CHECK_PIXEL(small, 0, 0, red);
    CHECK_PIXEL(small, 1, 0, clear_red); /* was a hidden green */
    pc_destroy_image(small);
    pc_destroy_image(image);
}

/* A picture at an exact size, and a part of one copied to the window. */
static void test_copy(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_COLOR black = {0, 0, 0, 255};
    PC_IMAGE *image = pc_create_image(8, 4);
    PC_IMAGE *small;
    PC_TEXTURE *texture;
    PC_TRANSFORM view;
    int x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 4; x++) {
            pc_put_image_pixel(image, x, y, red);
        }
    }
    small = pc_create_resized_image(image, 3, 3);
    CHECK(small != NULL && pc_get_image_width(small) == 3 &&
          pc_get_image_height(small) == 3);
    CHECK_PIXEL(small, 0, 1, red);
    CHECK(pc_get_image_pixel(small, 2, 1).a == 0);
    pc_destroy_image(small);

    texture = pc_create_texture(g, image);
    pc_identity_transform(&view);
    pc_translate_transform(&view, 40.0f, 40.0f);
    pc_set_graphics_view(g, &view);
    pc_clear_graphics(g, black);
    /* The red half, its edges rounded to whole pixels. */
    pc_copy_texture_part(g, texture, 0.0f, 0.0f, 0.5f, 1.0f, 9.6f, 10.4f,
                         14.4f, 13.6f);
    pc_set_graphics_view(g, NULL);
    CHECK_PIXEL(target, 10, 10, red);
    CHECK_PIXEL(target, 13, 13, red);
    CHECK_PIXEL(target, 9, 10, black);
    CHECK_PIXEL(target, 14, 13, black);
    CHECK_PIXEL(target, 10, 14, black);
    pc_destroy_texture(texture);
    pc_destroy_image(image);
}

static void test_png(void)
{
    const char *path = "test_draw.png"; /* in CTest's working directory */
    const PC_COLOR color = {10, 20, 30, 40};
    PC_IMAGE *image = pc_create_image(3, 2);
    PC_IMAGE *loaded;

    pc_put_image_pixel(image, 2, 1, color);
    CHECK(pc_save_image(image, path));
    loaded = pc_load_image(path);
    CHECK(loaded != NULL);
    if (loaded != NULL) {
        const PC_COLOR got = pc_get_image_pixel(loaded, 2, 1);

        CHECK(pc_get_image_width(loaded) == 3);
        CHECK(pc_get_image_height(loaded) == 2);
        CHECK(got.r == 10 && got.g == 20 && got.b == 30 && got.a == 40);
        CHECK(pc_get_image_pixel(loaded, 3, 1).a == 0);
    }
    pc_destroy_image(loaded);
    pc_destroy_image(image);
    remove(path);
    CHECK(pc_load_image(path) == NULL);
}

int main(void)
{
    PC_IMAGE *target = pc_create_image(64, 64);
    PC_GRAPHICS *g = pc_create_image_graphics(target);
    PC_IMAGE *shot;

    CHECK(g != NULL);
    if (g != NULL) {
        test_shapes(g, target);
        test_leftover_vertices(g, target);
        test_thin_lines(g, target);
        test_sprite(g, target);
        test_upright(g, target);
        test_opaque(g, target);
        test_text(g, target);
        test_copy(g, target);
        pc_clear_graphics(g, red);
        pc_present_graphics(g);
        shot = pc_read_graphics(g);
        CHECK(shot != NULL);
        if (shot != NULL) {
            CHECK_PIXEL(shot, 5, 5, red);
            pc_destroy_image(shot);
        }
        pc_destroy_graphics(g);
    }
    pc_destroy_image(target);
    test_reduced();
    test_png();

    return report();
}
