#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/src/explore_digest.h"

static bool names_a_rule(uint64_t part, uint8_t family, uint32_t target) {
    return part != 0 && family != 0 && (target != 0) == (family == EXPLORE_FAMILY_APP);
}

bool explore_judged_sound(const explore_judged *judged, ev_bytes rows) {
    if (judged->count == 0 || rows.len != judged->count * sizeof(explore_judged_row)) return false;
    for (size_t place = 0; place < judged->count; place++) {
        explore_judged_row row;
        memcpy(&row, rows.bytes + place * sizeof row, sizeof row);
        if (row.rule_part == 0 || (row.times != 0) != (row.state == EXPLORE_RULE_LOOKED)) return false;
    }
    return true;
}

static bool reason_fits(const explore_rule_changed *changed) {
    bool by_person = changed->why == EXPLORE_CHANGE_PERSON;
    if ((changed->said != 0) != (changed->person != 0)) return false;
    return (changed->said != 0) == by_person && (changed->find != 0) == (changed->why == EXPLORE_CHANGE_FOUND);
}

bool explore_rule_changed_sound(const explore_rule_changed *changed) {
    if (!names_a_rule(changed->rule_part, changed->rule_family, changed->target)) return false;
    if (changed->state == changed->state_before) return false;
    return explore_code_shown(EXPLORE_CODE_CHANGE_WHY, changed->why) == EXPLORE_OTHER || reason_fits(changed);
}

bool explore_rule_named_sound(const explore_rule_named *named) {
    return names_a_rule(named->rule_part, named->rule_family, named->target);
}

static bool reason_is_whole(const explore_rule_said *said) {
    bool given = said->reason_bytes != 0;
    return explore_digest_set(said->reason_digest) == given && (said->reason_seal != 0) == given;
}

bool explore_rule_said_sound(const explore_rule_said *said) {
    if (!reason_is_whole(said)) return false;
    if (said->say == EXPLORE_SAY_RIGHT) {
        bool no_rule = said->rule_part == 0 && said->rule_number == 0 && said->rule_family == 0;
        return no_rule && said->case_number != 0 && said->reason_bytes != 0;
    }
    if (said->say == EXPLORE_SAY_LIVE && said->case_number != 0) return false;
    return names_a_rule(said->rule_part, said->rule_family, said->target);
}
