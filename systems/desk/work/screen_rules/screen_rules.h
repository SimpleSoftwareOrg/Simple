#ifndef SYSTEMS_DESK_WORK_SCREEN_RULES_SCREEN_RULES_H
#define SYSTEMS_DESK_WORK_SCREEN_RULES_SCREEN_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    SCREEN_RULES_PASS = 1,
    SCREEN_RULES_NEXT_LOCAL = 2,
    SCREEN_RULES_ASK_MODEL = 3,
    SCREEN_RULES_ANSWER_NO = 4
};

__attribute__((warn_unused_result)) bool screen_rules_valid(const work_screen_checks_loaded *fixed, const work_screen_check *records,
                                                            uint16_t count, uint16_t step_count);
__attribute__((warn_unused_result)) bool screen_rules_first(const work_screen_check *records, uint16_t count, uint16_t step_index,
                                                            uint16_t *position);
__attribute__((warn_unused_result)) bool screen_rules_next(const work_screen_check *records, uint16_t count, uint16_t position,
                                                           uint16_t *next_position);
__attribute__((warn_unused_result)) bool screen_rules_wanted(const work_screen_check *record, const uint8_t frame_hash[FRAMECHECK_HASH_BYTES],
                                                             uint64_t request_num, framecheck_wanted *wanted);
__attribute__((warn_unused_result)) uint8_t screen_rules_after(uint8_t outcome, bool has_next_local, uint8_t question_code);

#endif
