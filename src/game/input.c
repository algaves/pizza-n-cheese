/* The gamepad type API is unstable in Allegro 5.2. */
#define ALLEGRO_UNSTABLE

#include <stdio.h>

#include <allegro5/allegro.h>

#include "pc/input.h"

/*
 * Buttons of a joystick without a gamepad mapping. Their positions differ
 * between devices: add the device to assets/gamecontrollerdb.txt to choose.
 */
enum {
    FALLBACK_ACCELERATE,
    FALLBACK_BRAKE,
    FALLBACK_HANDBRAKE
};

/*
 * The build downloads the file. Without it only the devices Allegro knows
 * itself (XInput) are gamepads.
 */
static void load_gamepad_mappings(void)
{
    ALLEGRO_PATH *path = al_get_standard_path(ALLEGRO_RESOURCES_PATH);
    const char *filename;

    al_append_path_component(path, "assets");
    al_set_path_filename(path, "gamecontrollerdb.txt");
    filename = al_path_cstr(path, ALLEGRO_NATIVE_PATH_SEP);
    if (al_filename_exists(filename) && !al_set_joystick_mappings(filename)) {
        fprintf(stderr, "Invalid gamepad mappings in %s\n", filename);
    }
    al_destroy_path(path);
}

bool pc_install_input(void)
{
    if (!al_install_keyboard()) {
        return false;
    }

    /* Before installing: devices pick their mapping when first read. */
    load_gamepad_mappings();
    if (!al_install_joystick()) {
        fprintf(stderr, "No joystick support, using the keyboard only\n");
    }

    return true;
}

void pc_register_input_events(struct ALLEGRO_EVENT_QUEUE *queue)
{
    al_register_event_source(queue, al_get_keyboard_event_source());
    /* Allegro only updates joystick state while a queue listens to it. */
    if (al_is_joystick_installed()) {
        al_register_event_source(queue, al_get_joystick_event_source());
    }
}

void pc_handle_input_event(const union ALLEGRO_EVENT *event)
{
    if (event->type == ALLEGRO_EVENT_JOYSTICK_CONFIGURATION) {
        al_reconfigure_joysticks();
    }
}

static void read_keyboard(PC_CONTROLS *controls)
{
    ALLEGRO_KEYBOARD_STATE keys;

    al_get_keyboard_state(&keys);
    controls->throttle = al_key_down(&keys, ALLEGRO_KEY_W) -
                         al_key_down(&keys, ALLEGRO_KEY_S);
    controls->steering = al_key_down(&keys, ALLEGRO_KEY_D) -
                         al_key_down(&keys, ALLEGRO_KEY_A);
    controls->handbrake = al_key_down(&keys, ALLEGRO_KEY_SPACE);
}

/* The first gamepad, else the first joystick, else NULL. */
static ALLEGRO_JOYSTICK *find_joystick(void)
{
    const int count = al_get_num_joysticks(); /* 0 if not installed */
    int i;

    for (i = 0; i < count; i++) {
        ALLEGRO_JOYSTICK *joystick = al_get_joystick(i);

        if (al_get_joystick_type(joystick) == ALLEGRO_JOYSTICK_TYPE_GAMEPAD) {
            return joystick;
        }
    }

    return count > 0 ? al_get_joystick(0) : NULL;
}

/* Missing sticks and buttons read as 0 in Allegro's state. */
static void read_joystick(PC_GAMEPAD_STATE *pad)
{
    ALLEGRO_JOYSTICK *joystick = find_joystick();
    ALLEGRO_JOYSTICK_STATE state;

    if (joystick == NULL) {
        *pad = (PC_GAMEPAD_STATE){0};
        return;
    }
    al_get_joystick_state(joystick, &state);

    if (al_get_joystick_type(joystick) == ALLEGRO_JOYSTICK_TYPE_GAMEPAD) {
        pad->steer = state.stick[ALLEGRO_GAMEPAD_STICK_LEFT_THUMB].axis[0];
        /* Allegro already delivers triggers as 0 to 1. */
        pad->accelerator =
            state.stick[ALLEGRO_GAMEPAD_STICK_RIGHT_TRIGGER].axis[0];
        pad->brake = state.stick[ALLEGRO_GAMEPAD_STICK_LEFT_TRIGGER].axis[0];
        pad->handbrake =
            state.button[ALLEGRO_GAMEPAD_BUTTON_A] ||
            state.button[ALLEGRO_GAMEPAD_BUTTON_RIGHT_SHOULDER];
    } else {
        /*
         * shortcut: only stick 0 and buttons, as the rest position of other
         * axes is unknown; map pedals and wheels in gamecontrollerdb.txt.
         */
        pad->steer = state.stick[0].axis[0];
        pad->accelerator = state.button[FALLBACK_ACCELERATE] ? 1.0f : 0.0f;
        pad->brake = state.button[FALLBACK_BRAKE] ? 1.0f : 0.0f;
        pad->handbrake = state.button[FALLBACK_HANDBRAKE] != 0;
    }
}

void pc_read_controls(PC_CONTROLS *controls)
{
    PC_CONTROLS keyboard, joystick;
    PC_GAMEPAD_STATE pad;

    read_keyboard(&keyboard);
    read_joystick(&pad);
    pc_map_gamepad(&joystick, &pad);
    pc_combine_controls(controls, &keyboard, &joystick);
}
