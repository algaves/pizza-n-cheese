#ifndef _PC_DRIVE_SCENE_INTERNAL_H
#define _PC_DRIVE_SCENE_INTERNAL_H

/* Shared by the files that make up the driving scene. */

#include "pc/drive_scene.h"
#include "pc/image.h"

/* A node's kind is also its layer: drawn in this order. */
enum {
    _PC_DRIVE_TERRAIN,
    _PC_DRIVE_TRACKS, /* what is painted on the ground, after it */
    _PC_DRIVE_SHADOWS, /* all of them, under everything that casts one */
    _PC_DRIVE_EXHAUST, /* on the ground, under every vehicle */
    _PC_DRIVE_SPRAY,   /* what flies and foams, on the ground too */
    _PC_DRIVE_BODY,    /* link: index into PC_WORLD.bodies */
    _PC_DRIVE_PARKED,  /* link: index into PC_WORLD.parked */
    _PC_DRIVE_TRAFFIC, /* link: index into PC_WORLD.traffic.cars */
    _PC_DRIVE_CAR,
    _PC_DRIVE_SENSOR,
    _PC_DRIVE_SPRITE, /* the car's picture, over the sensor's near end */
    _PC_DRIVE_SPRAY_OVER, /* what water shuts over a vehicle */
    _PC_DRIVE_SOLIDS,     /* the crates and standing cones */
    _PC_DRIVE_ENGINE_SMOKE,
    _PC_DRIVE_LIGHTS,
    _PC_DRIVE_BUILDINGS /* over everything: they are tall */
};

/* What a frame shows. */
typedef struct _PC_SCOPE {
    PC_VEC2 center;
    float radius; /* world pixels, for any rotation */
    float zoom;   /* screen pixels per world pixel */
    float alpha;  /* between the last two steps */
    PC_TRANSFORM view;
    float width, height; /* of the screen, screen pixels */
    PC_POSE car;         /* the player's, as drawn */
    bool on_foot;        /* then the eye is over walker, not the van */
    PC_POSE walker;
} _PC_SCOPE;

/* What the player is seen at: the heights and what leans are seen from it. */
static inline const PC_POSE *_pc_get_eye(const _PC_SCOPE *scope)
{
    return scope->on_foot ? &scope->walker : &scope->car;
}

/* True if something within reach of the point, in any direction, may show. */
bool _pc_is_in_sight(const _PC_SCOPE *scope, const PC_VEC2 point, float reach);

/*
 * Those of prop_cells or light_cells whose picture may show, in order, and
 * others near. found has room for PC_MAX_CELL_ITEMS.
 */
int _pc_find_in_sight(const PC_CELLS *cells, const _PC_SCOPE *scope,
                      uint16_t *found);

/* The node's blended pose; false if it is NULL or out of sight. */
bool _pc_get_visible_pose(const PC_NODE *node, const _PC_SCOPE *scope,
                          PC_POSE *pose);
/* Turns and moves the polygon from its own pose to the given one. */
void _pc_draw_posed_polygon(PC_GRAPHICS *g, const PC_POLYGON *shape,
                            const PC_POSE *pose, PC_COLOR color);
/* The courier's atlases, those of scene->start.man; false if one is broken. */
bool _pc_load_walker(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_walker(PC_DRIVE_SCENE *scene);

/* The start window. Loading does nothing while it is closed. */
bool _pc_load_start(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_start(PC_DRIVE_SCENE *scene);
/* Instead of the world's step, and of its events, while it is open. */
void _pc_step_start(PC_DRIVE_SCENE *scene, const PC_CONTROLS *input);
void _pc_handle_start(PC_DRIVE_SCENE *scene, const PC_EVENT *event);
void _pc_draw_start(PC_GRAPHICS *g, PC_DRIVE_SCENE *scene);

static inline bool _pc_is_window_open(const PC_DRIVE_SCENE *scene)
{
    return scene->menu.window != PC_MENU_NONE || scene->start.open;
}

/* Over what is open now, which back returns to. */
void _pc_open_menu(PC_MENU *menu, PC_MENU_WINDOW window);
/* A key, a click or the wheel, while a window of the menu is open. */
void _pc_handle_menu(PC_DRIVE_SCENE *scene, const PC_EVENT *event);
void _pc_draw_menu(PC_GRAPHICS *g, PC_DRIVE_SCENE *scene);
/* Frees its pictures; the window stays open. */
void _pc_unload_menu(PC_DRIVE_SCENE *scene);

/* The crates' and the cone's pictures; false if one is broken. */
bool _pc_load_solids(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_solids(PC_DRIVE_SCENE *scene);
void _pc_draw_solids(PC_GRAPHICS *g, const PC_STAGE *s, const _PC_SCOPE *scope);
/* False if the body has no such pictures, and casts its plain outline. */
bool _pc_draw_solid_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           int body, const PC_POSE *pose,
                           const _PC_SCOPE *scope);
void _pc_draw_shadows(PC_GRAPHICS *g, const PC_STAGE *s,
                      const _PC_SCOPE *scope);
/* The player's own; nothing aboard. */
void _pc_draw_player_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope);
/*
 * His van and its shadow, if it is under a clear span: call it before the deck,
 * which goes over it.
 */
void _pc_draw_low_player(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope);
/* Sets the view so that what is z from the land, at at, is drawn there. */
void _pc_set_height_view(PC_GRAPHICS *g, const PC_TRANSFORM *view,
                         const PC_VEC2 at, float z);

/*
 * The traffic lights and the street lamps. A missing picture is not drawn;
 * false if one is broken.
 */
bool _pc_load_lights(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_lights(PC_DRIVE_SCENE *scene);
void _pc_draw_lights(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope);
/* Nothing on the CPU renderer. */
void _pc_draw_light_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope);
/* The feet of the posts with height, under the vehicles. */
void _pc_draw_post_feet(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const _PC_SCOPE *scope);
/*
 * After the buildings: the posts with height that none of them hides.
 * _pc_draw_lights, before the buildings, draws all the others.
 */
void _pc_draw_near_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope);

#define _PC_FADED 0.4f /* how much of a canopy is left over the car */
/* The trees, as the lights: no shadows on the CPU renderer either. */
bool _pc_load_trees(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_trees(PC_DRIVE_SCENE *scene);
void _pc_draw_tree_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           const _PC_SCOPE *scope);
/* Pots and trunks. */
void _pc_draw_tree_bases(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope);
/* See-through over the car, which is drawn at car. */
void _pc_draw_canopies(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const PC_VEC2 car, const _PC_SCOPE *scope);

/* The filling stations' canopies, as the trees. */
bool _pc_load_station(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_station(PC_DRIVE_SCENE *scene);
/* Shadows and islands, under the vehicles. */
void _pc_draw_pumps(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope);
/* Posts and roofs, leaning away from the car, see-through over it. */
void _pc_draw_station_roofs(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_VEC2 car, const _PC_SCOPE *scope);
/* The items on the ground. */
bool _pc_load_delivery(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_delivery(PC_DRIVE_SCENE *scene);
/* draw_oven.c: at each pizzeria, the oven or the stack of boxes to take. */
bool _pc_load_oven(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_oven(PC_DRIVE_SCENE *scene);
void _pc_draw_ovens(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope);
/*
 * The marks on the ground; those at a door or on the sand are drawn over the
 * posts and the canopies, in two calls: before the buildings those that one
 * hides, after them the others.
 */
typedef enum _PC_MARKS {
    _PC_MARKS_GROUND, /* where the van throws, under everything */
    _PC_MARKS_BEHIND,
    _PC_MARKS_NEAR
} _PC_MARKS;
void _pc_draw_delivery_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope, _PC_MARKS which);
/* Of the plain shapes, when a picture is missing. */
extern const PC_COLOR _pc_stop_colors[PC_STOP_MARKS];
/* A house's door, a towel on a beach or a place in a park or square. */
PC_STOP_MARK _pc_get_order_mark(const PC_STOPS *stops, const PC_ORDER *order);
/* draw_signs.c: how many signs are beside the instrument. */
int _pc_count_signs(const PC_WORLD *w);
/*
 * guide_clear.c: what the guide's arrow keeps off, in the window's lower right:
 * the counts, the instrument and the signs. s is the screen's scale.
 */
float _pc_clear_ray(const PC_DRIVE_SCENE *scene, const _PC_SCOPE *scope,
                    float s, float dx, float dy, float k, float reach);
/* The left side for a text, moved left of what it would cover. */
float _pc_clear_text(const PC_DRIVE_SCENE *scene, const _PC_SCOPE *scope,
                     float s, float left, float top, float width, float height);
/* draw_toss.c: the boxes thrown from the van, in the air. */
void _pc_draw_tosses(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float alpha,
                     const _PC_SCOPE *scope);
/* draw_guide.c: the arrow and the counts, in window pixels, over everything. */
void _pc_draw_delivery_guide(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope);
/* A line of its text, with a shadow; s is the size. */
void _pc_draw_guide_text(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                         float y, float s, const char *text);
/* draw_wanted.c: that the police are after him, over the counts. */
void _pc_draw_wanted(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope);
bool _pc_load_items(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_items(PC_DRIVE_SCENE *scene);
void _pc_draw_items(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope);
/*
 * A picture by its path in assets/, at 1 / reduction of its size and with so
 * much of its alpha. NULL if it is not there; *broken if it cannot be used.
 */
PC_TEXTURE *_pc_load_picture(PC_GRAPHICS *g, const char *path, int reduction,
                             float opacity, bool *broken);

/*
 * Screen pixels per world pixel, and in radius the world pixels in sight
 * around the camera, for any rotation. 0 if nothing can be seen.
 */
float _pc_get_view_zoom(const PC_GRAPHICS *g, const PC_CAMERA *camera,
                        float *radius);

/* Parses assets/level.txt and loads what its ground is baked from. */
bool _pc_load_ground(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_ground(PC_DRIVE_SCENE *scene);
/* Empties a slot; the texture is destroyed if it is its own. */
void _pc_drop_chunk(PC_GROUND_PICTURE *ground, int slot);
/* Bakes a part of the next chunk, after each step of the world. */
void _pc_step_ground(PC_DRIVE_SCENE *scene);
/* Bakes at once all that is in sight. */
void _pc_fill_ground(PC_DRIVE_SCENE *scene);
/*
 * The part of the world within radius of (cx, cy) that view puts on screen,
 * its heights seen from above eye.
 */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius, const float eye[2],
                      const _PC_SCOPE *scope);

/*
 * Into how many parts each way a side this long on screen is cut: past some
 * size the CPU renderer draws nothing (see pc_create_opaque_texture). Powers
 * of two, so the cuts fall on whole texels.
 */
int _pc_count_parts(const PC_TEXTURE *texture, float on_screen);

/*
 * The pictures of the buildings that the level names, those alone. What has
 * none is drawn as a block; false if one is broken.
 */
bool _pc_load_buildings(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_buildings(PC_DRIVE_SCENE *scene);

/* A building's footprint of the ground's picture, moved from center by k. */
void _pc_draw_raised_ground(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_BUILDING *b, const PC_VEC2 center,
                            float k, float scale);
/* The buildings in sight, leaning away from center. */
void _pc_draw_buildings(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_VEC2 center, const _PC_SCOPE *scope);

#define _PC_ATLAS_COLUMNS 8 /* and rows, of the vehicles' atlases */

/* Every kind's atlases that are in assets/sprites; false if one is broken. */
bool _pc_load_vehicle_art(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
/* The atlas's reduced copies; false on failure. */
bool _pc_set_body_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                        PC_DAMAGE_LOOK look, const PC_IMAGE *atlas);
bool _pc_set_shadow_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                          const PC_IMAGE *atlas);
void _pc_unload_vehicle_art(PC_DRIVE_SCENE *scene);
/* door_art_load.c: assets/sprites/<name>_door*.png; false if one is broken. */
bool _pc_load_doors(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
/* Bit 1 << kind: whose door was loaded, for PC_WALKER.doors. */
unsigned _pc_get_doors(const PC_DRIVE_SCENE *scene);
/* The player's van's open door, over its body at pose; or its shadow. */
void _pc_draw_door(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   const PC_POSE *pose, float zoom);
void _pc_draw_door_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          const PC_POSE *pose);
/*
 * A vehicle at pose, zoom screen pixels per world pixel, and its shadow.
 * paint 0 is the kind's own colour, else its paints[paint - 1]. damage NULL is intact. On the CPU renderer a vehicle whose zones differ is
 * drawn whole with its worst look.
 */
void _pc_draw_vehicle(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      PC_FLEET_KIND kind, int paint, const PC_DAMAGE *damage,
                      const PC_POSE *pose, float zoom);
void _pc_draw_vehicle_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             PC_FLEET_KIND kind, const PC_POSE *pose);

/* The cell of the pose's heading, width by height world pixels, turned to it. */
void _pc_draw_heading_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                           float width, float height, const PC_POSE *pose);

/* A vehicle's cell from one atlas per PC_DAMAGE_ZONE, without gaps. */
void _pc_draw_mixed_cell(PC_GRAPHICS *g, const PC_TEXTURE *const *atlases,
                         const PC_FLEET_VEHICLE *size, const PC_POSE *pose);

/*
 * assets/sprites/<name><suffix>.png. NULL if it is not there; *broken if it is
 * but cannot be read.
 */
PC_IMAGE *_pc_load_optional_image(const char *name, const char *suffix,
                                  bool *broken);
/* The same for a file by its path in assets/. */
PC_IMAGE *_pc_load_optional_file(const char *file_name, bool *broken);

/* Without its atlas there is no smoke; false if that is broken. */
bool _pc_load_smoke(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
/* Ages the smoke and emits the vehicles', after each step of the world. */
void _pc_step_smoke(PC_DRIVE_SCENE *scene);
/* The engines' smoke, or the exhaust. */
void _pc_draw_smoke(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, bool engine,
                    float alpha);

/* The port's crane, along its pier and across it, world pixels. */
#define _PC_CRANE_WIDTH 64.0f
#define _PC_CRANE_LENGTH 256.0f

/* The boats, the ships and the crane; false if a picture is broken. */
bool _pc_load_boats(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_boats(PC_DRIVE_SCENE *scene);
/* On the sea, seen from above eye: call it before what may hide them. */
void _pc_draw_boats(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const float eye[2], const _PC_SCOPE *scope);
/* One of them at pose, or its shadow, in the view that is set. */
void _pc_draw_boat(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   const PC_BOAT *b, const PC_POSE *pose, float zoom,
                   bool shadow);
/*
 * Where it is drawn, z from the land and seen from above eye; false if out of
 * sight. Boats have no nodes: they blend by their speed.
 */
bool _pc_get_boat_pose(const PC_BOAT *b, const float eye[2], float z,
                       const _PC_SCOPE *scope, PC_POSE *pose);
/* No shadows on the CPU renderer. */
void _pc_draw_cranes(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, bool shadow,
                     const _PC_SCOPE *scope);
/* Multiplies its alpha. */
void _pc_fade_image(PC_IMAGE *image, float opacity);

/* The pictures of the level's cast; false if one is broken. */
bool _pc_load_people(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_people(PC_DRIVE_SCENE *scene);
/*
 * Those on the land, or the bathers down on the beach and in the sea, which
 * the walls may hide.
 */
void _pc_draw_people_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope, bool low);
void _pc_draw_people(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope, bool low);
/* The bathers' towels, also of who is away from his. */
void _pc_draw_towels(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope);
/*
 * Where a living person is drawn and in size how much smaller for its height;
 * false if not alive, out of sight or not of the layer.
 */
bool _pc_get_person_place(const PC_DRIVE_SCENE *scene, const PC_PERSON *p,
                          const _PC_SCOPE *scope, bool low, PC_VEC2 at,
                          float *size);
/*
 * Square quads in world axes of one texture, drawn when the batch is full and
 * by the flush. Set g, texture and count = 0.
 */
typedef struct _PC_PERSON_QUADS {
    PC_GRAPHICS *g;
    const PC_TEXTURE *texture;
    int count;
    PC_VERTEX vertices[PC_MAX_DRAW_VERTICES];
    int indices[PC_MAX_DRAW_VERTICES / 4 * 6];
} _PC_PERSON_QUADS;
void _pc_add_person_quad(_PC_PERSON_QUADS *q, float x, float y, float side,
                         float u0, float v0, float u1, float v1);
void _pc_flush_person_quads(_PC_PERSON_QUADS *q);
/*
 * One person, side world pixels of the cell shown, at at; on an accelerated
 * renderer it goes into quads, on the CPU quads is NULL.
 */
void _pc_draw_person(PC_GRAPHICS *g, const PC_PERSON *p,
                     const PC_TEXTURE *texture, bool beach, int column,
                     const PC_VEC2 at, float size, const _PC_SCOPE *scope,
                     _PC_PERSON_QUADS *quads);
/* A heading, degrees clockwise from east, as the view shows it. */
float _pc_turn_heading(const PC_TRANSFORM *view, float heading);
/* draw_customers.c: who catches the pizzas; false if a picture is broken. */
bool _pc_load_customers(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_customers(PC_DRIVE_SCENE *scene);
/* With their shadows, over the people of the same layer. */
void _pc_draw_customers(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const _PC_SCOPE *scope, bool low);
/* True if a customer stands on this bather's towel: then he is not drawn. */
bool _pc_is_towel_taken(const PC_DRIVE_SCENE *scene, const PC_PERSON *bather);
/* The player on foot and his shadow, over the people. */
void _pc_draw_walker(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope);

/* The lights of those that go on duty; false if a picture is broken. */
bool _pc_load_beacons(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_beacons(PC_DRIVE_SCENE *scene);
/* Lit, over vehicle index of the traffic at pose; nothing if not on duty. */
void _pc_draw_beacons(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int index,
                      const PC_POSE *pose);

/* The layers of the effects. */
typedef enum _PC_LAYER {
    _PC_LAYER_LOW, /* below the land: between the sand and the walls */
    _PC_LAYER_GROUND, /* tracks on the land */
    _PC_LAYER_AIR, /* puffs under the vehicles */
    _PC_LAYER_OVER /* puffs over them */
} _PC_LAYER;

/* Without its picture a part is not drawn; false if one is broken. */
bool _pc_load_tracks(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_tracks(PC_DRIVE_SCENE *scene);
/* The player's van as the water sees it, at pose; false if it does not sail. */
bool _pc_get_player_craft(const PC_DRIVE_SCENE *scene, const PC_POSE *pose,
                          PC_CRAFT *c);
/* The sea's frame and the water's sprites, after each step. */
void _pc_step_water_picture(PC_DRIVE_SCENE *scene);
/* One layer, the heights seen from above eye. */
void _pc_draw_effects(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      _PC_LAYER layer, const float eye[2],
                      const _PC_SCOPE *scope);

/*
 * A vehicle that goes down, p 0 to 1, drawn with its worst look; and its
 * shadow at alpha, 0 to 1.
 */
void _pc_draw_sinking_vehicle(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                              PC_FLEET_KIND kind, int paint,
                              const PC_DAMAGE *damage, const PC_POSE *pose,
                              float zoom, float p);
void _pc_draw_faded_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           PC_FLEET_KIND kind, const PC_POSE *pose,
                           float alpha);

/* The samples and voices; without a device they are NULL. */
void _pc_load_sound(PC_DRIVE_SCENE *scene, PC_AUDIO *audio);
void _pc_unload_sound(PC_DRIVE_SCENE *scene);
/* The loops, silent; they are not stopped while the scene runs. */
void _pc_start_sound(PC_DRIVE_SCENE *scene);
void _pc_stop_sound(PC_DRIVE_SCENE *scene);
/* The mix to the voices, once a frame. */
void _pc_send_sound(PC_DRIVE_SCENE *scene);

/* The scene's draw callback; context is the PC_GRAPHICS. */
void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context);

/*
 * The minimap's texels: the level's, and around it as much sea as the glass
 * can show past it.
 */
#define _PC_MINIMAP_TEXEL 20.0f /* world pixels */
#define _PC_MINIMAP_SIDE 584
#define _PC_MINIMAP_REACH (_PC_MINIMAP_SIDE * _PC_MINIMAP_TEXEL / 2.0f)

bool _pc_load_minimap(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);

/* Without one of its pictures there is none; false if one is broken. */
bool _pc_load_instrument(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_instrument(PC_DRIVE_SCENE *scene);
/* Makes the pictures again if the window's size has changed. */
void _pc_fit_instrument(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);

/* The van's health and how long it still sails, on the glass at x, y. */
void _pc_draw_gauges(PC_GRAPHICS *g, const PC_WORLD *w, float x, float y,
                     float scale);
/*
 * In the window's corner: at is the car's place, heading its angle and angle
 * the camera's, in degrees.
 */
void _pc_draw_instrument(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const float at[2], float heading, float angle);

#endif
