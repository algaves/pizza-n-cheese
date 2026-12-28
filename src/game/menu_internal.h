#ifndef _PC_MENU_INTERNAL_H
#define _PC_MENU_INTERNAL_H

/*
 * The menu's windows. A window is lines in the format of
 * docs/plans/interface.md, "The windows": its fixed ones (menu_layouts.c) and
 * those of what changes (menu_lines.c, menu_controls.c), composed by
 * menu_compose.c. menu_items.c has what can be focused and clicked.
 */

#include <string.h>

#include "pc/bindings.h"
#include "pc/system.h"

#include "start_internal.h"
#include "ui_internal.h"

typedef enum _PC_ACTION {
    ACT_PLAY,
    ACT_OPTIONS,
    ACT_CONTROLS,
    ACT_QUIT, /* asks */
    ACT_RESUME,
    ACT_MAIN_MENU,
    ACT_YES,
    ACT_NO,
    ACT_BACK,
    ACT_DEFAULT, /* the controls' */
    ACT_MASTER, /* the three volumes, in the order of PC_MENU.quieter */
    ACT_ENGINES,
    ACT_EFFECTS,
    ACT_SPEED, /* these three have two keys, the left one and the right */
    ACT_SOUND,
    ACT_SCREEN
} _PC_ACTION;

typedef struct _PC_ITEM {
    short left, top, width, height; /* in dots, of the 480 x 360 */
    _PC_ACTION action;
    const char *label;
} _PC_ITEM;

/* The window's entries, in the order that the keys move through them. */
const _PC_ITEM *_pc_get_menu_items(PC_MENU_WINDOW window, int *count);

#define _PC_CONTROL_ROWS 14
#define _PC_CONTROL_SHOWN 7

/* The words' colours, as the lines write them. */
#define IVORY "#FFF4DC"
#define ON_LIT "#5A1206"
#define ON_CREAM "#342A2E"
#define ON_GLASS "#3A1604"

/* The controls' arrow keys: at the top of the list, and at its foot. */
#define _PC_ARROW_X 417
#define _PC_ARROW_UP 83
#define _PC_ARROW_DOWN 242

/* menu_input.c: a key, and what the entries do, for menu_click.c too. */
void _pc_press_menu(PC_DRIVE_SCENE *scene, int key);
void _pc_click_menu(PC_DRIVE_SCENE *scene, float x, float y);
void _pc_accept_menu(PC_DRIVE_SCENE *scene, _PC_ACTION action);
/* A volume or a choice of two, down or left (-1), or up or right (1). */
void _pc_change_menu(PC_DRIVE_SCENE *scene, _PC_ACTION action, int way);
void _pc_focus_menu(PC_MENU *menu, int focus);
void _pc_scroll_menu(PC_MENU *menu, int by);

/* menu_rows.c */
void _pc_press_controls(PC_DRIVE_SCENE *scene, int key);
void _pc_click_controls(PC_MENU *menu, float x, float y);

/* menu_controls.c: the binding of a row's first or second key, or -1. */
int _pc_get_row_binding(int row, int side);
int _pc_get_row_top(int shown); /* in dots, of the rows in sight */
int _pc_get_second_cap(int row);

/* What the pieces are put on, in dots, and the words, over the window. */
typedef struct _PC_COMPOSING {
    PC_MENU *menu;
    PC_IMAGE *dots, *out;
    _PC_DOTS d;
    char rules[4096];
} _PC_COMPOSING;

/* A line that draws pieces, on c->dots. */
void _pc_put_pieces(_PC_COMPOSING *c, const char *line);

/* The lines being written: more than fit are dropped. */
typedef struct _PC_LINES {
    char text[8192];
    size_t length;
} _PC_LINES;

void _pc_add_line(_PC_LINES *lines, const char *format, ...);

/* What a row of the controls shows for the gamepad. */
typedef enum _PC_PAD {
    PAD_BOUND,   /* the button that its binding has */
    PAD_NONE,
    PAD_TRIGGER, /* the word is its side */
    PAD_STICK,   /* the word is its side */
    PAD_BUTTON   /* START */
} _PC_PAD;

/* menu_pads.c: that column, its row's top at y. */
void _pc_add_pad(_PC_LINES *lines, _PC_PAD pad, int binding, const char *word,
                 int y);


void _pc_add_key(_PC_LINES *lines, int left, int top, int width, bool lit,
                 const char *label);
void _pc_add_focus(_PC_LINES *lines, int left, int top, int width);
/* The name of a binding's key, cut to size - 1 letters, its middle at (x, y). */
void _pc_add_hint(_PC_LINES *lines, double x, double y, PC_BINDING binding,
                  size_t size);
/* A piece by its middle, d dots from (x, y) at the angle a, in degrees. */
void _pc_add_around(_PC_LINES *lines, const char *piece, int x, int y,
                    double d, double a, int frame);
/* The knob's dimple and red mark, its middle at (x, y). */
void _pc_add_pointing(_PC_LINES *lines, int x, int y, double angle);
void _pc_write_options(_PC_LINES *lines, const PC_DRIVE_SCENE *scene);

extern const char *const _pc_menu_layouts[PC_MENU_QUIT + 1];
/* What of the window changes: focus, values and scroll. */
void _pc_write_menu(_PC_LINES *lines, const PC_DRIVE_SCENE *scene,
                    PC_MENU_WINDOW window);
void _pc_write_controls(_PC_LINES *lines, const PC_MENU *menu);

/* A piece of assets/ui, loaded once; NULL if there is none so named. */
PC_IMAGE *_pc_get_menu_piece(PC_MENU *menu, const char *name);
/* A "text", "sign", "stamped", "logo" or "mark" line, over the window's pixels. */
void _pc_put_words(PC_MENU *menu, PC_IMAGE *target, _PC_DOTS d,
                   const char *line);

/*
 * The window composed for one of this size in pixels; NULL on failure. It
 * loads the pieces that it needs into scene->menu.
 */
PC_IMAGE *_pc_compose_menu(PC_DRIVE_SCENE *scene, int width, int height);

#endif
