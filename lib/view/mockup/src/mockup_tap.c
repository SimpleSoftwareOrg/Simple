#include "lib/view/mockup/src/mockup_internal.h"

bool mockup_split(core_str_t label, mockup_spot *spot) {
    static const size_t start = sizeof "m1_" - 1;
    unsigned char digit;
    if (label.len <= start || label.ptr[0] != 'm' || label.ptr[start - 1] != '_') return false;
    digit = (unsigned char)label.ptr[1];
    if (digit < '1' || digit > '0' + MOCKUP_VARIANTS_MAX) return false;
    *spot = (mockup_spot){.part = {.ptr = label.ptr + start, .len = label.len - start}, .variant = (uint32_t)(digit - '0')};
    return mockup_sound(spot->part, MOCKUP_NAME_MAX);
}

uint32_t mockup_screen(const mockup_set *set, core_str_t name) {
    for (uint32_t index = 0; index < set->screen_count; index++) {
        if (mockup_is(name, set->screens[index])) return index;
    }
    return MOCKUP_STAYS;
}

uint32_t mockup_tap(const mockup_set *set, uint32_t screen, core_str_t part) {
    for (uint32_t index = 0; index < set->jump_count; index++) {
        const mockup_jump *jump = &set->jumps[index];
        if (jump->screen == screen && mockup_is(part, jump->part)) return jump->next;
    }
    return MOCKUP_STAYS;
}
