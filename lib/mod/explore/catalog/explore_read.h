#ifndef LIB_MOD_EXPLORE_CATALOG_EXPLORE_READ_H
#define LIB_MOD_EXPLORE_CATALOG_EXPLORE_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { EXPLORE_OTHER = 255 };

typedef enum explore_code {
    EXPLORE_CODE_KIND = 0,
    EXPLORE_CODE_TARGET_WHY,
    EXPLORE_CODE_RULE_FAMILY,
    EXPLORE_CODE_WAY,
    EXPLORE_CODE_HOW,
    EXPLORE_CODE_CHANGE_WHY,
    EXPLORE_CODE_PAUSE_WHY,
    EXPLORE_CODE_SOURCE_SYSTEM,
    EXPLORE_CODE_REFUSED_REASON,
    EXPLORE_CODE_REST_WHY,
    EXPLORE_CODES
} explore_code;

uint8_t explore_code_shown(explore_code code, uint8_t value);

bool explore_target_sound(const explore_target *target);
bool explore_tally_sound(const explore_tally *tally);
bool explore_judged_sound(const explore_judged *judged, ev_bytes rows);
bool explore_found_sound(const explore_found *found);
bool explore_checked_sound(const explore_checked *checked);
bool explore_case_opened_sound(const explore_case_opened *opened);
bool explore_case_seen_sound(const explore_case_seen *seen);
bool explore_case_closed_sound(const explore_case_closed *closed);
bool explore_rule_changed_sound(const explore_rule_changed *changed);
bool explore_paused_sound(const explore_paused *paused);
bool explore_version_told_sound(const explore_version_told *told);
bool explore_found_again_sound(const explore_found_again *again);
bool explore_rule_named_sound(const explore_rule_named *named);
bool explore_rule_said_sound(const explore_rule_said *said);

#endif
