#include <stdio.h>

#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum {
    WALK_HELD_EVENT = APPROVAL_KIT_EVENT + 5,
    WALK_HELD_OTHER_EVENT = APPROVAL_KIT_EVENT + 6,
    WALK_HELD_START_DELAY_S = 2 * WALK_DAY_S,
    WALK_HELD_OTHER_DELAY_S = 3 * WALK_DAY_S
};

static bool walk_held_can_change(void) {
    const walk_world *world = walk_now();
    return walk_has_no_event() && world->week_status != WALK_REMOVED;
}

static bool walk_held_put_event(ctest_t *test, int64_t start_utc, uint8_t status) {
    walk_world *world = walk_now();
    world->week_start_utc = start_utc;
    world->week_status = status;
    approval_kit_event_until_of(test, WALK_HELD_EVENT, start_utc, status);
    return true;
}

void walk_held_open(ctest_t *test) {
    walk_world *world = walk_now();
    const int64_t start_utc = APPROVAL_KIT_START + WALK_HELD_START_DELAY_S;
    world->week_start_utc = start_utc;
    world->week_status = WALK_PUBLISHED;
    world->week_names = 0;
    world->has_week_other = 0;
    approval_kit_event_until_of(test, WALK_HELD_EVENT, start_utc, WALK_PUBLISHED);
    approval_kit_name_of(test, WALK_HELD_EVENT, "Winter Show");
}

bool walk_held_later(ctest_t *test) {
    walk_world *world = walk_now();
    const uint32_t version = world->week_version + 1u;
    if (!walk_held_can_change()) return false;
    world->week_version = version;
    return walk_held_put_event(test, world->week_start_utc + WALK_LATER_S, world->week_status);
}

bool walk_held_rename(ctest_t *test) {
    char name[32];
    walk_world *world = walk_now();
    if (!walk_held_can_change()) return false;
    world->week_names += 1u;
    world->week_version += 1u;
    (void)snprintf(name, sizeof name, "Winter Show %u", (unsigned)world->week_names);
    approval_kit_name_of(test, WALK_HELD_EVENT, name);
    return true;
}

bool walk_held_cancel(ctest_t *test) {
    walk_world *world = walk_now();
    const uint8_t status = world->week_status == WALK_CANCELLED ? WALK_PUBLISHED : WALK_CANCELLED;
    if (!walk_held_can_change()) return false;
    world->week_version += 1u;
    return walk_held_put_event(test, world->week_start_utc, status);
}

bool walk_held_hide(ctest_t *test) {
    walk_world *world = walk_now();
    const uint8_t status = world->week_status == WALK_HIDDEN ? WALK_PUBLISHED : WALK_HIDDEN;
    if (!walk_held_can_change()) return false;
    world->week_version += 1u;
    return walk_held_put_event(test, world->week_start_utc, status);
}

bool walk_held_remove(ctest_t *test) {
    walk_world *world = walk_now();
    if (!walk_held_can_change()) return false;
    world->week_status = WALK_REMOVED;
    world->week_version += 1u;
    approval_kit_remove_event_of(test, WALK_HELD_EVENT);
    return true;
}

bool walk_held_add_other(ctest_t *test) {
    const int64_t start_utc = APPROVAL_KIT_START + WALK_HELD_OTHER_DELAY_S;
    walk_world *world = walk_now();
    if (!walk_has_no_event() || world->has_week_other != 0) return false;
    world->has_week_other = 1;
    approval_kit_event_until_of(test, WALK_HELD_OTHER_EVENT, start_utc, WALK_PUBLISHED);
    approval_kit_name_of(test, WALK_HELD_OTHER_EVENT, "Other Show");
    return true;
}

bool walk_held_act(ctest_t *test, char letter) {
    if (letter == '5') return walk_held_later(test);
    if (letter == '6') return walk_held_rename(test);
    if (letter == '7') return walk_held_cancel(test);
    if (letter == '8') return walk_held_hide(test);
    if (letter == '9') return walk_held_remove(test);
    if (letter == '0') return walk_held_add_other(test);
    return false;
}
