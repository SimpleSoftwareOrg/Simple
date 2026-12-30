#include <stddef.h>

#include "lib/view/screenblock/src/screenblock_internal.h"

static bool screenblock_term_sound(const screenblock_need *need, uint32_t place) {
    const screenblock_term *term = &need->terms[place];
    if (place >= need->term_count) return term->area == 0 && term->level == 0;
    for (uint32_t index = 0; index < place; index++) {
        if (need->terms[index].area == term->area) return false;
    }
    return term->area > 0 && (term->level == SCREENBLOCK_SEE || term->level == SCREENBLOCK_CHANGE);
}

bool screenblock_need_sound(const screenblock_need *need) {
    if (need == NULL || need->kind < SCREENBLOCK_BASIC || need->kind > SCREENBLOCK_AREA) return false;
    if (need->term_count > SCREENBLOCK_TERMS || (need->kind == SCREENBLOCK_AREA) != (need->term_count > 0)) return false;
    if (need->rule != SCREENBLOCK_ALL && need->rule != SCREENBLOCK_ANY) return false;
    for (uint32_t index = 0; index < SCREENBLOCK_TERMS; index++) {
        if (!screenblock_term_sound(need, index)) return false;
    }
    return true;
}

bool screenblock_need_either(const screenblock_need *need) {
    return need->kind == SCREENBLOCK_AREA && need->rule == SCREENBLOCK_ANY && need->term_count > 1;
}

static uint8_t screenblock_level_of(const screenblock_need *need, uint16_t area) {
    for (uint32_t index = 0; index < need->term_count; index++) {
        if (need->terms[index].area == area) return need->terms[index].level;
    }
    return 0;
}

static bool screenblock_covers(const screenblock_need *all, const screenblock_need *either) {
    for (uint32_t index = 0; index < either->term_count; index++) {
        const screenblock_term *term = &either->terms[index];
        if (screenblock_level_of(all, term->area) >= term->level) return true;
    }
    return false;
}

bool screenblock_need_same(const screenblock_need *one, const screenblock_need *other) {
    if (one->kind != other->kind || one->term_count != other->term_count) return false;
    if (screenblock_need_either(one) != screenblock_need_either(other)) return false;
    for (uint32_t index = 0; index < one->term_count; index++) {
        if (screenblock_level_of(other, one->terms[index].area) != one->terms[index].level) return false;
    }
    return true;
}

static bool screenblock_term_add(screenblock_need *all, const screenblock_term *more) {
    for (uint32_t index = 0; index < all->term_count; index++) {
        screenblock_term *term = &all->terms[index];
        if (term->area != more->area) continue;
        if (term->level < more->level) term->level = more->level;
        return true;
    }
    if (all->term_count == SCREENBLOCK_TERMS) return false;
    all->terms[all->term_count] = *more;
    all->term_count++;
    return true;
}

static bool screenblock_either_add(screenblock_need *all, const screenblock_need *more) {
    if (all->kind != SCREENBLOCK_AREA) {
        *all = *more;
        return true;
    }
    if (screenblock_need_either(all)) return screenblock_need_same(all, more);
    return screenblock_covers(all, more);
}

static bool screenblock_kind_add(screenblock_need *all, const screenblock_need *more) {
    if (all->kind == SCREENBLOCK_OWNER || more->kind == SCREENBLOCK_BASIC) return true;
    if (more->kind == SCREENBLOCK_OWN && all->kind != SCREENBLOCK_BASIC) return true;
    *all = (screenblock_need){.kind = more->kind, .rule = SCREENBLOCK_ALL};
    return true;
}

bool screenblock_need_add(screenblock_need *all, const screenblock_need *more) {
    if (more->kind != SCREENBLOCK_AREA || all->kind == SCREENBLOCK_OWNER) return screenblock_kind_add(all, more);
    if (screenblock_need_either(more)) return screenblock_either_add(all, more);
    if (all->kind != SCREENBLOCK_AREA) *all = (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL};
    for (uint32_t index = 0; index < more->term_count; index++) {
        if (!screenblock_term_add(all, &more->terms[index])) return false;
    }
    return true;
}

bool screenblock_need_covers(const screenblock_need *asked, const screenblock_need *least) {
    if (!screenblock_need_sound(asked) || !screenblock_need_sound(least)) return false;
    screenblock_need both = *asked;
    return screenblock_need_add(&both, least) && screenblock_need_same(&both, asked);
}
