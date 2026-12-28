/* The sounds' files, and whose horn is which. */
#include "pc/vehicle_sound.h"

static const struct {
    const char *name;
    float length;
} sounds[PC_SOUNDS] = {
    {"engine_van_idle", 0.0f},    {"engine_van_low", 0.0f},
    {"engine_van_mid", 0.0f},     {"engine_van_high", 0.0f},
    {"engine_van_top", 0.0f},     {"engine_van_off_low", 0.0f},
    {"engine_van_off_high", 0.0f}, {"engine_car", 0.0f},
    {"engine_diesel", 0.0f},      {"engine_rattle", 0.0f},
    {"tyre_roll", 0.0f},          {"tyre_squeal", 0.0f},
    {"tyre_gravel_1", 0.0f},      {"tyre_gravel_2", 0.0f},
    {"tyre_gravel_3", 0.0f},      {"tyre_dirt_1", 0.0f},
    {"tyre_dirt_2", 0.0f},        {"tyre_dirt_3", 0.0f},
    {"tyre_soft", 0.0f},          {"tyre_splash", 0.0f},
    {"scrape", 0.0f},             {"crash_light_1", 0.35f},
    {"crash_light_2", 0.35f},     {"crash_light_3", 0.35f},
    {"crash_medium_1", 0.7f},     {"crash_medium_2", 0.7f},
    {"crash_medium_3", 0.7f},     {"crash_heavy_1", 1.2f},
    {"crash_heavy_2", 1.2f},      {"thud_wall_1", 0.4f},
    {"thud_wall_2", 0.4f},        {"thud_tree_1", 0.8f},
    {"thud_tree_2", 0.8f},        {"knock_prop_1", 0.3f},
    {"knock_prop_2", 0.3f},       {"glass_1", 0.9f},
    {"glass_2", 0.9f},            {"fall_ground_1", 0.5f},
    {"fall_ground_2", 0.5f},      {"fall_sand_1", 0.55f},
    {"fall_sand_2", 0.55f},       {"fall_water_light_1", 1.1f},
    {"fall_water_light_2", 1.1f}, {"fall_water_heavy_1", 1.8f},
    {"fall_water_heavy_2", 1.8f}, {"fall_water_heavy_3", 1.8f},
    {"wake", 0.0f},               {"sink_bubbles", 0.0f},
    {"horn_van_1", 0.0f},         {"horn_van_2", 0.0f},
    {"horn_van_3", 0.0f},         {"horn_car", 0.0f},
    {"horn_diesel", 0.0f},        {"horn_boat", 0.0f},
    {"sea_open", 0.0f},           {"sea_shore", 0.0f},
    {"siren_ambulance", 0.0f},    {"siren_fire", 0.0f},
    {"siren_police", 0.0f},       {"horn_fire", 0.0f},
    {"engine_start_a", 1.31f}, {"engine_start_b", 1.47f},
    {"engine_start_c", 1.37f}, {"engine_start_d", 1.19f},
    {"engine_stop_a", 1.00f}, {"engine_stop_b", 1.16f},
    {"engine_stop_c", 0.94f}, {"engine_stop_d", 0.93f},
    {"door_open", 0.60f}, {"door_close", 0.50f},
    {"pizza_load", 1.35f}, {"pizza_deliver_1", 1.15f},
    {"pizza_deliver_2", 1.15f}, {"pizza_lost_1", 0.75f},
    {"pizza_lost_2", 0.75f}, {"pizza_lost_sea", 1.20f},
    {"pizza_late", 1.20f}, {"doorbell", 1.20f}, {"hand_bell", 1.10f},
    {"pizza_toss", 0.40f},
};

const char *pc_get_sound_name(PC_SOUND sound)
{
    return sounds[sound].name;
}

float pc_get_sound_length(PC_SOUND sound)
{
    return sounds[sound].length;
}

PC_SOUND pc_get_horn(PC_FLEET_KIND kind, float *pitch)
{
    static const struct {
        PC_SOUND sound;
        float pitch;
    } horns[PC_FLEET_KINDS] = {
        [PC_FLEET_DELIVERY_A] = {PC_SOUND_HORN_VAN_1, 1.00f},
        [PC_FLEET_DELIVERY_B] = {PC_SOUND_HORN_VAN_3, 1.00f},
        [PC_FLEET_DELIVERY_C] = {PC_SOUND_HORN_VAN_2, 1.00f},
        [PC_FLEET_HATCHBACK] = {PC_SOUND_HORN_CAR, 1.04f},
        [PC_FLEET_FAMILIAR] = {PC_SOUND_HORN_CAR, 1.00f},
        [PC_FLEET_WAGON] = {PC_SOUND_HORN_CAR, 0.96f},
        [PC_FLEET_SUV] = {PC_SOUND_HORN_DIESEL, 1.03f},
        [PC_FLEET_MINIVAN] = {PC_SOUND_HORN_DIESEL, 1.00f},
        [PC_FLEET_AMBULANCE] = {PC_SOUND_HORN_DIESEL, 0.97f},
        [PC_FLEET_POLICE] = {PC_SOUND_HORN_CAR, 1.00f},
        [PC_FLEET_FIRE_ENGINE] = {PC_SOUND_HORN_FIRE, 1.00f},
        [PC_FLEET_DELIVERY_D] = {PC_SOUND_HORN_CAR, 1.08f},
    };

    *pitch = horns[kind].pitch;
    return horns[kind].sound;
}
