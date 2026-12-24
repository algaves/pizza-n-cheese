/* A texture drawn centred and rotated. */
#ifndef PC_SPRITE_H
#define PC_SPRITE_H

struct PC_GRAPHICS;
struct PC_TEXTURE;

typedef struct PC_SPRITE {
    const struct PC_TEXTURE *texture;
    float width, height; /* view units */
} PC_SPRITE;

/* Sizes the sprite to width, keeping the texture's proportions. */
void pc_init_sprite(PC_SPRITE *sprite, const struct PC_TEXTURE *texture,
                    float width);
/* angle is in radians, as in pc_rotate_transform. */
void pc_draw_sprite(struct PC_GRAPHICS *g, const PC_SPRITE *sprite, float x,
                    float y, float angle);

#endif
