#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/src/explore_digest.h"

typedef struct closing_rule {
    uint8_t quiet;
    bool person;
    bool nobody;
} closing_rule;

static const closing_rule closings[EXPLORE_HOW_NOT_REPAIRED + 1] = {
    [EXPLORE_HOW_REPAIRED] = {EXPLORE_QUIET_UNTIL_NEWER, false, false},
    [EXPLORE_HOW_NO_FAULT] = {EXPLORE_QUIET_UNTIL_A_PERSON, true, false},
    [EXPLORE_HOW_RULE_WRONG] = {EXPLORE_QUIET_UNTIL_A_PERSON, true, false},
    [EXPLORE_HOW_RIGHT] = {EXPLORE_QUIET_UNTIL_NEWER_APP, true, false},
    [EXPLORE_HOW_NOT_REPAIRED] = {EXPLORE_QUIET_UNTIL_NEWER, false, true},
};

static bool can_be_played_again(const explore_found *found) {
    if (found->way == EXPLORE_WAY_OLD_AND_NEW && !explore_digest_set(found->old_digest)) return false;
    if (found->way >= EXPLORE_WAY_RANDOM_INPUT) return true;
    return found->generator != 0 && explore_digest_set(found->screens_digest);
}

bool explore_found_sound(const explore_found *found) {
    if (found->cause == 0 || found->rule_part == 0) return false;
    return explore_digest_set(found->app_digest) && explore_digest_set(found->list_digest) && can_be_played_again(found);
}

bool explore_checked_sound(const explore_checked *checked) {
    bool ended = checked->end == EXPLORE_END_ALL_RUNS;
    if ((checked->cause != 0) != ended || (checked->runs != 0) != ended || (checked->steps != 0) != ended) return false;
    if (explore_digest_set(checked->list_digest) != ended || (checked->list_bytes != 0) != ended) return false;
    return checked->came_back <= checked->runs && (ended || checked->finished == 0);
}

bool explore_case_opened_sound(const explore_case_opened *opened) {
    if (opened->cause == 0 || opened->rule_part == 0 || !explore_digest_set(opened->list_digest)) return false;
    if (opened->came_back > opened->runs) return false;
    return (opened->came_back == opened->runs) == (opened->about == EXPLORE_ABOUT_PRODUCT);
}

bool explore_case_seen_sound(const explore_case_seen *seen) {
    return seen->cause != 0;
}

static bool behind_it(const explore_case_closed *closed) {
    bool by_item = closed->item.seq != 0;
    if ((closed->item.cluster != 0) != by_item || (closed->item.epoch != 0) != by_item) return false;
    return by_item != (closed->said != 0);
}

static bool ending_fits(const explore_case_closed *closed) {
    if (closed->good_version != 0 && closed->how != EXPLORE_HOW_REPAIRED) return false;
    if (explore_code_shown(EXPLORE_CODE_HOW, closed->how) == EXPLORE_OTHER) return true;
    const closing_rule *rule = &closings[closed->how];
    if (closed->person == 0 ? rule->person : rule->nobody) return false;
    return closed->quiet == rule->quiet;
}

bool explore_case_closed_sound(const explore_case_closed *closed) {
    if (closed->cause == 0 || closed->app_first > closed->version || closed->screens_first > closed->version) return false;
    return behind_it(closed) && ending_fits(closed);
}

bool explore_found_again_sound(const explore_found_again *again) {
    return again->cause != 0;
}
