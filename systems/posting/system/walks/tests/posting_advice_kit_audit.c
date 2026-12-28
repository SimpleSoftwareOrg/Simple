#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_MAX_SEEN = 512,
    ADVICE_KIND_COUNT = 27
};

typedef struct advice_seen {
    uint32_t delay_s;
    uint16_t tool;
    uint8_t step;
    uint8_t reason;
    uint8_t finding;
    uint8_t setup;
    uint8_t reserved[2];
    char history[ADVICE_MAX_HISTORY];
} advice_seen;

typedef struct advice_kind_text {
    const char *why;
    uint16_t tool;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[4];
} advice_kind_text;

typedef struct advice_case_row {
    const char *case_name;
    uint32_t count;
    uint16_t tool;
    uint8_t step;
    uint8_t reason;
    uint8_t program;
    uint8_t reserved[7];
} advice_case_row;

static const advice_kind_text ADVICE_KIND_TEXTS[] = {
    {.why = "unknown lead or unhandled sentence", .tool = 0u, .step = 0u, .reason = 0u},
    {.why = "waiting reply has unknown lead", .tool = 0u, .step = 0u, .reason = 6u},
    {.why = "waiting reply names edit on approved post", .tool = 0u, .step = 2u, .reason = 6u},
    {.why = "waiting reply names schedule on quiet day", .tool = 0u, .step = 6u, .reason = 52u},
    {.why = "show reply has unknown lead", .tool = 1u, .step = 0u, .reason = 0u},
    {.why = "show reply names edit on approved post", .tool = 1u, .step = 2u, .reason = 6u},
    {.why = "show reply names approve with no new answer", .tool = 1u, .step = 3u, .reason = 0u},
    {.why = "show reply names approve on approved post", .tool = 1u, .step = 3u, .reason = 6u},
    {.why = "show reply names approve on unpublished event", .tool = 1u, .step = 3u, .reason = 54u},
    {.why = "show reply names schedule on quiet day", .tool = 1u, .step = 6u, .reason = 52u},
    {.why = "show reply names schedule on live post", .tool = 1u, .step = 6u, .reason = 54u},
    {.why = "edit reply names schedule on withdrawn post", .tool = 2u, .step = 6u, .reason = 0u},
    {.why = "edit reply names schedule on quiet day", .tool = 2u, .step = 6u, .reason = 52u},
    {.why = "reject reply names approve list row", .tool = 5u, .step = 3u, .reason = 0u},
    {.why = "reject reply names approve on unpublished event", .tool = 5u, .step = 3u, .reason = 54u},
    {.why = "withdraw reply names resolve on live post", .tool = 6u, .step = 7u, .reason = 6u},
    {.why = "schedule reply names edit on live post", .tool = 7u, .step = 2u, .reason = 6u},
    {.why = "schedule reply names approve list row", .tool = 7u, .step = 3u, .reason = 0u},
    {.why = "schedule reply names approve with restricted term", .tool = 7u, .step = 3u, .reason = 45u},
    {.why = "schedule reply names approve with forbidden price", .tool = 7u, .step = 3u, .reason = 46u},
    {.why = "schedule reply names approve on unpublished event", .tool = 7u, .step = 3u, .reason = 54u},
    {.why = "schedule repeats its advice after accepting", .tool = 7u, .step = 6u, .reason = 0u},
    {.why = "schedule reply names schedule on live post", .tool = 7u, .step = 6u, .reason = 54u},
    {.why = "where reply has unknown lead", .tool = 8u, .step = 0u, .reason = 0u},
    {.why = "alerts reply has unknown lead", .tool = 19u, .step = 0u, .reason = 0u},
    {.why = "alerts reply has unknown lead after refusal", .tool = 19u, .step = 0u, .reason = 37u},
    {.why = "alerts reply names edit on approved post", .tool = 19u, .step = 2u, .reason = 6u}
};

static const advice_case_row ADVICE_CASE_ROWS[] = {
    {.case_name = "rules_in_name_and_price", .count = 1u, .tool = 7u, .step = 3u, .reason = 45u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "rules_in_name_and_price", .count = 3u, .tool = 7u, .step = 3u, .reason = 46u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_base_head", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_facebook_head", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_google_head", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_hand_head", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_later_head", .count = 5u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_later_tail", .count = 6u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_later_tail_last", .count = 1u, .tool = 8u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_later_tail_last", .count = 2u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_twin_head", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_week_head", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "singles_week_none_head", .count = 1u, .tool = 19u, .step = 0u, .reason = 37u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "stale_edit_refusal_caught", .count = 1u, .tool = 1u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "unhandled_sentence_is_reported", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "unknown_lead_is_reported", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_EVERY},
    {.case_name = "facebook", .count = 6u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "facebook", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "google", .count = 6u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "hand_head", .count = 2u, .tool = 1u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "hand_head", .count = 6u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "hand_head", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "hand_tail", .count = 2u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "later_tail", .count = 2u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event", .count = 2u, .tool = 1u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event_tail", .count = 2u, .tool = 1u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event_tail", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "no_event_tail", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_head", .count = 2u, .tool = 1u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_head", .count = 8u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_head", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_mid", .count = 2u, .tool = 1u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_mid", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_mid", .count = 2u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_tail", .count = 4u, .tool = 1u, .step = 3u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_tail", .count = 6u, .tool = 5u, .step = 3u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "plain_tail", .count = 4u, .tool = 7u, .step = 3u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "twin", .count = 2u, .tool = 1u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "twin", .count = 8u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "twin", .count = 2u, .tool = 7u, .step = 6u, .reason = 54u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "week_tail", .count = 4u, .tool = 5u, .step = 3u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "week_tail", .count = 4u, .tool = 7u, .step = 3u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_nlwea", .count = 1u, .tool = 0u, .step = 0u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_nlwea", .count = 8u, .tool = 1u, .step = 3u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_nlwea", .count = 2u, .tool = 6u, .step = 7u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_nlwea", .count = 1u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_nlwea", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_q", .count = 1u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_q", .count = 1u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_q", .count = 1u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qb", .count = 1u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qb", .count = 1u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qb", .count = 2u, .tool = 19u, .step = 0u, .reason = 37u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qb", .count = 1u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qpl", .count = 2u, .tool = 2u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qpl", .count = 3u, .tool = 6u, .step = 7u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "weekly_qpl", .count = 2u, .tool = 7u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_PAIRS},
    {.case_name = "full_h_0", .count = 2u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_0", .count = 2u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_0", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_1", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_1", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_1", .count = 1u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_2", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_2", .count = 2u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_2", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_2", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_3", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_3", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_3", .count = 10u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_3", .count = 1u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_6", .count = 1u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_6", .count = 9u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_6", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_7", .count = 12u, .tool = 0u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_7", .count = 2u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_7", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_h_7", .count = 2u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_0", .count = 2u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_0", .count = 2u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_1", .count = 1u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_1", .count = 1u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_2", .count = 1u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_2", .count = 1u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_2", .count = 1u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_6", .count = 7u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_6", .count = 2u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_6", .count = 7u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_7", .count = 1u, .tool = 0u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_7", .count = 1u, .tool = 7u, .step = 6u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_q_7", .count = 1u, .tool = 19u, .step = 2u, .reason = 6u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_0", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_0", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_0_last", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_0_last", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_1", .count = 1u, .tool = 1u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_1", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_1", .count = 3u, .tool = 8u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_1", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_2", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_2", .count = 2u, .tool = 8u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_2", .count = 1u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_3", .count = 1u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_6", .count = 2u, .tool = 0u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_6", .count = 1u, .tool = 1u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_6", .count = 7u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_6", .count = 4u, .tool = 8u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_7", .count = 1u, .tool = 2u, .step = 6u, .reason = 52u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_7", .count = 1u, .tool = 8u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "full_z_7", .count = 5u, .tool = 19u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_FULL_PAIRS},
    {.case_name = "hand_four", .count = 2u, .tool = 1u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_four", .count = 2u, .tool = 7u, .step = 3u, .reason = 45u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_four", .count = 4u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_one", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_three", .count = 12u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_three", .count = 2u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "hand_two", .count = 2u, .tool = 5u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "later_four", .count = 2u, .tool = 1u, .step = 0u, .reason = 0u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "later_four", .count = 2u, .tool = 7u, .step = 3u, .reason = 45u, .program = ADVICE_PROGRAM_TRIPLES},
    {.case_name = "later_three", .count = 2u, .tool = 7u, .step = 3u, .reason = 54u, .program = ADVICE_PROGRAM_TRIPLES},
};

_Static_assert(sizeof ADVICE_KIND_TEXTS / sizeof ADVICE_KIND_TEXTS[0] == ADVICE_KIND_COUNT,
               "one text per advice kind");

static advice_seen advice_seen_list[ADVICE_MAX_SEEN];
static uint32_t advice_seen_count;
static uint32_t advice_seen_overflow;
static advice_audit_report_fn advice_audit_reporter;
static bool advice_case_pending;
static bool advice_case_finished;
static bool advice_exit_armed;

void advice_set_audit_reporter(advice_audit_report_fn reporter) {
    advice_audit_reporter = reporter;
}

static void advice_audit_fail(ctest_t *test, uint32_t observed, uint32_t expected, bool is_count) {
    if (advice_audit_reporter != NULL) {
        advice_audit_reporter(observed, expected, is_count);
        return;
    }
    if (is_count) {
        posting_kit_u64(test, observed, expected, __LINE__);
    } else {
        posting_kit_true(test, false, __LINE__);
    }
}

static void advice_exit_check(void) {
    if (advice_case_pending && !advice_case_finished) {
        _Exit(1);
    }
}

void advice_case_mark(void) {
    advice_case_pending = true;
    if (!advice_exit_armed) {
        if (atexit(advice_exit_check) == 0) {
            advice_exit_armed = true;
        }
    }
}

static bool advice_has_quiet_day(void) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    return rules != NULL && rules->quiet_count > 0u;
}

static bool advice_end_expects_one(const advice_way *way, uint8_t last) {
    const walk_world *world = walk_now();
    bool open_ok = world->status == WALK_PUBLISHED && !walk_event_is_over() && world->is_by_hand == 0u;
    if (!open_ok || world->place == WALK_PLACE_NONE || world->is_off != 0u || walk_is_paused_now()) {
        return false;
    }
    if (advice_has_quiet_day()) {
        return false;
    }
    return last == ADVICE_STEP_SCHEDULE || (last == ADVICE_STEP_APPROVE && way->schedule_not_needed != 0u);
}

static bool advice_kind_changes(uint8_t kind) {
    return kind >= ADVICE_STEP_EDIT && kind <= ADVICE_STEP_ROUTE_IDS;
}

static uint8_t advice_last_mutating(const advice_way *way) {
    uint8_t last = ADVICE_STEP_NONE;
    for (uint32_t index = 0u; index < way->count; index++) {
        if (advice_kind_changes(way->steps[index].kind)) {
            last = way->steps[index].kind;
        }
    }
    return last;
}

static advice_context advice_end_snapshot(const advice_context *context, uint8_t last) {
    advice_context snapshot = *context;
    snapshot.step = last;
    snapshot.reason = advice_last_reason();
    return snapshot;
}

static bool advice_withdraw_still_online(const walk_world *world, bool can_del) {
    return can_del && world->place == WALK_PLACE_USUAL && world->is_off == 0u &&
           !walk_is_paused_now() && walk_online() > 0u;
}

void advice_check_end(ctest_t *test, const advice_context *context, const advice_way *way) {
    uint8_t last = advice_last_mutating(way);
    const walk_world *world = walk_now();
    advice_context snapshot = advice_end_snapshot(context, last);
    bool can_del = (world->flags & EDITORIAL_CHAN_CAN_DELETE) != 0u && world->is_by_hand == 0u;
    if (last == ADVICE_STEP_WITHDRAW) {
        walk_settle(test);
        if (advice_withdraw_still_online(world, can_del)) {
            advice_emit_finding(test, &snapshot, ADVICE_FIND_BAD_END, "after withdraw, still online");
        }
        return;
    }
    if (!advice_end_expects_one(way, last)) {
        return;
    }
    walk_settle(test);
    if (walk_online() != 1u) {
        advice_emit_finding(test, &snapshot, ADVICE_FIND_BAD_END, "after schedule/approve, not one online");
    }
}

void advice_remember_finding(const advice_context *context, uint8_t finding) {
    advice_seen *slot;
    advice_case_mark();
    if (advice_seen_count >= ADVICE_MAX_SEEN) {
        advice_seen_overflow += 1u;
        return;
    }
    slot = &advice_seen_list[advice_seen_count];
    memset(slot, 0, sizeof *slot);
    slot->delay_s = context->delay_s;
    slot->tool = context->tool;
    slot->step = context->step;
    slot->reason = context->reason;
    slot->finding = finding;
    slot->setup = context->setup;
    memcpy(slot->history, context->history, sizeof slot->history);
    advice_seen_count += 1u;
}

static bool advice_seen_same(const advice_seen *left, const advice_seen *right) {
    return left->tool == right->tool && left->step == right->step && left->reason == right->reason;
}

static bool advice_kind_matches(const advice_kind_text *kind, uint16_t tool, uint8_t step, uint8_t reason) {
    return kind->tool == tool && kind->step == step && kind->reason == reason;
}

static const char *advice_kind_text_find(uint16_t tool, uint8_t step, uint8_t reason) {
    for (size_t index = 0u; index < sizeof ADVICE_KIND_TEXTS / sizeof ADVICE_KIND_TEXTS[0]; index++) {
        const advice_kind_text *kind = &ADVICE_KIND_TEXTS[index];
        if (advice_kind_matches(kind, tool, step, reason)) {
            return kind->why != NULL && kind->why[0] != '\0' ? kind->why : NULL;
        }
    }
    return NULL;
}

static uint32_t advice_count_kind(uint16_t tool, uint8_t step, uint8_t reason) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < advice_seen_count; index++) {
        const advice_seen *seen = &advice_seen_list[index];
        if (seen->tool == tool && seen->step == step && seen->reason == reason) {
            count += 1u;
        }
    }
    return count;
}

static bool advice_row_in_case(const advice_case_row *row, uint8_t program, const char *case_name) {
    return row->case_name != NULL && row->program == program && strcmp(row->case_name, case_name) == 0;
}

static bool advice_row_matches_seen(const advice_case_row *row, const advice_seen *seen) {
    return row->tool == seen->tool && row->step == seen->step && row->reason == seen->reason;
}

static void advice_audit_row(ctest_t *test, const advice_case_row *row) {
    uint32_t observed = advice_count_kind(row->tool, row->step, row->reason);
    if (advice_kind_text_find(row->tool, row->step, row->reason) == NULL) {
        (void)fprintf(stderr, "ADVICE NO KIND TEXT program=%u case=%s tool=%u step=%u reason=%u\n",
                      (unsigned)row->program, row->case_name, (unsigned)row->tool,
                      (unsigned)row->step, (unsigned)row->reason);
        advice_audit_fail(test, 1u, 0u, false);
    }
    if (observed != row->count) {
        (void)fprintf(stderr, "ADVICE COUNT program=%u case=%s tool=%u step=%u reason=%u observed=%u expected=%u\n",
                      (unsigned)row->program, row->case_name, (unsigned)row->tool,
                      (unsigned)row->step, (unsigned)row->reason,
                      (unsigned)observed, (unsigned)row->count);
        advice_audit_fail(test, observed, row->count, true);
    }
}

static void advice_audit_rows(ctest_t *test, uint8_t program, const char *case_name) {
    for (size_t index = 0u; index < sizeof ADVICE_CASE_ROWS / sizeof ADVICE_CASE_ROWS[0]; index++) {
        const advice_case_row *row = &ADVICE_CASE_ROWS[index];
        if (advice_row_in_case(row, program, case_name)) {
            advice_audit_row(test, row);
        }
    }
}

static bool advice_case_knows(uint8_t program, const char *case_name, const advice_seen *seen) {
    for (size_t index = 0u; index < sizeof ADVICE_CASE_ROWS / sizeof ADVICE_CASE_ROWS[0]; index++) {
        const advice_case_row *row = &ADVICE_CASE_ROWS[index];
        if (advice_row_in_case(row, program, case_name) && advice_row_matches_seen(row, seen)) {
            return true;
        }
    }
    return false;
}

static bool advice_seen_earlier(uint32_t position, const advice_seen *seen) {
    for (uint32_t index = 0u; index < position; index++) {
        if (advice_seen_same(&advice_seen_list[index], seen)) {
            return true;
        }
    }
    return false;
}

static bool advice_history_shorter(const advice_seen *candidate, const advice_seen *best) {
    size_t candidate_len = strlen(candidate->history);
    size_t best_len = strlen(best->history);
    if (candidate_len != best_len) {
        return candidate_len < best_len;
    }
    return strcmp(candidate->history, best->history) < 0;
}

static const advice_seen *advice_shortest_history(const advice_seen *seen) {
    const advice_seen *best = seen;
    for (uint32_t index = 0u; index < advice_seen_count; index++) {
        const advice_seen *other = &advice_seen_list[index];
        if (advice_seen_same(other, seen) && advice_history_shorter(other, best)) {
            best = other;
        }
    }
    return best;
}

static void advice_report_unknown(ctest_t *test, uint8_t program, const char *case_name, const advice_seen *seen) {
    const advice_seen *shortest = advice_shortest_history(seen);
    (void)fprintf(stderr, "ADVICE UNKNOWN program=%u case=%s tool=%u step=%u reason=%u shortest='%s' delay=%u setup=%u\n",
                  (unsigned)program, case_name, (unsigned)seen->tool, (unsigned)seen->step,
                  (unsigned)seen->reason, shortest->history, (unsigned)shortest->delay_s,
                  (unsigned)shortest->setup);
    advice_audit_fail(test, 0u, 0u, false);
}

static void advice_audit_unknown(ctest_t *test, uint8_t program, const char *case_name) {
    for (uint32_t index = 0u; index < advice_seen_count; index++) {
        const advice_seen *seen = &advice_seen_list[index];
        if (!advice_seen_earlier(index, seen) && !advice_case_knows(program, case_name, seen)) {
            advice_report_unknown(test, program, case_name, seen);
        }
    }
}

void advice_case_done(ctest_t *test, uint8_t program, const char *case_name) {
    advice_case_mark();
    if (program >= ADVICE_PROGRAM_COUNT || case_name == NULL || case_name[0] == '\0') {
        advice_audit_fail(test, 0u, 0u, false);
        advice_case_finished = true;
        return;
    }
    if (advice_seen_overflow > 0u) {
        (void)fprintf(stderr, "ADVICE OVERFLOW program=%u case=%s seen=%u limit=%u\n",
                      (unsigned)program, case_name,
                      (unsigned)(advice_seen_count + advice_seen_overflow), (unsigned)ADVICE_MAX_SEEN);
        advice_audit_fail(test, advice_seen_count + advice_seen_overflow, ADVICE_MAX_SEEN, true);
        advice_case_finished = true;
        return;
    }
    advice_audit_rows(test, program, case_name);
    advice_audit_unknown(test, program, case_name);
    advice_case_finished = true;
}
