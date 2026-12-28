/*
 * The window that the game opens with: it chooses the courier. A and D, the
 * arrows, the stick or a click move between the two; Enter, the gamepad's lower
 * button or a click on ENTER starts.
 */
#include <math.h>
#include <stdio.h>

#include "pc/system.h"

#include "start_internal.h"
#include "ui_internal.h"

/* In the order of start_compose.c's enum. */
const char *const _pc_start_pieces[PC_START_PIECES] = {
    "shadow",         "window",       "glow",    "bulb_on",  "plate",
    "well",           "glass",        "portrait_woman",      "portrait_man",
    "lamp_on",        "lamp_off",     "key",     "key_lit",  "focus",
    "line",           "cap"};

#define PUSHED 0.5f /* of the stick */

bool _pc_load_start(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    int i;

    (void)g; /* the pictures are composed when drawn, for the window's size */
    for (i = 0; scene->start.open && i < PC_START_PIECES; i++) {
        char name[64], path[1024];

        snprintf(name, sizeof(name), "ui/%s.png", _pc_start_pieces[i]);
        if (pc_get_asset_path(path, sizeof(path), name)) {
            scene->start.pieces[i] = pc_load_image(path);
        }
        if (scene->start.pieces[i] == NULL) {
            return false;
        }
    }
    return true;
}

void _pc_unload_start(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_START_PIECES; i++) {
        pc_destroy_image(scene->start.pieces[i]);
        scene->start.pieces[i] = NULL;
    }
    _pc_forget_start_picture(&scene->start);
}

/*
 * The window goes, and the chosen courier is the one who walks: of the world,
 * this is how it is set up, before its first step.
 */
static void start_playing(PC_DRIVE_SCENE *scene)
{
    PC_WALKER *walker = &scene->world.players[0].walker;

    scene->start.open = false;
    walker->man = scene->start.man;
    walker->person.kind =
        walker->man ? PC_PERSON_COURIER_MAN : PC_PERSON_COURIER_WOMAN;
    /* A reload may have left either courier's. */
    _pc_load_walker(scene, scene->ground.graphics);
    _pc_unload_start(scene);
}

void _pc_step_start(PC_DRIVE_SCENE *scene, const PC_CONTROLS *input)
{
    if (fabsf(input->steering) > PUSHED) {
        scene->start.man = input->steering > 0.0f;
    }
}

static bool is_in(float x, float y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

static void click(PC_DRIVE_SCENE *scene, float x, float y)
{
    const _PC_DOTS d = _pc_get_dots(scene->start.width, scene->start.height);
    int man;

    x = x / d.k - d.left;
    y = y / d.k - d.top;
    for (man = 0; man < 2; man++) {
        if (is_in(x, y, _PC_PORTRAIT_X(man), _PC_PORTRAIT_Y,
                  _PC_PORTRAIT_WIDTH, _PC_PORTRAIT_HEIGHT) ||
            is_in(x, y, _PC_LAMP_X(man), _PC_KEY_Y,
                  _PC_KEY_X(man) - _PC_LAMP_X(man) + _PC_KEY_WIDTH,
                  _PC_KEY_HEIGHT)) {
            scene->start.man = man != 0;
        }
    }
    /* The ENTER key and the word beside it. */
    if (is_in(x, y, 257, 262, 101, 20)) {
        start_playing(scene);
    }
}

void _pc_handle_start(PC_DRIVE_SCENE *scene, const PC_EVENT *event)
{
    if (event->type == PC_EVENT_CLICK && scene->start.width > 0) {
        click(scene, (float)event->code, event->value);
    } else if (event->type != PC_EVENT_KEY_DOWN) {
        return;
    } else if (event->code == 'a' || event->code == 'd') {
        scene->start.man = event->code == 'd';
    } else if (event->code == '\r' || event->code == 'p') {
        start_playing(scene);
    }
}
