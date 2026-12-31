#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static uint32_t advice_kit_red_calls;
static uint32_t advice_kit_count_calls;
static uint32_t advice_kit_last_observed;
static uint32_t advice_kit_last_expected;

static void advice_kit_audit_log(uint32_t observed, uint32_t expected, bool is_count) {
    advice_kit_red_calls += 1u;
    if (is_count) {
        advice_kit_count_calls += 1u;
        advice_kit_last_observed = observed;
        advice_kit_last_expected = expected;
    }
}

static const advice_audit_ops advice_kit_audit_log_ops = {.report = advice_kit_audit_log};

static void advice_kit_reset_log(void) {
    advice_kit_red_calls = 0u;
    advice_kit_count_calls = 0u;
    advice_kit_last_observed = 0u;
    advice_kit_last_expected = 0u;
    advice_set_audit_reporter(&advice_kit_audit_log_ops);
}

static void advice_kit_context_fill(advice_context *context, uint16_t tool, uint8_t step, uint8_t reason) {
    memset(context, 0, sizeof *context);
    context->tool = tool;
    context->step = step;
    context->reason = reason;
    (void)snprintf(context->history, sizeof context->history, "h");
}

static void advice_kit_fill(uint16_t tool, uint8_t step, uint8_t reason, uint32_t count) {
    static advice_context context;
    advice_kit_context_fill(&context, tool, step, reason);
    for (uint32_t index = 0u; index < count; index++) {
        advice_remember_finding(&context, ADVICE_FIND_REFUSED);
    }
}

static void t_advice_kit_unknown_kind_is_red(ctest_t *test) {
    static advice_context context;
    advice_kit_reset_log();
    advice_kit_context_fill(&context, 0u, 0u, 0u);
    advice_remember_finding(&context, ADVICE_FIND_UNKNOWN_LEAD);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
    CHECK_EQ_U64(test, advice_kit_red_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_count_calls, 0u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_kit_row_count_too_high_is_red(ctest_t *test) {
    advice_kit_reset_log();
    advice_kit_fill(19u, 0u, 0u, 1u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "singles_later_tail_last");
    CHECK_EQ_U64(test, advice_kit_red_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_count_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_last_observed, 1u);
    CHECK_EQ_U64(test, advice_kit_last_expected, 2u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_kit_list_512_is_not_overflow(ctest_t *test) {
    advice_kit_reset_log();
    advice_kit_fill(0u, 0u, 0u, 512u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
    CHECK_EQ_U64(test, advice_kit_red_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_count_calls, 0u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_kit_list_513_is_red(ctest_t *test) {
    advice_kit_reset_log();
    advice_kit_fill(5u, 3u, 54u, 513u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "singles_base_head");
    CHECK_EQ_U64(test, advice_kit_red_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_count_calls, 1u);
    CHECK_EQ_U64(test, advice_kit_last_observed, 513u);
    CHECK_EQ_U64(test, advice_kit_last_expected, 512u);
    advice_set_audit_reporter(NULL);
}

CTEST_SUITE("posting_advice_kit_check",
            {"unknown_kind_is_red", t_advice_kit_unknown_kind_is_red},
            {"row_count_too_high_is_red", t_advice_kit_row_count_too_high_is_red},
            {"list_512_is_not_overflow", t_advice_kit_list_512_is_not_overflow},
            {"list_513_is_red", t_advice_kit_list_513_is_red})
