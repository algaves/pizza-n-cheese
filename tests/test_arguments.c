/* The command line, without SDL. */
#include "app_internal.h"
#include "check.h"

static double fps_of(char *argument)
{
    char name[] = "game";
    char *argv[] = {name, argument};
    PC_APP app = {0};

    CHECK(_pc_parse_arguments(&app, 2, argv));
    return app.fps;
}

int main(void)
{
    char good[] = "144", low[] = "5", high[] = "5000", negative[] = "-5";
    char word[] = "abc", nan_text[] = "nan", name[] = "game";
    char cpu[] = "--renderer=cpu", unknown[] = "--renderer=foo";
    char full[] = "--fullscreen";
    char *screen[] = {name, full};
    char *renderer[] = {name, cpu}, *wrong[] = {name, unknown};
    PC_APP app = {0};

    CLOSE(fps_of(good), 144, 0.0);
    CLOSE(fps_of(low), 60, 0.0);
    CLOSE(fps_of(high), 60, 0.0);
    CLOSE(fps_of(negative), 60, 0.0);
    CLOSE(fps_of(word), 60, 0.0);
    CLOSE(fps_of(nan_text), 60, 0.0);
    app.renderer = PC_RENDERER_GPU;
    CHECK(_pc_parse_arguments(&app, 2, renderer));
    CHECK(app.renderer == PC_RENDERER_CPU);
    CHECK(!_pc_parse_arguments(&app, 2, wrong));
    CHECK(!app.fullscreen);
    CHECK(_pc_parse_arguments(&app, 2, screen) && app.fullscreen);

    return report();
}
