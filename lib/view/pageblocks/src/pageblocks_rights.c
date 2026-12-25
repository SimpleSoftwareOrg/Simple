#include "lib/view/pageblocks/src/pageblocks_internal.h"

static const char rights_class[] = "class";
static const char *const rights_viewer[] = {rights_class};

_Static_assert((int)SCREENBLOCK_BASIC == (int)MAY_BASIC && (int)SCREENBLOCK_AREA == (int)MAY_AREA, "a need of a block and of the rights are one");
_Static_assert((int)SCREENBLOCK_ALL == (int)MAY_ALL && (int)SCREENBLOCK_SEE == (int)MAY_SEE, "rules and levels are the same numbers");
_Static_assert((int)SCREENBLOCK_TERMS == (int)MAY_TERMS, "a need has as many terms in both");

bool pageblocks_viewing(const pageblocks *look) {
    return look->own.asking.caller == MAY_CALLER_VIEWER;
}

static bool rights_action(const pageblocks *look, core_str_t action) {
    return may_decide(look->own.asks.rules->needs, look->own.ask.asking, action).allowed;
}

bool pageblocks_class_open(const pageblocks *look, uint32_t class) {
    const screenblock_need *need = &look->own.asks.rules->classes[class - 1];
    may_need row = {.action = rights_class, .kind = need->kind, .rule = need->rule};
    const may_need *rows = &row;
    size_t one = 1;
    may_needs needs = {.parts = &rows, .part_counts = &one, .part_count = 1, .areas = look->own.asks.rules->needs->areas,
                       .viewer = rights_viewer, .viewer_count = look->own.asks.rules->viewer_classes >> class & 1U};
    if (!screenblock_need_sound(need)) return false;
    for (uint32_t index = 0; index < need->term_count; index++) {
        row.term[index] = (may_term){.area = need->terms[index].area, .level = need->terms[index].level};
    }
    return may_decide(&needs, look->own.ask.asking, core_str_from_cstr(rights_class)).allowed;
}

static bool rights_arguments(const pageblocks *look, const pageblocks_bound *bound, uint32_t place) {
    const face_source *source = &bound->part->drawn->sources[place];
    const pageblocks_bound_source *own = &bound->sources[place];
    core_str_t read = core_str_from_cstr(source->look->read);
    for (uint32_t index = 0; index < own->given_count; index++) {
        if (!may_argument(look->own.asks.rules->needs, look->own.ask.asking, read, core_str_from_cstr(own->given[index].name))) return false;
    }
    for (uint32_t index = 0; index < source->from_count; index++) {
        if (!may_argument(look->own.asks.rules->needs, look->own.ask.asking, read, core_str_from_cstr(source->from[index].argument))) return false;
    }
    return true;
}

bool pageblocks_may(const pageblocks *look, const pageblocks_bound *bound, uint32_t place) {
    const face_look *asked = bound->part->drawn->sources[place].look;
    core_str_t read = core_str_from_cstr(asked->read);
    if (pageblocks_viewing(look) && asked->class != FACE_QUIET) return false;
    if ((bound->sources[place].classes & look->classes_left_out) != 0) return false;
    return rights_action(look, read) && rights_arguments(look, bound, place);
}
