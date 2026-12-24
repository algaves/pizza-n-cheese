#ifndef PC_RENDER_H
#define PC_RENDER_H

struct ALLEGRO_BITMAP;
struct PC_WORLD;

/*
 * Draws the scene between two consecutive steps: alpha 0 is previous, 1 is
 * current.
 */
void pc_draw_world(const struct PC_WORLD *previous,
                   const struct PC_WORLD *current, float alpha,
                   struct ALLEGRO_BITMAP *car_image, int screen_width,
                   int screen_height);

#endif
