# The interface: its pieces and how the game composes them

67 pieces, two portraits, one lettering and the logo make every menu, window and
input. No picture belongs to one window, and no piece has a word on it. The style
is in `DESIGN.md`, "Interface". "Courier" is `start_window.c`, the others are
`menu_*.c` (see "In the game").

| File | What it is |
|---|---|
| `assets/ui/<piece>.png` | The pieces, in dots |
| `assets/ui/pieces.txt` | `name width height outset_x outset_y left top right bottom middle frames`, in dots |
| `assets/ui/portrait_woman.png`, `portrait_man.png` | The couriers, 96 x 108 dots, clear around them |
| `assets/ui/logo.png` | The logo, 1140 x 640, to be reduced |
| `assets/fonts/tactical_*` | The words, as they are |
| `assets/fonts/sign_112.png`, `.txt` | The serif of nameplates, glass and pop-ups, to be reduced |
| `art/render_interface.py`, `render_portraits.py`, `make_sign_font.py` | Make them |

## Two resolutions

- **Pieces are in dots**, on a screen of 480 x 360 dots, enlarged `k` times without
  filtering: `k = max(1, min(width / 480, height / 360))`, with whole division.
- **Words and logo are in the window's own pixels** and are never enlarged.
- **The street behind is the game's, as always**, with one dark colour over it.

The 480 x 360 dots go in the middle of the window, `(width / k - 480) / 2` and
`(height / k - 360) / 2` dots from its corner, again with whole division. There
are no black margins: what is left is the street.

| Window | `k` | The interface takes | Tactical | Serif at 21 dots |
|---|---|---|---|---|
| 640 x 480 | 1 | 75% of the height | 16 | 21 px |
| 1280 x 720 | 2 | all | 25 | 42 px |
| 1280 x 960 | 2 | 75% | 25 | 42 px |
| 1920 x 1080 | 3 | all | 25 | 63 px |
| 2560 x 1440 | 4 | all | 25 | 84 px |

From `k = 3` on, Tactical 25 looks smaller in its keys than at 2, though it can be
read. A size of 37 for `k = 3` and one of 50 for `k = 4` would keep the proportion,
if the pack has them.

## The order of drawing

For each window, from the back:

1. The dark colour (18, 12, 34) over all that is behind, with the layout's alpha.
2. The window's pieces, in the layout's order.
3. Its words, and the logo.

A pop-up over a menu does the three again over all of it, the menu's words included.

**How.** Compose step 2 once in a `PC_IMAGE` of the window's size in dots, clear at
first, and enlarge it `k` times by repeating pixels into an image that becomes the
texture; then it is one copy at its own size. Do it again only when something changes (the
focus, a value, a blinking caret, the window's size), never each frame. This needs
no new way of drawing: textures are filtered linearly (`src/drawable/texture.c`),
so a small picture must not be enlarged by the renderer. The CPU renderer pays only
for one blended copy.

Words change nothing in that texture: draw them each frame with
`pc_draw_font_text`. A font's middle is that of its "H".

## Drawing a piece

- `outset` is how far a picture reaches past the piece on each side. A key of 80 x 20
  is drawn 86 x 26, 3 dots up and left.
- With slices, the parts at the edges stay as they are. `repeat`: what is between
  them is copied again and again from its start and cut at the end (4 dots, the
  dither's period). `rows`: the same across, but when taller its rows are spread,
  row `i * rows / height`, for they shade from top to bottom. No filtering.
- Without slices it has one size. Never turn, mirror or stretch it.
- With frames, they are beside each other, turned from -135 to 135 degrees. The
  middle of a frame is its dot `(width / 2, height / 2)`, with whole division.
- All states of a piece have the same size and middle: swap the picture.

## Putting them together

All in dots.

- **Window:** `shadow` of the window's size, 5 dots lower; `window`; the bulbs, `glow`
  and over it `bulb_on`. The plate begins 20 dots in.
- **Bulbs:** on a line 10.5 dots in from the edge, with corners of 10.5. As many as
  fit nearest 24 dots apart, an even number, from the middle of the top; none behind
  the nameplate, that is, within half its width + 8 of the middle.
- **Nameplate:** `plate`, 21 dots high, its middle 12 under the window's top. The word
  in the serif, 15 dots.
- **Pop-up window:** `shadow`, `tin`, then `brushed` repeated over the face from 16
  dots in, and `rivet`s 8 dots in from the edge: one in each corner (9 in) and the
  rest about 45 apart. The title is stamped: the serif three times, (96, 96, 98) up
  and (236, 236, 234) down by `1 / (0.75 k)` dots, and (30, 28, 32) in its place.
- **Glass:** `well` and `glass` of the same size. `tick` each fifth and `tick_short`,
  a whole number of dots apart, their feet on a line. Then `needle`, `tag` behind the
  entry in focus, and the words.
- **Speaker:** `well`, and a `bar` 4 dots narrower about each 6.
- **Key:** 20 dots high. The word 0.4 dots above the middle, 0.4 below when pressed,
  in the middle when lit. An arrow button is a key of 20 x 20 with an `arrow_*`.
- **Focus:** `focus` of the size of what it surrounds: a key in any state, a field, a
  slider, a knob. In a list or on the glass, `tag` instead.
- **Knob:** `knob`, 93 x 93: its middle is the dot (46, 46). From that dot, at the angle
  `a`: `dimple` 24 out and `mark` 38.25 out, at `(d sin a, -d cos a)`, each axis
  rounded to the nearest dot, a half up. A value of 0 to 10 is `-135 + 27 v`, in halves:
  frame `2 v` of `mark`. The scale, under the knob, is `scale` for 0, 5 and 10, 50.25 out, and
  `scale_short` for the others, 49.05 out, frame `v`; with `_on` up to the value.
- **Slider:** `groove`, `fill` (3 dots high) from 3 in to the handle, `handle`.
  **Scrollbar:** `groove_v` and `thumb`.
- **Text field:** `field`, the text in amber, `caret` after it, on and off each half
  second. **Lamp:** when on, `glow` under `lamp_on`.
- **Keyboard and gamepad:** `cap*`, 20 dots high and at least 21 wide, or the word + 12,
  with the word 0.75 above the middle unless pressed. A face button is shown by its
  place: `pad_face` with `pad_face_on` 6 dots from its middle. Sticks, triggers and
  shoulders get L or R from the game.
- **Portrait:** `well` of 96 x 108; if chosen, `glass` in it; the portrait; if not, (12, 10,
  18) with alpha 130 over it.
- **Disabled:** only the key has a picture. For the rest use the "off" one and write
  the words in grey (150, 144, 138).

## Memory

The pieces take 0.25 MB. The composed texture of a window takes 4 bytes for each of
its pixels, enlarged: 3.7 MB for a menu that fills 1280 x 720. The logo and the serif
are only needed reduced: 0.4 and 0.5 MB at `k = 2`.

## Choosing the courier

Shown when the game opens. WOMAN is chosen at first. A and D, the arrows or the stick
move the focus, and what has the focus is chosen: its key and lamp are lit and its
portrait has light behind it. ENTER, or the gamepad's lower face button, starts. The
one chosen says which sprites the player has on foot: `courier_woman_free` or
`courier_man_free`, and with the box `courier_woman` or `courier_man`.

## In the game

The game opens on the main menu. PLAY goes to the courier's window the first
time, and later back to the drive as it was. In play Esc, P or Start pause.

| | Keyboard | Gamepad |
|---|---|---|
| Move | W, S, A, D, arrows | cross, left stick |
| Accept | Enter | lower face button |
| Back (main menu: ask to quit) | Esc, Backspace | right face button |
| Pause and resume | Esc, P | Start |

**Rebinding** (CONTROLS): up and down move the focus along the rows (its row has the
`tag`), left and right between the two keys of STEER and ZOOM. Enter or a click on a
row makes its cap show `...`: the next key, or button where the row has one, is
bound, and whoever had it gets the old one. Esc, Start or a click cancels, and so does any button where only a key goes. The last
stop holds BACK and DEFAULT, which takes the place of the drawn ESC BACK hint. The
window keys (Enter, Esc, Backspace, arrows, Start, directional pad, F11) and the
sticks and triggers are fixed. Letters shown for moving or choosing follow the
bindings (`pc/bindings.h`); the desktop keeps them in `controls.txt`.

Differences from the layouts below: SOUND is ON or OFF, as there is no retro
sound set; the controls' list has 14 rows (run, repair, sound, sail, units,
pause and full screen after those drawn); the words are composed into the
window's picture. On the web there is no QUIT and no SCREEN. The options are not
saved.

## The windows

In dots from the corner of the 480 x 360, in the order of drawing, but words after
all pieces. As shown in the pictures: which key is lit or has the focus, and the
values, are the game's.

- `<piece> left top width height`, without the outset
- `ticks first foot count step`, `knob left top`
- `text x y side colour WORDS` in Tactical, `sign x y side size colour WORDS` and
  `stamped x y side size WORDS` in the serif: `y` is the middle of the capitals, and
  `x` the middle (`m`), left (`l`) or right (`r`)
- `logo left top width height`; `dim alpha` of 255

Bulbs, rivets and what a knob is made of follow from the rules above.

### Main menu

```
dim 128
logo 133.1 3.75 213.8 120
shadow 30 134 420 222
window 30 129 420 222
well 59 157 363 65
glass 59 157 363 65
ticks 90 217 61 5
needle 188 159 15 62
tag 151 169 90 29
text 100.5 183.8 m #3A1604 PLAY
text 195.5 183.8 m #FFFFFF OPTIONS
text 292.5 183.8 m #3A1604 CONTROLS
text 381 183.8 m #3A1604 QUIT
well 61 240 83 78
bar 64 242 78 6
bar 64 248 78 6
bar 64 254 78 6
bar 64 260 78 6
bar 64 267 78 6
bar 64 273 78 6
bar 64 279 78 6
bar 64 285 78 6
bar 64 292 78 6
bar 64 298 78 6
bar 64 304 78 6
bar 64 310 78 6
knob 194 234
arrow_left_ivory 170 275 12 12
arrow_right_ivory 298 275 12 12
text 174.8 303 m #FFF4DC A
text 305.2 303 m #FFF4DC D
screw 158 240 6 6
screw 317 240 6 6
screw 158 315 6 6
screw 317 315 6 6
text 376.5 243 m #FFF4DC SELECT
key 335 253 84 20
text 376.5 262.1 m #342A2E ENTER
text 376.5 289.5 m #FFF4DC BACK
key 335 299 84 20
text 376.5 308.6 m #342A2E ESC
```

### Options

```
dim 158
shadow 15 41 450 288
window 15 36 450 288
plate 179 36 123 24
sign 240 48 m 15.3 #A8160E OPTIONS
well 44 64 393 41
glass 44 64 393 41
sign 55.5 84.75 l 21 #3A1604 ENGINES
ticks 178 100 51 4
text 178.5 77.25 m #3A1604 0
text 218.5 77.25 m #3A1604 2
text 258.5 77.25 m #3A1604 4
text 298.5 77.25 m #3A1604 6
text 338.5 77.25 m #3A1604 8
text 378.5 77.25 m #3A1604 10
needle 271 66 15 38
readout 404 71 27 27
sign 417 84.75 m 21 #FFB930 5
text 99.75 121.5 m #FFF4DC VOLUME
lamp_off 44 136 11 11
key 60 132 80 20
text 99.75 141.4 m #342A2E MASTER
lamp_on 44 163 11 11
key_lit 60 159 80 20
text 99.75 168.8 m #5A1206 ENGINES
lamp_off 44 190 11 11
key 60 186 80 20
text 99.75 195.4 m #342A2E EFFECTS
focus 60 159 80 20
pointer 149 159 20 20
knob 169 128 scale
text 172.5 219 m #FFF4DC 0
text 261.8 219 m #FFF4DC 10
text 358.5 121.5 m #FFF4DC SPEED
line 283 119 45 5
line 389 119 45 5
key_lit 283 130 74 20
text 319.5 140.2 m #5A1206 KM/H
key 361 130 74 20
text 397.5 139.9 m #342A2E MPH
text 358.5 160.5 m #FFF4DC SOUND
line 283 158 42 5
line 392 158 42 5
key 283 169 74 20
text 319.5 178.9 m #342A2E MODERN
key_lit 361 169 74 20
text 397.5 179.2 m #5A1206 RETRO
text 358.5 199.5 m #FFF4DC SCREEN
line 283 197 39 5
line 395 197 39 5
key_lit 283 208 74 20
text 319.5 218.2 m #5A1206 WINDOW
key 361 208 74 20
text 397.5 217.9 m #342A2E FULL
line 44 238 393 5
key 60 250 113 20
text 116.2 259.1 m #342A2E CONTROLS
key 60 277 113 20
text 116.2 286.1 m #342A2E BACK
cap 187 250 23 20
text 198 258.8 m #FFF4DC W
cap 213 250 23 20
text 224.2 258.8 m #FFF4DC S
text 241.5 259.5 l #FFF4DC MOVE
cap 187 277 23 20
text 198 285.8 m #FFF4DC A
cap 213 277 23 20
text 224.2 285.8 m #FFF4DC D
text 241.5 286.5 l #FFF4DC CHANGE
well 327 251 107 45
bar 329 252 102 6
bar 329 258 102 6
bar 329 264 102 6
bar 329 270 102 6
bar 329 276 102 6
bar 329 282 102 6
bar 329 288 102 6
```

### Controls

```
dim 158
shadow 15 41 450 288
window 15 36 450 288
plate 179 36 123 24
sign 240 48 m 15.3 #A8160E CONTROLS
text 60 72 l #FFB930 ACTION
text 187.5 72 l #FFB930 KEYBOARD
text 303 72 l #FFB930 GAMEPAD
well 47 84 363 177
row 50 87 357 23
text 60 98.25 l #FFF4DC ACCELERATE
cap 188 88 21 20
text 198 97.5 m #FFF4DC W
pad_trigger 305 87 21 23
text 315 97.5 m #FFF4DC R
row 50 112 357 23
text 60 123 l #FFF4DC BRAKE, BACK
cap 188 113 21 20
text 198 122.2 m #FFF4DC S
pad_trigger 305 112 21 23
text 315 122.2 m #FFF4DC L
row 50 136 357 23
text 60 147.8 l #FFF4DC STEER
cap 188 138 21 20
text 198 147 m #FFF4DC A
cap 213 138 21 20
text 223.5 147 m #FFF4DC D
pad_stick 303 136 24 24
text 315 147.8 m #FFF4DC L
row 50 161 357 23
text 60 172.5 l #FFF4DC HANDBRAKE
cap 188 163 54 20
text 214.5 171.8 m #FFF4DC SPACE
pad_face 303 161 24 24
pad_face_on 311 174 9 9
pad_shoulder 335 164 30 18
text 349.5 172.5 m #FFF4DC R
row 50 186 357 23
text 60 197.2 l #FFF4DC HORN
cap 188 187 21 20
text 198 196.5 m #FFF4DC H
pad_stick 303 185 24 24
text 315 197.2 m #FFF4DC L
text 333 197.2 l #FFF4DC PRESS
row 50 211 357 23
text 60 222 l #FFF4DC ZOOM
cap 188 212 21 20
text 198 221.2 m #FFF4DC Q
cap 213 212 21 20
text 223.5 221.2 m #FFF4DC E
pad_stick 303 210 24 24
text 315 222 m #FFF4DC R
row 50 235 357 23
text 60 246.8 l #FFF4DC BOAT ON, OFF
cap 188 237 21 20
text 198 246 m #FFF4DC F
pad_face 303 235 24 24
pad_face_on 311 236 9 9
key 417 83 20 20
arrow_up 421 87 12 12
groove_v 421 108 11 129
thumb 423 110 8 75
key 417 242 20 20
arrow_down 421 246 12 12
key 60 274 113 20
text 116.2 283.9 m #342A2E BACK
focus 60 274 113 20
cap 195 274 30 20
text 210 283.5 m #FFF4DC W
cap 223 274 24 20
text 234.8 283.5 m #FFF4DC S
text 250.5 284.2 l #FFF4DC SCROLL
cap 323 274 44 20
text 345 283.5 m #FFF4DC ESC
text 367.5 284.2 l #FFF4DC BACK
```

### Courier

```
dim 158
shadow 63 38 354 294
window 63 33 354 294
plate 128 33 225 24
sign 240 45 m 15.3 #A8160E CHOOSE YOUR COURIER
portrait_woman 122 77 96 108
lamp_on 110 206 11 11
key_lit 134 202 87 20
text 177 211.5 m #5A1206 WOMAN
portrait_man 263 77 96 108
lamp_off 251 206 11 11
key 275 202 87 20
text 318 211.1 m #342A2E MAN
focus 134 202 87 20
line 92 241 297 5
cap 116 262 23 20
text 127.5 270.8 m #FFF4DC A
cap 142 262 23 20
text 153.8 270.8 m #FFF4DC D
text 171 271.5 l #FFF4DC CHOOSE
cap 257 262 54 20
text 283.5 270.8 m #FFF4DC ENTER
text 316.5 271.5 l #FFF4DC START
```

### Quit

```
(the main menu)
dim 140
shadow 105 117 270 135
tin 105 113 270 135
brushed 122 129 237 102
stamped 240 157.5 m 21 QUIT THE GAME?
key 138 194 90 20
text 183 203.6 m #342A2E YES
key 252 194 90 20
text 297 203.6 m #342A2E NO
focus 252 194 90 20
```

### Pause

```
dim 102
shadow 150 71 180 228
tin 150 66 180 228
brushed 167 83 147 195
stamped 240 100.5 m 24 PAUSE
key 182 130 117 20
text 240 139.1 m #342A2E RESUME
key 182 164 117 20
text 240 173.6 m #342A2E OPTIONS
key 182 199 117 20
text 240 208.1 m #342A2E CONTROLS
key 182 233 117 20
text 240 242.6 m #342A2E MAIN MENU
focus 182 130 117 20
```

## Pieces

| Piece | What it is | Size of a frame | Outset | Slices: left, top, right, bottom | Middle |
|---|---|---|---|---|---|
| `window` | Window: marquee frame and dark plate, bulbs apart | 84 x 84 | 5, 5 | 40, 40, 40, 40 | repeat |
| `tin` | Pop-up window: bare tin, rivets apart | 56 x 91 | 5, 5 | 26, 26, 26, 26 | rows |
| `rivet` | Rivet of a tin window | 8 x 8 | 0, 0 | - | - |
| `brushed` | Brush lines over bare tin, repeated, never stretched | 48 x 48 | 0, 0 | - | - |
| `shadow` | Soft shadow under a window, 5 dots lower | 88 x 88 | 18, 18 | 42, 42, 42, 42 | repeat |
| `bulb_off` | Bulb, out | 9 x 9 | 0, 0 | - | - |
| `bulb_on` | Bulb, lit | 9 x 9 | 0, 0 | - | - |
| `glow` | Glow under a lit bulb or lamp | 24 x 24 | 0, 0 | - | - |
| `plate` | Blank nameplate in the top rail | 42 x 24 | 2, 0 | 19, 0, 19, 0 | repeat |
| `panel` | Raised plate for a group of controls | 26 x 34 | 2, 2 | 11, 11, 11, 11 | rows |
| `well` | Chrome lip round a dark well: glass, list, speaker | 26 x 26 | 3, 3 | 11, 11, 11, 11 | repeat |
| `bar` | Bar of the speaker | 16 x 6 | 0, 0 | 6, 0, 6, 0 | repeat |
| `line` | Dividing line | 10 x 5 | 0, 0 | 3, 0, 3, 0 | repeat |
| `screw` | Screw | 6 x 6 | 0, 0 | - | - |
| `glass` | Lit tuning glass, inside a well | 64 x 37 | 0, 0 | 30, 15, 30, 18 | repeat |
| `readout` | Dark window for a number on the glass | 16 x 16 | 0, 0 | 6, 6, 6, 6 | repeat |
| `tick` | Long tick of the glass | 3 x 11 | 0, 0 | - | - |
| `tick_short` | Short tick of the glass | 3 x 8 | 0, 0 | - | - |
| `needle` | Needle of the glass | 15 x 36 | 0, 2 | 0, 16, 0, 16 | repeat |
| `tag` | Red plate behind the entry or list row in focus | 30 x 33 | 2, 2 | 13, 13, 13, 13 | rows |
| `knob` | Knob's body in its seat | 93 x 93 | 0, 0 | - | - |
| `dimple` | Finger's dimple, 24 dots from the knob's middle | 23 x 23 | 0, 0 | - | - |
| `mark` | Red mark, 21 frames | 13 x 13 | 0, 0 | - | - |
| `scale` | Long tick round the knob, 11 frames | 11 x 11 | 0, 0 | - | - |
| `scale_on` | The same, up to the value | 11 x 11 | 0, 0 | - | - |
| `scale_short` | Short tick round the knob, 11 frames | 9 x 9 | 0, 0 | - | - |
| `scale_short_on` | The same, up to the value | 9 x 9 | 0, 0 | - | - |
| `key` | Push key | 22 x 26 | 3, 3 | 9, 9, 9, 9 | rows |
| `key_pressed` | Push key | 22 x 26 | 3, 3 | 9, 9, 9, 9 | rows |
| `key_lit` | Push key | 22 x 26 | 3, 3 | 9, 9, 9, 9 | rows |
| `key_disabled` | Push key | 22 x 26 | 3, 3 | 9, 9, 9, 9 | rows |
| `focus` | White ring round whatever has the focus | 28 x 28 | 6, 6 | 12, 12, 12, 12 | repeat |
| `pointer` | Yellow pointer: from the key in focus to its knob | 20 x 20 | 0, 0 | - | - |
| `arrow_left` | Arrow, on a square key | 12 x 12 | 0, 0 | - | - |
| `arrow_left_ivory` | Arrow, on the dark plate | 12 x 12 | 0, 0 | - | - |
| `arrow_right` | Arrow, on a square key | 12 x 12 | 0, 0 | - | - |
| `arrow_right_ivory` | Arrow, on the dark plate | 12 x 12 | 0, 0 | - | - |
| `arrow_up` | Arrow, on a square key | 12 x 12 | 0, 0 | - | - |
| `arrow_up_ivory` | Arrow, on the dark plate | 12 x 12 | 0, 0 | - | - |
| `arrow_down` | Arrow, on a square key | 12 x 12 | 0, 0 | - | - |
| `arrow_down_ivory` | Arrow, on the dark plate | 12 x 12 | 0, 0 | - | - |
| `lamp_off` | Pilot lamp | 11 x 11 | 0, 0 | - | - |
| `toggle_off` | Toggle switch | 36 x 20 | 0, 0 | - | - |
| `check_off` | Checkbox | 17 x 17 | 0, 0 | - | - |
| `lamp_on` | Pilot lamp | 11 x 11 | 0, 0 | - | - |
| `toggle_on` | Toggle switch | 36 x 20 | 0, 0 | - | - |
| `check_on` | Checkbox | 17 x 17 | 0, 0 | - | - |
| `groove` | Slider's track | 20 x 11 | 2, 0 | 8, 0, 8, 0 | repeat |
| `fill` | Lit part of the slider's track | 18 x 6 | 2, 0 | 7, 0, 7, 0 | repeat |
| `handle` | Slider's handle | 15 x 23 | 0, 0 | - | - |
| `groove_v` | Scrollbar's track | 11 x 20 | 0, 2 | 0, 8, 0, 8 | repeat |
| `thumb` | Scrollbar's thumb | 8 x 18 | 0, 2 | 0, 7, 0, 7 | repeat |
| `field` | Text field | 22 x 22 | 3, 3 | 9, 9, 9, 9 | repeat |
| `caret` | Caret of the text field; blinks | 3 x 14 | 0, 2 | 0, 5, 0, 5 | repeat |
| `row` | List row; in focus use `tag` | 20 x 25 | 2, 2 | 8, 8, 8, 8 | rows |
| `cap` | Blank keyboard key | 26 x 26 | 3, 3 | 11, 9, 11, 11 | rows |
| `pad_button` | Blank gamepad button | 23 x 23 | 0, 0 | - | - |
| `cap_pressed` | Blank keyboard key | 26 x 26 | 3, 3 | 11, 9, 11, 11 | rows |
| `pad_button_pressed` | Blank gamepad button | 23 x 23 | 0, 0 | - | - |
| `cap_lit` | Blank keyboard key | 26 x 26 | 3, 3 | 11, 9, 11, 11 | rows |
| `pad_button_lit` | Blank gamepad button | 23 x 23 | 0, 0 | - | - |
| `pad_face` | The gamepad's four face buttons, by place | 24 x 24 | 0, 0 | - | - |
| `pad_face_on` | One of them lit: 6 dots from the middle | 9 x 9 | 0, 0 | - | - |
| `pad_stick` | Gamepad stick | 24 x 24 | 0, 0 | - | - |
| `pad_cross` | Gamepad cross | 24 x 24 | 0, 0 | - | - |
| `pad_shoulder` | Blank gamepad shoulder button | 24 x 18 | 2, 0 | 10, 0, 10, 0 | repeat |
| `pad_trigger` | Blank gamepad trigger | 21 x 23 | 0, 0 | - | - |
