/*
 * The driver's door of each delivery vehicle, open: a small overlay over the
 * body, mirrored for the passenger's. DESIGN.md, "Door overlays". Closed,
 * nothing is drawn, and the body has it.
 */
#include <math.h>
#include <string.h>

#include "drive_scene_internal.h"

#define SIDE 12.0f   /* world pixels of a cell, */
#define SHADOW_SIDE 40.0f /* and of the shadow's: 80 texels at 2 a pixel */
#define HEADINGS 32
#define COLUMNS 16   /* four headings of four openings */
#define ROWS 8
#define SHADOW_COLUMNS 8
#define SHADOW_ROWS 4

/* Each cell's middle in vehicle axes, and the zone whose damage it shows. */
typedef struct DOOR {
    float x, y;
    PC_DAMAGE_ZONE zone;
} DOOR;

static const DOOR doors[PC_FLEET_KINDS] = {
    [PC_FLEET_DELIVERY_A] = {5.0f, -11.5f, PC_ZONE_LEFT},
    [PC_FLEET_DELIVERY_B] = {-1.0f, -10.5f, PC_ZONE_LEFT},
    [PC_FLEET_DELIVERY_C] = {9.0f, -10.5f, PC_ZONE_FRONT},
    [PC_FLEET_DELIVERY_D] = {0.0f, -10.5f, PC_ZONE_LEFT}};

/*
 * The cell of the texture that a vehicle at pose shows, columns by rows, for
 * the passenger's door from the mirrored heading and upside down.
 */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *texture, int kind,
                      int side, const PC_POSE *pose, int cell, int columns,
                      int rows, float length, float alpha)
{
    const float angle = pose->angle * 3.14159265358979323846f / 180.0f;
    const float c = cosf(angle), s = sinf(angle);
    const float x = doors[kind].x;
    const float y = side == 0 ? doors[kind].y : -doors[kind].y;
    const float inset_u = 0.5f / (float)pc_get_texture_width(texture);
    const float inset_v = 0.5f / (float)pc_get_texture_height(texture);
    const float u0 = (float)(cell % columns) / (float)columns + inset_u;
    const float u1 = (float)(cell % columns + 1) / (float)columns - inset_u;
    float v0 = (float)(cell / columns) / (float)rows + inset_v;
    float v1 = (float)(cell / columns + 1) / (float)rows - inset_v;
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    PC_VERTEX quad[4];
    int i;

    if (side != 0) {
        const float other = v0;

        v0 = v1;
        v1 = other;
    }
    for (i = 0; i < 4; i++) {
        const bool right = i == 1 || i == 2, below = i >= 2;
        const float dx = x + (right ? length : -length) / 2.0f;
        const float dy = y + (below ? length : -length) / 2.0f;

        quad[i] = (PC_VERTEX){pose->position[0] + c * dx - s * dy,
                              pose->position[1] + s * dx + c * dy,
                              right ? u1 : u0, below ? v1 : v0,
                              {255, 255, 255, (uint8_t)(alpha * 255.0f)}};
    }
    pc_draw_geometry(g, texture, quad, 4, indices, 6);
}

/* 0 to 31, the passenger's from the mirrored one. */
static int get_heading(float angle, int side)
{
    const int h = (((int)lroundf(angle * HEADINGS / 360.0f) % HEADINGS) +
                   HEADINGS) % HEADINGS;

    return side == 0 ? h : (8 - h + HEADINGS) % HEADINGS;
}

/* The player's kind if its door is open and can be drawn, else -1. */
static int get_open_door(const PC_DRIVE_SCENE *scene)
{
    const PC_WORLD *w = &scene->world;
    const PC_PLAYER *p = &w->players[0];
    const int kind = p->car_damage.kind;

    return pc_is_on_foot(w) && p->walker.door > 0 &&
                   scene->doors[kind].levels[PC_INTACT][0] != NULL
               ? kind
               : -1;
}

void _pc_draw_door(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   const PC_POSE *pose, float zoom)
{
    const PC_PLAYER *p = &scene->world.players[0];
    const PC_WALKER *walker = &p->walker;
    const PC_DAMAGE *damage = &p->car_damage;
    const int kind = get_open_door(scene);
    const PC_VEHICLE_ART *art;
    PC_DAMAGE_LOOK look = PC_INTACT;
    int i, h, level = 0;

    if (kind < 0) {
        return;
    }
    art = &scene->doors[kind];
    if (strcmp(pc_get_graphics_name(g), "software") == 0) {
        for (i = 0; i < PC_DAMAGE_ZONES; i++) { /* as the body: the worst */
            const PC_DAMAGE_LOOK of =
                pc_get_zone_look(damage, (PC_DAMAGE_ZONE)i);

            look = of > look ? of : look;
        }
    } else {
        PC_DAMAGE_ZONE zone = doors[kind].zone;

        if (zone == PC_ZONE_LEFT && walker->side != 0) {
            zone = PC_ZONE_RIGHT;
        }
        look = pc_get_zone_look(damage, zone);
    }
    while (look > PC_INTACT && art->levels[look][0] == NULL) {
        look--;
    }
    /* The smallest copy with no fewer texels than screen pixels. */
    while (level + 1 < PC_CAR_LEVELS &&
           (float)pc_get_texture_width(art->levels[look][level + 1]) /
                   COLUMNS >= SIDE * zoom) {
        level++;
    }
    h = get_heading(pose->angle, walker->side);
    draw_cell(g, art->levels[look][level], kind, walker->side, pose,
              h / 4 * COLUMNS + h % 4 * 4 + walker->door - 1, COLUMNS, ROWS,
              SIDE, 1.0f);
}

void _pc_draw_door_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          const PC_POSE *pose)
{
    const PC_WALKER *walker = &scene->world.players[0].walker;
    const int kind = get_open_door(scene);

    if (kind < 0 || scene->doors[kind].shadow == NULL) {
        return;
    }
    draw_cell(g, scene->doors[kind].shadow, kind, walker->side, pose,
              get_heading(pose->angle, walker->side), SHADOW_COLUMNS,
              SHADOW_ROWS, SHADOW_SIDE, (float)walker->door / 4.0f);
}
