/* What can be focused and clicked in each of the menu's windows. */
#include "menu_internal.h"

/* The entries on the glass, their rectangles those of the red tag. */
static const _PC_ITEM main_items[] = {
    {56, 169, 90, 29, ACT_PLAY, "PLAY"},
    {151, 169, 90, 29, ACT_OPTIONS, "OPTIONS"},
    {248, 169, 90, 29, ACT_CONTROLS, "CONTROLS"},
#ifndef __EMSCRIPTEN__ /* a page cannot be quit */
    {337, 169, 90, 29, ACT_QUIT, "QUIT"},
#endif
};

static const _PC_ITEM option_items[] = {
    {60, 132, 80, 20, ACT_MASTER, "MASTER"},
    {60, 159, 80, 20, ACT_ENGINES, "ENGINES"},
    {60, 186, 80, 20, ACT_EFFECTS, "EFFECTS"},
    {283, 130, 152, 20, ACT_SPEED, "SPEED"},
    {283, 169, 152, 20, ACT_SOUND, "SOUND"},
#ifndef __EMSCRIPTEN__ /* the browser has its own fullscreen */
    {283, 208, 152, 20, ACT_SCREEN, "SCREEN"},
#endif
    {60, 250, 113, 20, ACT_CONTROLS, "CONTROLS"},
    {60, 277, 113, 20, ACT_BACK, "BACK"},
};

static const _PC_ITEM control_items[] = {
    {60, 274, 113, 20, ACT_BACK, "BACK"},
    {323, 274, 104, 20, ACT_DEFAULT, "DEFAULT"},
};

static const _PC_ITEM pause_items[] = {
    {182, 130, 117, 20, ACT_RESUME, "RESUME"},
    {182, 164, 117, 20, ACT_OPTIONS, "OPTIONS"},
    {182, 199, 117, 20, ACT_CONTROLS, "CONTROLS"},
    {182, 233, 117, 20, ACT_MAIN_MENU, "MAIN MENU"},
};

static const _PC_ITEM quit_items[] = {
    {138, 194, 90, 20, ACT_YES, "YES"},
    {252, 194, 90, 20, ACT_NO, "NO"},
};

#define LIST(items) {items, sizeof(items) / sizeof(items[0])}

const _PC_ITEM *_pc_get_menu_items(PC_MENU_WINDOW window, int *count)
{
    static const struct {
        const _PC_ITEM *items;
        int count;
    } windows[PC_MENU_QUIT + 1] = {
        {NULL, 0},           LIST(main_items),  LIST(option_items),
        LIST(control_items), LIST(pause_items), LIST(quit_items)};

    *count = windows[window].count;
    return windows[window].items;
}
