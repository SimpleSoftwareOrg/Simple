#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "lib/mod/resilience/catalog/src/resilience_set.h"

enum { LIST = 1, MACHINE = 2, SET = 4, ABOUT = 8 };

typedef struct warning_key {
    const char *set;
    uint64_t about;
    uint32_t list;
    uint8_t machine;
    uint8_t what;
} warning_key;

static const uint8_t keys[] = {
    [RESILIENCE_WARNS_MACHINE_AWAY] = MACHINE,
    [RESILIENCE_WARNS_VOTE_MISSING] = MACHINE,
    [RESILIENCE_WARNS_VOTE_FORGOTTEN] = MACHINE,
    [RESILIENCE_WARNS_ONE_COPY] = LIST,
    [RESILIENCE_WARNS_NOBODY_WRITES] = LIST,
    [RESILIENCE_WARNS_COPY_DIFFERS] = LIST | MACHINE,
    [RESILIENCE_WARNS_COPY_LATE] = LIST | MACHINE,
    [RESILIENCE_WARNS_RESTART_LATE] = MACHINE | ABOUT,
    [RESILIENCE_WARNS_NOT_BACK] = MACHINE | ABOUT,
    [RESILIENCE_WARNS_OUTSIDE_LATE] = SET,
    [RESILIENCE_WARNS_OUTSIDE_FAILED] = SET,
    [RESILIENCE_WARNS_RESTORE_LATE] = SET,
    [RESILIENCE_WARNS_RESTORE_DIFFERS] = SET,
    [RESILIENCE_WARNS_SET_SMALLER] = SET,
    [RESILIENCE_WARNS_ONE_PLACE] = SET | MACHINE,
    [RESILIENCE_WARNS_FILES_LATE] = SET | MACHINE | ABOUT,
    [RESILIENCE_WARNS_DROP_WAITS] = SET | MACHINE | ABOUT,
    [RESILIENCE_WARNS_FILES_LEFT_OUT] = SET | MACHINE,
    [RESILIENCE_WARNS_FILE_MISSING] = LIST | ABOUT,
    [RESILIENCE_WARNS_WAY_LOST] = LIST | ABOUT,
    [RESILIENCE_WARNS_NO_ROOM] = 0,
    [RESILIENCE_WARNS_HISTORY_SHORT] = SET,
};

static uint32_t given_of(const warning_key *key) {
    uint32_t given = key->list != 0 ? LIST : 0;
    if (key->machine != 0) given |= MACHINE;
    if (resilience_set_named(key->set)) given |= SET;
    if (key->about != 0) given |= ABOUT;
    return given;
}

static bool room_key_fits(uint32_t given) {
    return given == LIST || given == MACHINE || given == SET || given == (LIST | MACHINE);
}

static bool key_fits(const warning_key *key) {
    uint32_t given = given_of(key);
    if ((given & SET) != 0 && !resilience_set_sound(key->set)) return false;
    if (key->what >= sizeof keys / sizeof keys[0]) return true;
    if (key->what == RESILIENCE_WARNS_NO_ROOM) return room_key_fits(given);
    return given == keys[key->what];
}

bool resilience_warned_sound(const resilience_warned *warned) {
    warning_key key = {.set = warned->set, .about = warned->about, .list = warned->list, .machine = warned->machine, .what = warned->what};
    return key_fits(&key);
}

bool resilience_over_sound(const resilience_over *over) {
    warning_key key = {.set = over->set, .about = over->about, .list = over->list, .machine = over->machine, .what = over->what};
    if (!key_fits(&key)) return false;
    return over->how > RESILIENCE_OVER_OTHER_REASON || (over->how == RESILIENCE_OVER_BEFORE_STORED) == (over->until_us != 0);
}

bool resilience_outside_seen_sound(const resilience_outside_seen *seen) {
    if (!resilience_set_sound(seen->set)) return false;
    if ((seen->equal != RESILIENCE_RESTORE_NEVER) != (seen->restored_us != 0)) return false;
    if (seen->outcome == RESILIENCE_OUTSIDE_OPEN) return seen->taken_us == 0 && seen->restored_us == 0;
    return seen->outcome != RESILIENCE_OUTSIDE_OK || seen->taken_us != 0;
}
