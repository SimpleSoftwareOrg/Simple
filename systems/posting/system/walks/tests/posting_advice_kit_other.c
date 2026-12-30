#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <string.h>

typedef struct advice_other_row {
    const char *case_name;
    uint32_t count;
    uint8_t program;
    uint8_t reserved[3];
} advice_other_row;

static const advice_other_row ADVICE_OTHER_ROWS[] = {
    {.case_name = "singles_week_head", .count = 4u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_week_none_head", .count = 4u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_week_none_tail", .count = 11u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_week_tail", .count = 11u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "week_none", .count = 3u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_q", .count = 8u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qb", .count = 2u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qpl", .count = 2u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "full_q_0", .count = 17u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_1", .count = 8u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_2", .count = 7u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_4", .count = 2u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_6", .count = 24u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_7", .count = 8u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "the_histories_a_reader_found", .count = 1u, .program = ADVICE_PROGRAM_FOLLOWED},
    {.case_name = "a_word_forbidden_after_the_yes", .count = 2u, .program = ADVICE_PROGRAM_STORIES},
    {.case_name = "weekly_batch_held", .count = 8u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_batch_limit", .count = 34u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_batch_place_changed", .count = 4u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_batch_place_gone", .count = 4u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_batch_word", .count = 4u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_neighbour_held", .count = 23u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_neighbour_limit", .count = 20u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_neighbour_place_changed", .count = 11u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_neighbour_place_gone", .count = 16u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_neighbour_word", .count = 16u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_plain_held", .count = 30u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_plain_limit", .count = 37u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_plain_place_changed", .count = 13u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_plain_place_gone", .count = 12u, .program = ADVICE_PROGRAM_WEEKLY},
    {.case_name = "weekly_plain_word", .count = 12u, .program = ADVICE_PROGRAM_WEEKLY}
};

uint32_t advice_other_expected(uint8_t program, const char *case_name) {
    if (case_name == NULL) {
        return 0u;
    }
    for (size_t index = 0u; index < sizeof ADVICE_OTHER_ROWS / sizeof ADVICE_OTHER_ROWS[0]; index++) {
        const advice_other_row *row = &ADVICE_OTHER_ROWS[index];
        if (row->program == program && strcmp(row->case_name, case_name) == 0) {
            return row->count;
        }
    }
    return 0u;
}

uint32_t advice_other_program_total(uint8_t program) {
    uint32_t total = 0u;
    for (size_t index = 0u; index < sizeof ADVICE_OTHER_ROWS / sizeof ADVICE_OTHER_ROWS[0]; index++) {
        if (ADVICE_OTHER_ROWS[index].program == program) {
            total += ADVICE_OTHER_ROWS[index].count;
        }
    }
    return total;
}

void advice_other_check(ctest_t *test, uint8_t program, const char *case_name, uint32_t observed) {
    const uint32_t expected = advice_other_expected(program, case_name);
    if (observed == expected) {
        return;
    }
    (void)fprintf(stderr, "ADVICE OTHER program=%u case=%s observed=%u expected=%u\n",
                  (unsigned)program, case_name != NULL ? case_name : "", (unsigned)observed,
                  (unsigned)expected);
    advice_audit_fail(test, observed, expected, true);
}
