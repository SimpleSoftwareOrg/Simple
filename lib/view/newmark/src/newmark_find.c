#include "lib/view/newmark/src/newmark_internal.h"

const newmark_change *newmark_mine(const newmark_marks *marks, uint32_t number) {
    uint32_t seen = 0;
    if (number >= NEWMARK_CHANGES_MAX) return NULL;
    for (uint32_t index = 0; index < marks->change_count; index++) {
        const newmark_change *change = &marks->changes[index];
        if (change->person != marks->person || !newmark_sound(change)) continue;
        if (seen == number) return change;
        seen++;
    }
    return NULL;
}

const newmark_change *newmark_find(const newmark_marks *marks, uint64_t question) {
    const newmark_change *change = newmark_mine(marks, 0);
    for (uint32_t number = 1; change != NULL && change->question != question; number++) change = newmark_mine(marks, number);
    return change;
}

static bool find_place(const newmark_change *change, core_str_t place) {
    for (uint32_t index = 0; index < change->place_count; index++) {
        if (core_str_eq(change->places[index], place)) return true;
    }
    return false;
}

const newmark_change *newmark_at(const newmark_marks *marks, core_str_t place) {
    const newmark_change *change = newmark_mine(marks, 0);
    for (uint32_t number = 1; change != NULL; number++) {
        if (change->state == NEWMARK_WAITS && find_place(change, place)) return change;
        change = newmark_mine(marks, number);
    }
    return NULL;
}

bool newmark_in_sight(const newmark_marks *marks, const newmark_change *change) {
    for (uint32_t index = 0; index < marks->drawn_count; index++) {
        if (newmark_at(marks, marks->drawn[index]) == change) return true;
    }
    return false;
}

bool newmark_any(const newmark_marks *marks) {
    return newmark_mine(marks, 0) != NULL;
}

bool newmark_has(const newmark_marks *marks, core_str_t place) {
    return newmark_at(marks, place) != NULL;
}

bool newmark_reach_known(const newmark_change *change) {
    return change->reach > 1 && change->reach <= change->reach_of;
}
