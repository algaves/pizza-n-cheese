/*
 * What of each window never changes, as docs/plans/interface.md, "The
 * windows", writes it. More lines than there: "bulbs left top width height
 * nameplate", "rivets left top width height" and "tile piece left top width
 * height".
 */
#include "menu_internal.h"

#define MAIN_MENU \
    "dim 128\n" \
    "logo 133.1 3.75 213.8 120\n" \
    "shadow 30 134 420 222\n" \
    "window 30 129 420 222\n" \
    "bulbs 30 129 420 222 0\n" \
    "well 59 157 363 65\n" \
    "glass 59 157 363 65\n" \
    "ticks 90 217 61 5\n" \
    "well 61 240 83 78\n" \
    "bar 64 242 78 6\n" \
    "bar 64 248 78 6\n" \
    "bar 64 254 78 6\n" \
    "bar 64 260 78 6\n" \
    "bar 64 267 78 6\n" \
    "bar 64 273 78 6\n" \
    "bar 64 279 78 6\n" \
    "bar 64 285 78 6\n" \
    "bar 64 292 78 6\n" \
    "bar 64 298 78 6\n" \
    "bar 64 304 78 6\n" \
    "bar 64 310 78 6\n" \
    "knob 194 234\n" \
    "arrow_left_ivory 170 275 12 12\n" \
    "arrow_right_ivory 298 275 12 12\n" \
    "text 174.8 303 m #FFF4DC A\n" \
    "text 305.2 303 m #FFF4DC D\n" \
    "screw 158 240 6 6\n" \
    "screw 317 240 6 6\n" \
    "screw 158 315 6 6\n" \
    "screw 317 315 6 6\n" \
    "text 376.5 243 m #FFF4DC SELECT\n" \
    "key 335 253 84 20\n" \
    "text 376.5 262.1 m #342A2E ENTER\n" \
    "text 376.5 289.5 m #FFF4DC BACK\n" \
    "key 335 299 84 20\n" \
    "text 376.5 308.6 m #342A2E ESC\n"

#define OPTIONS \
    "dim 158\n" \
    "shadow 15 41 450 288\n" \
    "window 15 36 450 288\n" \
    "bulbs 15 36 450 288 123\n" \
    "plate 179 36 123 24\n" \
    "sign 240 48 m 15.3 #A8160E OPTIONS\n" \
    "well 44 64 393 41\n" \
    "glass 44 64 393 41\n" \
    "ticks 178 100 51 4\n" \
    "text 178.5 77.25 m #3A1604 0\n" \
    "text 218.5 77.25 m #3A1604 2\n" \
    "text 258.5 77.25 m #3A1604 4\n" \
    "text 298.5 77.25 m #3A1604 6\n" \
    "text 338.5 77.25 m #3A1604 8\n" \
    "text 378.5 77.25 m #3A1604 10\n" \
    "readout 404 71 27 27\n" \
    "text 99.75 121.5 m #FFF4DC VOLUME\n" \
    "text 172.5 219 m #FFF4DC 0\n" \
    "text 261.8 219 m #FFF4DC 10\n" \
    "text 358.5 121.5 m #FFF4DC SPEED\n" \
    "line 283 119 45 5\n" \
    "line 389 119 45 5\n" \
    "text 358.5 160.5 m #FFF4DC SOUND\n" \
    "line 283 158 42 5\n" \
    "line 392 158 42 5\n" \
    "line 44 238 393 5\n" \
    "cap 187 250 23 20\n" \
    "text 198 258.8 m #FFF4DC W\n" \
    "cap 213 250 23 20\n" \
    "text 224.2 258.8 m #FFF4DC S\n" \
    "text 241.5 259.5 l #FFF4DC MOVE\n" \
    "cap 187 277 23 20\n" \
    "text 198 285.8 m #FFF4DC A\n" \
    "cap 213 277 23 20\n" \
    "text 224.2 285.8 m #FFF4DC D\n" \
    "text 241.5 286.5 l #FFF4DC CHANGE\n" \
    "well 327 251 107 45\n" \
    "bar 329 252 102 6\n" \
    "bar 329 258 102 6\n" \
    "bar 329 264 102 6\n" \
    "bar 329 270 102 6\n" \
    "bar 329 276 102 6\n" \
    "bar 329 282 102 6\n" \
    "bar 329 288 102 6\n"

#define CONTROLS \
    "dim 158\n" \
    "shadow 15 41 450 288\n" \
    "window 15 36 450 288\n" \
    "bulbs 15 36 450 288 123\n" \
    "plate 179 36 123 24\n" \
    "sign 240 48 m 15.3 #A8160E CONTROLS\n" \
    "text 60 72 l #FFB930 ACTION\n" \
    "text 187.5 72 l #FFB930 KEYBOARD\n" \
    "text 303 72 l #FFB930 GAMEPAD\n" \
    "well 47 84 363 177\n" \
    "key 417 83 20 20\n" \
    "arrow_up 421 87 12 12\n" \
    "groove_v 421 108 11 129\n" \
    "key 417 242 20 20\n" \
    "arrow_down 421 246 12 12\n" \
    "cap 195 274 30 20\n" \
    "text 210 283.5 m #FFF4DC W\n" \
    "cap 223 274 24 20\n" \
    "text 234.8 283.5 m #FFF4DC S\n" \
    "text 250.5 284.2 l #FFF4DC SCROLL\n" \
    "cap 323 274 44 20\n" \
    "text 345 283.5 m #FFF4DC ESC\n" \
    "text 367.5 284.2 l #FFF4DC BACK\n"

#define PAUSE \
    "dim 102\n" \
    "shadow 150 71 180 228\n" \
    "tin 150 66 180 228\n" \
    "tile brushed 167 83 147 195\n" \
    "rivets 150 66 180 228\n" \
    "stamped 240 100.5 m 24 PAUSE\n"

#define QUIT \
    "dim 140\n" \
    "shadow 105 117 270 135\n" \
    "tin 105 113 270 135\n" \
    "tile brushed 122 129 237 102\n" \
    "rivets 105 113 270 135\n" \
    "stamped 240 157.5 m 21 QUIT THE GAME?\n"

const char *const _pc_menu_layouts[PC_MENU_QUIT + 1] = {
    "", MAIN_MENU, OPTIONS, CONTROLS, PAUSE, QUIT};
