#include "check.h"

#include "pc/controls.h"

static void test_dead_zone(void)
{
    /* Edges: at the dead zone the output is 0, just past it is small. */
    CHECK(pc_apply_dead_zone(0.15f, 0.15f) == 0.0f);
    CHECK(pc_apply_dead_zone(-0.15f, 0.15f) == 0.0f);
    CHECK(pc_apply_dead_zone(0.0f, 0.15f) == 0.0f);
    CHECK(pc_apply_dead_zone(0.1f, 0.15f) == 0.0f);
    CHECK(pc_apply_dead_zone(0.151f, 0.15f) > 0.0f);
    CHECK(pc_apply_dead_zone(0.151f, 0.15f) < 0.01f);

    /* Midpoint between dead zone and full deflection: (0.575-0.15)/0.85. */
    CLOSE(pc_apply_dead_zone(0.575f, 0.15f), 0.5, 1e-6);

    /* Sign symmetry. */
    CHECK(pc_apply_dead_zone(-0.3f, 0.15f) == -pc_apply_dead_zone(0.3f, 0.15f));
    CHECK(pc_apply_dead_zone(-0.9f, 0.15f) == -pc_apply_dead_zone(0.9f, 0.15f));

    /* Full deflection reaches exactly 1. */
    CHECK(pc_apply_dead_zone(1.0f, 0.15f) == 1.0f);
    CHECK(pc_apply_dead_zone(-1.0f, 0.15f) == -1.0f);

    /* Out-of-range input is clamped. */
    CHECK(pc_apply_dead_zone(2.0f, 0.15f) == 1.0f);
    CHECK(pc_apply_dead_zone(-3.0f, 0.15f) == -1.0f);
}

static void test_response_curve(void)
{
    CHECK(pc_apply_response_curve(0.0f, 0.35f) == 0.0f);
    CHECK(pc_apply_response_curve(1.0f, 0.35f) == 1.0f);
    CHECK(pc_apply_response_curve(-1.0f, 0.35f) == -1.0f);

    /* 0.5 * 0.65 + 0.35 * 0.125 = 0.36875 */
    CLOSE(pc_apply_response_curve(0.5f, 0.35f), 0.36875, 1e-6);

    /* No expo is the identity. */
    CLOSE(pc_apply_response_curve(0.5f, 0.0f), 0.5, 1e-6);
}

static void test_combine(void)
{
    PC_CONTROLS a = {0.3f, -0.8f, false, 0, false};
    PC_CONTROLS b = {-0.6f, 0.2f, true, 0, false};
    PC_CONTROLS out;

    /* Larger magnitude wins per axis, either sign; handbrake is OR. */
    pc_combine_controls(&out, &a, &b);
    CHECK(out.throttle == -0.6f);
    CHECK(out.steering == -0.8f);
    CHECK(out.handbrake);

    pc_combine_controls(&out, &b, &a);
    CHECK(out.throttle == -0.6f);
    CHECK(out.steering == -0.8f);
    CHECK(out.handbrake);

    /* out aliases a: result is still correct. */
    pc_combine_controls(&a, &a, &b);
    CHECK(a.throttle == -0.6f);
    CHECK(a.steering == -0.8f);
    CHECK(a.handbrake);

    /* out aliases b. */
    a.handbrake = false;
    b.throttle = -0.6f;
    b.steering = 0.2f;
    b.handbrake = false;
    pc_combine_controls(&b, &a, &b);
    CHECK(b.throttle == -0.6f);
    CHECK(b.steering == -0.8f);
    CHECK(!b.handbrake);
}

static void test_gamepad(void)
{
    PC_GAMEPAD_STATE pad = {0.0f, 0.0f, 0.0f, false, 0, false};
    PC_CONTROLS out;

    /* Both triggers pressed fully cancel out. */
    pad.accelerator = 1.0f;
    pad.brake = 1.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.throttle == 0.0f);

    /* Accelerator fully, brake half: 1 - (0.45 / 0.95). */
    pad.accelerator = 1.0f;
    pad.brake = 0.5f;
    pc_map_gamepad(&out, &pad);
    CLOSE(out.throttle, 1.0 - 0.45 / 0.95, 1e-6);

    /* Brake only gives negative throttle. */
    pad.accelerator = 0.0f;
    pad.brake = 1.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.throttle == -1.0f);

    /* Trigger dead zone: 0.03 is ignored. */
    pad.accelerator = 0.03f;
    pad.brake = 0.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.throttle == 0.0f);

    /* Out-of-range trigger is clamped. */
    pad.accelerator = 2.0f;
    pad.brake = 0.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.throttle == 1.0f);

    /* Stick dead zone, then curve: full deflection gives 1, inside is 0. */
    pad.accelerator = 0.0f;
    pad.brake = 0.0f;
    pad.steer = 0.1f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.steering == 0.0f);

    pad.steer = 1.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.steering == 1.0f);

    pad.steer = -0.575f;
    pc_map_gamepad(&out, &pad);
    CLOSE(out.steering, -0.36875, 1e-6);

    /* Handbrake passes through. */
    pad.handbrake = true;
    pc_map_gamepad(&out, &pad);
    CHECK(out.handbrake);
}

/* The zoom axis has the stick's dead zone and joins like the others. */
static void test_zoom(void)
{
    PC_GAMEPAD_STATE pad = {0.0f, 0.0f, 0.0f, false, 0.1f, false};
    PC_CONTROLS keys = {0.0f, 0.0f, false, -1.0f, false};
    PC_CONTROLS out;

    pc_map_gamepad(&out, &pad);
    CHECK(out.zoom == 0.0f);
    pad.zoom = 1.0f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.zoom == 1.0f);
    pad.zoom = 0.5f;
    pc_map_gamepad(&out, &pad);
    pc_combine_controls(&out, &out, &keys);
    CHECK(out.zoom == -1.0f);
}

/* Either device's horn counts, and the gamepad's is copied. */
static void test_horn(void)
{
    PC_GAMEPAD_STATE pad = {0};
    PC_CONTROLS keys = {0}, out;

    pc_map_gamepad(&out, &pad);
    CHECK(!out.horn);
    pad.horn = true;
    pc_map_gamepad(&out, &pad);
    CHECK(out.horn);
    pc_combine_controls(&out, &keys, &out);
    CHECK(out.horn);
}

/* The left stick walks any way, past its dead zone, and sprints. */
static void test_walk(void)
{
    PC_GAMEPAD_STATE pad = {0};
    PC_CONTROLS keys = {.walk_y = 1.0f}, out;

    pad.walk_x = 0.1f;
    pc_map_gamepad(&out, &pad);
    CHECK(out.walk_x == 0.0f && !out.sprint);
    pad.walk_x = -1.0f;
    pad.sprint = true;
    pc_map_gamepad(&out, &pad);
    CHECK(out.walk_x < -0.99f && out.walk_y == 0.0f && out.sprint);
    CHECK(out.throttle == 0.0f);
    pc_combine_controls(&out, &keys, &out);
    CHECK(out.sprint && (out.walk_x != 0.0f) != (out.walk_y != 0.0f));
}

int main(void)
{
    test_walk();
    test_horn();
    test_zoom();
    test_dead_zone();
    test_response_curve();
    test_combine();
    test_gamepad();

    return report();
}
