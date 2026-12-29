#include "lib/view/screendoc/judge/screendoc_judge.h"

static const char *const moves_goes_to[] = {"to"};
static const char *const moves_tap_takes[] = {"tap", "thing", "seen", "named", "kind"};

const screendoc_press screendoc_moves[] = {
    {.name = "_go", .takes = moves_goes_to, .take_count = 1},
    {.name = "_back"},
    {.name = "_again"},
    {.name = "_next"},
    {.name = "_first"},
    {.name = "_press", .takes = moves_tap_takes, .take_count = 3, .may_count = 2},
};
const uint32_t screendoc_move_count = sizeof screendoc_moves / sizeof screendoc_moves[0];

const screendoc_press *screendoc_move_named(core_str_t name) {
    for (uint32_t index = 0; index < screendoc_move_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(screendoc_moves[index].name))) return &screendoc_moves[index];
    }
    return NULL;
}
