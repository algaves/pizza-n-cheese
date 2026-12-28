/*
 * The start window's pieces, in the order of docs/plans/interface.md, "Choosing
 * the courier".
 */
#include "start_canvas.h"

void _pc_put_start_piece(const _PC_CANVAS *c, int piece, int x, int y,
                         int width, int height)
{
    _pc_blend_piece(c->image, c->start->pieces[piece], &c->rules[piece],
                    c->left + x, c->top + y, width, height);
}

static void put_courier(const _PC_CANVAS *c, bool man)
{
    static const PC_COLOR shade = {12, 10, 18, 130};
    const bool chosen = man == c->start->man;
    const int x = _PC_PORTRAIT_X(man);

    _pc_put_start_piece(c, WELL, x, _PC_PORTRAIT_Y, _PC_PORTRAIT_WIDTH,
                        _PC_PORTRAIT_HEIGHT);
    if (chosen) {
        _pc_put_start_piece(c, GLASS, x, _PC_PORTRAIT_Y, _PC_PORTRAIT_WIDTH,
                            _PC_PORTRAIT_HEIGHT);
    }
    _pc_put_start_piece(c, man ? MAN : WOMAN, x, _PC_PORTRAIT_Y, 0, 0);
    if (!chosen) {
        _pc_blend_rectangle(c->image, shade, c->left + x,
                            c->top + _PC_PORTRAIT_Y, _PC_PORTRAIT_WIDTH,
                            _PC_PORTRAIT_HEIGHT);
    } else {
        _pc_put_start_about(c, GLOW, _PC_LAMP_X(man) + 5.5f, 211.5f);
    }
    _pc_put_start_piece(c, chosen ? LAMP_ON : LAMP_OFF, _PC_LAMP_X(man), 206, 0,
                        0);
    _pc_put_start_piece(c, chosen ? KEY_LIT : KEY, _PC_KEY_X(man), _PC_KEY_Y,
                        _PC_KEY_WIDTH, _PC_KEY_HEIGHT);
}

_PC_DOTS _pc_get_dots(int width, int height)
{
    const int across = width / 480, down = height / 360;
    _PC_DOTS d;

    d.k = across < down ? across : down;
    d.k = d.k < 1 ? 1 : d.k;
    d.left = (width / d.k - 480) / 2;
    d.top = (height / d.k - 360) / 2;

    return d;
}

PC_IMAGE *_pc_compose_start(const PC_START *start, const char *rules,
                            int width, int height)
{
    static const PC_COLOR dim = {18, 12, 34, 158};
    const _PC_DOTS d = _pc_get_dots(width, height);
    _PC_CANVAS c;
    int i;

    c.image = pc_create_image((width + d.k - 1) / d.k,
                              (height + d.k - 1) / d.k);
    if (c.image == NULL) {
        return NULL;
    }
    c.start = start;
    c.left = d.left;
    c.top = d.top;
    for (i = 0; i < PC_START_PIECES; i++) {
        c.rules[i] = _pc_find_piece_rule(rules, _pc_start_pieces[i]);
    }
    _pc_blend_rectangle(c.image, dim, 0, 0, pc_get_image_width(c.image),
                        pc_get_image_height(c.image));
    _pc_put_start_piece(&c, SHADOW, 63, 38, 354, 294);
    _pc_put_start_piece(&c, WINDOW, 63, 33, 354, 294);
    _pc_put_bulbs(c.image, start->pieces[GLOW], start->pieces[BULB],
                  c.left + 63, c.top + 33, 354, 294, 225);
    _pc_put_start_piece(&c, PLATE, 128, 33, 225, 24);
    put_courier(&c, false);
    put_courier(&c, true);
    _pc_put_start_piece(&c, FOCUS, _PC_KEY_X(start->man), _PC_KEY_Y,
                        _PC_KEY_WIDTH, _PC_KEY_HEIGHT);
    _pc_put_start_piece(&c, LINE, 92, 241, 297, 5);
    _pc_put_start_piece(&c, CAP, 116, 262, 23, 20);
    _pc_put_start_piece(&c, CAP, 142, 262, 23, 20);
    _pc_put_start_piece(&c, CAP, 257, 262, 54, 20);

    return c.image;
}
