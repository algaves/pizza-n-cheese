/*
 * The instrument in the corner (DESIGN.md, "Instrument"): the speed, the engine
 * it is heard at, the fuel, the engine's state and the van's sides; beside it,
 * a sign for the power-up that lasts. Places are pixels of the 640 x 480 screen
 * from its middle, x right and y down.
 */
#include "instrument_internal.h"

#define SIGN_X -120.0f /* the sign's middle: left of the instrument, */
#define SIGN_Y 50.0f   /* and on the screen's lower edge */
#define BULBS 12
#define ENDING 1200 /* steps: the sign blinks in the last ten seconds, */
#define BLINK 60    /* twice in one */

/* A picture, or a part of it, upright: width x height about (x, y). */
static void put(const _PC_DIAL *d, PC_HUD picture, float x, float y, float width,
                float height, float u0, float v0, float u1, float v1)
{
    const float left = d->x + (x - width / 2.0f) * d->scale;
    const float top = d->y + (y - height / 2.0f) * d->scale;

    pc_copy_texture_part(d->g, d->in->pictures[picture], u0, v0, u1, v1, left,
                         top, left + width * d->scale,
                         top + height * d->scale);
}

void _pc_put_dial(const _PC_DIAL *d, PC_HUD picture, float x, float y)
{
    const PC_TEXTURE *texture = d->in->pictures[picture];
    const float w = (float)pc_get_texture_width(texture);
    const float h = (float)pc_get_texture_height(texture);
    const float left = floorf(d->x + x * d->scale - w / 2.0f + 0.5f);
    const float top = floorf(d->y + y * d->scale - h / 2.0f + 0.5f);

    pc_copy_texture_part(d->g, texture, 0.0f, 0.0f, 1.0f, 1.0f, left, top,
                         left + w, top + h);
}

void _pc_turn_dial(const _PC_DIAL *d, PC_HUD picture, float x, float y, float width,
                 float height, float angle)
{
    PC_SPRITE sprite = {d->in->pictures[picture], width * d->scale,
                        height * d->scale};

    pc_draw_sprite(d->g, &sprite, d->x + x * d->scale, d->y + y * d->scale,
                   angle * _PC_DEG_TO_RAD);
}

/* The van's four sides, as sound, dented or wrecked. */
static void draw_zones(const _PC_DIAL *d, const PC_DAMAGE *damage)
{
    static const struct {
        PC_DAMAGE_ZONE zone;
        float left, top, width, height, x, y;
    } parts[] = {
        {PC_ZONE_FRONT, 0, 0, 14, 7, 0.0f, 61.0f},
        {PC_ZONE_LEFT, 0, 7, 7, 12, -3.5f, 70.5f},
        {PC_ZONE_RIGHT, 7, 7, 7, 12, 3.5f, 70.5f},
        {PC_ZONE_REAR, 0, 19, 14, 7, 0.0f, 80.0f},
    };
    int i;

    for (i = 0; i < 4; i++) {
        const float left =
            parts[i].left + 14.0f * pc_get_zone_look(damage, parts[i].zone);

        put(d, PC_HUD_ZONES, parts[i].x, parts[i].y, parts[i].width,
            parts[i].height, left / 42.0f, parts[i].top / 26.0f,
            (left + parts[i].width) / 42.0f,
            (parts[i].top + parts[i].height) / 26.0f);
    }
}

/* The tachometer's needle and the speed's blade, which hangs from the bezel. */
static void draw_pointers(const _PC_DIAL *d, float speed, float rpm)
{
    const float kmh = -110.0f + 1.1f * fminf(speed, 200.0f);
    const float mph =
        -110.0f + 220.0f / 120.0f * fminf(0.621371f * speed, 120.0f);
    const float tach = -120.0f + 0.04f * fminf(rpm, 6000.0f);
    const float a = d->in->miles ? mph : kmh;

    if (d->in->with_map) {
        _pc_turn_dial(d, PC_HUD_POINTER, 73.0f * sinf(a * _PC_DEG_TO_RAD),
                      -73.0f * cosf(a * _PC_DEG_TO_RAD), 10.0f, 18.0f, a);
        return;
    }
    _pc_turn_dial(d, PC_HUD_DIAL_POINTER, 69.0f * sinf(a * _PC_DEG_TO_RAD),
                  -69.0f * cosf(a * _PC_DEG_TO_RAD), 10.0f, 28.0f, a);
    _pc_turn_dial(d, PC_HUD_DIAL_TACH, 18.0f * sinf(tach * _PC_DEG_TO_RAD),
                  -18.0f * cosf(tach * _PC_DEG_TO_RAD), 10.0f, 54.0f, tach);
}

/* The sailing sign, with a lit bulb for each twelfth of the time left. */
static void draw_sign(const _PC_DIAL *d, int steps)
{
    const bool lit = steps > ENDING || steps / (BLINK / 2) % 2 == 0;
    const int bulbs = (int)ceilf((float)BULBS * steps / PC_SAIL_STEPS);
    int i;

    _pc_put_dial(d, lit ? PC_HUD_SIGN_SAIL : PC_HUD_SIGN_SAIL_OFF, SIGN_X,
                 SIGN_Y);
    for (i = 0; lit && i < bulbs && i < BULBS; i++) {
        const float a = 23.5f * (i - 5.5f) * _PC_DEG_TO_RAD;

        _pc_put_dial(d, PC_HUD_SIGN_BULB, SIGN_X + 25.2f * sinf(a),
                     SIGN_Y - 8.0f - 25.2f * cosf(a));
    }
}

void _pc_draw_instrument(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const float at[2], float heading, float angle)
{
    const PC_WORLD *w = &scene->world;
    _PC_DIAL d = {g, &scene->instrument, 0.0f, 0.0f, scene->instrument.scale};
    int width, height;

    if (d.scale <= 0.0f) {
        return;
    }
    pc_get_graphics_size(g, &width, &height);
    d.x = width - 88.0f * d.scale;
    d.y = height - 90.0f * d.scale;

    if (d.in->with_map) {
        _pc_draw_dial_map(&d, w, at, heading, angle);
    }
    _pc_put_dial(&d, d.in->with_map ? PC_HUD_FRAME : PC_HUD_DIAL_FRAME, 0.0f,
                 1.0f);
    if (d.in->miles) {
        _pc_put_dial(&d, PC_HUD_MPH, 0.0f, 1.0f);
    }
    draw_zones(&d, &w->car_damage);
    _pc_put_dial(&d, PC_HUD_SHUTTER, 21.5f, 64.0f);
    _pc_turn_dial(&d, PC_HUD_NEEDLE, -53.0f, 53.0f, 8.0f, 30.0f,
                  -100.0f + 200.0f * w->fuel);
    _pc_turn_dial(&d, PC_HUD_NEEDLE, 53.0f, 53.0f, 8.0f, 30.0f,
                  100.0f - 200.0f * w->car_damage.engine);
    draw_pointers(&d, pc_get_player_speed(w), scene->sound.engine.rpm);
    if (!d.in->with_map && w->sail_steps > 0) {
        draw_sign(&d, w->sail_steps);
    }
}
