/*
 * Where the trees and the lamps go: where the level says, or else by rules from
 * the roads and the zones. All that varies comes from the position, so other
 * places do not change it.
 */
#include <math.h>

#include "place_internal.h"

/* Pixels. */
#define SLOT 80.0f      /* along a road: a lamp, a tree, a lamp... */
#define LAMP_OUT 5.0f   /* from the road's edge to the foot */
#define TREE_OUT 13.0f
#define SQUARE_OUT 14.0f /* from a square's edge */
#define SQUARE_SLOT 64.0f
#define GRASS_CELL 22.0f /* fine: trees keep their own room */
#define GRASS_STRAY 8.0f /* from the middle of its cell */
#define GRASS_BARE 0.6f  /* the share of cells without a tree */

/* 0 to 1, by the pixel. salt gives independent ones. */
static float get_random(float x, float y, float salt)
{
    return pc_get_noise(floorf(x) + salt * 5003.0f, floorf(y));
}

static uint8_t choose_shape(float x, float y)
{
    return (uint8_t)fminf(get_random(x, y, 1.0f) * PC_TREE_SHAPES,
                          PC_TREE_SHAPES - 1.0f);
}

static void add(PC_WORLD *w, _PC_SITE *site, PC_PROP_KIND kind, float x,
                float y, float angle)
{
    PC_PROP prop = {{x, y}, angle, (uint8_t)kind, 0};

    if (pc_is_tree(kind)) {
        prop.angle = 0.0f;
        prop.shape = choose_shape(x, y);
    }
    if (!_pc_is_place_free(w, site, &prop)) {
        return;
    }
    if (w->props.count == PC_MAX_PROPS) {
        site->full = true;
        return;
    }
    w->props.items[w->props.count++] = prop;
}

/* Both curbs, taking turns, and the median. */
static void add_along_road(PC_WORLD *w, _PC_SITE *site,
                           const PC_ROAD_PATH *path)
{
    const float half = path->width / 2.0f;
    int slot = 0, i;

    for (i = 0; i < path->count - 1; i++) {
        const PC_ROAD_SAMPLE *s = &path->samples[i];
        const float length = s[1].distance - s->distance;

        for (; ((float)slot + 0.5f) * SLOT < s[1].distance; slot++) {
            const float t = (((float)slot + 0.5f) * SLOT - s->distance) / length;
            const float dx = (s[1].x - s->x) / length;
            const float dy = (s[1].y - s->y) / length;
            const float x = s->x + t * (s[1].x - s->x);
            const float y = s->y + t * (s[1].y - s->y);
            const float angle = atan2f(dy, dx) * _PC_DEGREES;
            int side;

            if (path->type == PC_ROAD_BOULEVARD) {
                add(w, site, slot % 2 == 0 ? PC_PROP_LAMP_DOUBLE : PC_PROP_PALM,
                    x, y, angle);
            }
            for (side = -1; side <= 1; side += 2) {
                const bool lamp = slot % 2 == (side > 0);
                const float out =
                    (float)side * (half + (lamp ? LAMP_OUT : TREE_OUT));

                add(w, site, lamp ? PC_PROP_LAMP : PC_PROP_BASIL, x - dy * out,
                    y + dx * out, side > 0 ? angle : angle + 180.0f);
            }
        }
    }
}

/* A row around a paved square, just outside. */
static void add_around(PC_WORLD *w, _PC_SITE *site, const PC_ZONE *z)
{
    int side, i;

    for (side = 0; side < 4; side++) {
        const float length = side < 2 ? z->width : z->height;
        const int count = (int)(length / SQUARE_SLOT);

        for (i = 0; i < count; i++) {
            const float along =
                length / 2.0f +
                ((float)i - (float)(count - 1) / 2.0f) * SQUARE_SLOT;
            const float across =
                side % 2 == 0 ? -SQUARE_OUT
                              : (side < 2 ? z->height : z->width) + SQUARE_OUT;

            add(w, site, PC_PROP_PALM, z->left + (side < 2 ? along : across),
                z->top + (side < 2 ? across : along), 0.0f);
        }
    }
}

/* The cells are the world's, so zones that overlap share them. */
static void add_on_grass(PC_WORLD *w, _PC_SITE *site, const PC_ZONE *z)
{
    const int left = (int)floorf(z->left / GRASS_CELL);
    const int top = (int)floorf(z->top / GRASS_CELL);
    int column, row;

    for (row = top; (float)row * GRASS_CELL < z->top + z->height; row++) {
        for (column = left; (float)column * GRASS_CELL < z->left + z->width;
             column++) {
            const float x = ((float)column + 0.5f) * GRASS_CELL;
            const float y = ((float)row + 0.5f) * GRASS_CELL;

            if (get_random(x, y, 2.0f) >= GRASS_BARE) {
                add(w, site,
                    get_random(x, y, 3.0f) < 0.5f ? PC_PROP_BASIL : PC_PROP_FIR,
                    x + (get_random(x, y, 4.0f) * 2.0f - 1.0f) * GRASS_STRAY,
                    y + (get_random(x, y, 5.0f) * 2.0f - 1.0f) * GRASS_STRAY,
                    0.0f);
            }
        }
    }
}

/*
 * The level's own, but for the port's (boat_place.c) and those without a
 * picture, and for those on a road,
 * where they would stop the traffic: only a median has room.
 */
static void copy_props(PC_WORLD *w, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network)
{
    int i;

    for (i = 0; i < level->prop_count; i++) {
        PC_PROP prop = level->props[i];
        PC_SPOT spot;

        if (prop.kind >= PC_PROP_KINDS) {
            continue;
        }
        if (pc_is_tree(prop.kind)) {
            prop.shape = choose_shape(prop.foot[0], prop.foot[1]);
        }
        pc_get_level_spot(&spot, level, network, prop.foot[0], prop.foot[1]);
        if (spot.road.roads > 0 && !spot.median) {
            w->props.on_road++;
            continue;
        }
        w->props.items[w->props.count++] = prop;
    }
}

const char *_pc_add_props(PC_WORLD *w, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network)
{
    _PC_SITE site = {level, network, false};
    int i;

    w->props.count = w->props.on_road = 0;
    if (level->prop_count > 0) {
        copy_props(w, level, network);
        return NULL;
    }
    for (i = 0; i < network->count; i++) {
        add_along_road(w, &site, &network->paths[i]);
    }
    for (i = 0; i < level->zone_count; i++) {
        const PC_ZONE *z = &level->zones[i];

        if (z->surface == PC_SURFACE_GRASS) {
            add_on_grass(w, &site, z);
        } else if (z->square && z->surface == PC_SURFACE_ASPHALT) {
            add_around(w, &site, z);
        }
    }
    return site.full ? "too many trees and lamps" : NULL;
}
