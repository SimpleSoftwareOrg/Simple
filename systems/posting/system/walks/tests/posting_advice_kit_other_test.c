#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static uint32_t advice_other_red_calls;
static uint32_t advice_other_count_calls;
static uint32_t advice_other_last_observed;
static uint32_t advice_other_last_expected;

static void advice_other_log(ctest_t *test, const advice_context *context, uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "OTHER_FIND[%u] hist='%s' tool=%u: %.120s\n", (unsigned)kind,
                  context->history, (unsigned)context->tool, detail);
}

static void advice_other_audit_log(uint32_t observed, uint32_t expected, bool is_count) {
    advice_other_red_calls += 1u;
    if (is_count) {
        advice_other_count_calls += 1u;
        advice_other_last_observed = observed;
        advice_other_last_expected = expected;
    }
}

static const advice_report_ops advice_other_log_ops = {.report = advice_other_log};
static const advice_audit_ops advice_other_audit_log_ops = {.report = advice_other_audit_log};

static void advice_other_reset_log(void) {
    advice_other_red_calls = 0u;
    advice_other_count_calls = 0u;
    advice_other_last_observed = 0u;
    advice_other_last_expected = 0u;
    advice_set_audit_reporter(&advice_other_audit_log_ops);
}

static void advice_other_make_other(char out[WALK_HEX], const char own[WALK_HEX]) {
    (void)snprintf(out, WALK_HEX, "%s", own);
    out[0] = own[0] == '0' ? '1' : '0';
}

static void t_advice_other_program_totals_are_known(ctest_t *test) {
    static const uint32_t TOTALS[ADVICE_PROGRAM_COUNT] = {30u, 15u, 66u, 0u, 1u, 2u, 244u};
    for (uint8_t program = 0u; program < ADVICE_PROGRAM_COUNT; program++) {
        CHECK_EQ_U64(test, advice_other_program_total(program), TOTALS[program]);
    }
    CHECK_EQ_U64(test, advice_other_expected(ADVICE_PROGRAM_EVERY, "singles_week_head"), 4u);
    CHECK_EQ_U64(test, advice_other_expected(ADVICE_PROGRAM_FULL_PAIRS, "full_q_6"), 24u);
    CHECK_EQ_U64(test, advice_other_expected(ADVICE_PROGRAM_WEEKLY, "weekly_plain_limit"), 37u);
    CHECK_EQ_U64(test, advice_other_expected(ADVICE_PROGRAM_FULL_PAIRS, "full_h_0"), 0u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
}

static void t_advice_other_check_exact_is_green(ctest_t *test) {
    advice_other_reset_log();
    advice_other_check(test, ADVICE_PROGRAM_EVERY, "singles_week_head", 4u);
    CHECK_EQ_U64(test, advice_other_red_calls, 0u);
    CHECK_EQ_U64(test, advice_other_count_calls, 0u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_other_check_one_too_high_is_red(ctest_t *test) {
    advice_other_reset_log();
    advice_other_check(test, ADVICE_PROGRAM_EVERY, "singles_week_head", 5u);
    CHECK_EQ_U64(test, advice_other_red_calls, 1u);
    CHECK_EQ_U64(test, advice_other_count_calls, 1u);
    CHECK_EQ_U64(test, advice_other_last_observed, 5u);
    CHECK_EQ_U64(test, advice_other_last_expected, 4u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_other_check_absent_case_is_zero(ctest_t *test) {
    advice_other_reset_log();
    advice_other_check(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences", 0u);
    advice_other_check(test, ADVICE_PROGRAM_EVERY, "no_such_case", 1u);
    CHECK_EQ_U64(test, advice_other_red_calls, 1u);
    CHECK_EQ_U64(test, advice_other_count_calls, 1u);
    CHECK_EQ_U64(test, advice_other_last_observed, 1u);
    CHECK_EQ_U64(test, advice_other_last_expected, 0u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_row_reads_each_named_post_form(ctest_t *test) {
    char own[WALK_HEX];
    char other[WALK_HEX];
    char row[192];
    static const char *const PREFIX[] = {
        "post ",
        "pub 0123456789abcdef0123456789abcdef post=",
        "alert kind=pub_attention subject=0123456789abcdef0123456789abcdef post_id="
    };
    static const char *const SUFFIX[] = {
        " rev=1 state=approved action=edit do=call edit",
        " rev=1 state=approved",
        " action=edit"
    };
    CHECK(test, walk_play(test, "Q"));
    walk_name_post(own);
    advice_other_make_other(other, own);
    for (size_t index = 0u; index < sizeof PREFIX / sizeof PREFIX[0]; index++) {
        (void)snprintf(row, sizeof row, "%s%s%s", PREFIX[index], own, SUFFIX[index]);
        CHECK(test, !advice_row_is_other_post(row));
        (void)snprintf(row, sizeof row, "%s%s%s", PREFIX[index], other, SUFFIX[index]);
        CHECK(test, advice_row_is_other_post(row));
    }
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
}

static bool advice_other_find_own_pub(char out[WALK_HEX], const char *own) {
    const publications_book *book = posting_bench_pubs(approval_kit_bench());
    char post_hex[WALK_HEX];
    if (book == NULL) {
        return false;
    }
    for (uint32_t index = 0u; index < publications_count(book); index++) {
        const publications_record *record = publications_at(book, index);
        if (record == NULL) {
            continue;
        }
        walk_hex(record->post_id, post_hex);
        if (strcmp(post_hex, own) == 0) {
            walk_hex(record->pub_id, out);
            return true;
        }
    }
    return false;
}

static void t_advice_pub_id_follows_its_publication(ctest_t *test) {
    char own[WALK_HEX];
    char other[WALK_HEX];
    char own_pub[WALK_HEX];
    char row[128];
    CHECK(test, walk_play(test, "l"));
    walk_name_post(own);
    advice_other_make_other(other, own);
    if (!advice_other_find_own_pub(own_pub, own)) {
        own_pub[0] = '\0';
    }
    CHECK(test, own_pub[0] != '\0');
    (void)snprintf(row, sizeof row, "alert pub_id=%s action=resolve", own_pub);
    CHECK(test, !advice_row_is_other_post(row));
    (void)snprintf(row, sizeof row, "alert pub_id=%s action=resolve", other);
    CHECK(test, advice_row_is_other_post(row));
    (void)snprintf(row, sizeof row, "alert pub_id=%s action=resolve", own);
    CHECK(test, advice_row_is_other_post(row));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
}

static void advice_other_check_row(ctest_t *test, const char *post_hex) {
    advice_context context;
    char row[160];
    memset(&context, 0, sizeof context);
    context.tool = POSTING_TOOL_SHOW;
    (void)snprintf(row, sizeof row,
                   "post %s rev=1 state=approved action=edit do=call edit, then approve it\n", post_hex);
    advice_stats_reset();
    advice_set_reporter(&advice_other_log_ops);
    advice_check_reply(test, &context, row);
    advice_set_reporter(NULL);
}

static void t_advice_row_of_own_post_stays_a_finding(ctest_t *test) {
    char own[WALK_HEX];
    CHECK(test, walk_play(test, ""));
    walk_name_post(own);
    advice_other_check_row(test, own);
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    CHECK_EQ_U64(test, advice_stats_get()->other_post, 0u);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "stale_edit_refusal_caught");
}

static void t_advice_row_of_other_post_is_counted_not_a_finding(ctest_t *test) {
    char own[WALK_HEX];
    char other[WALK_HEX];
    CHECK(test, walk_play(test, ""));
    walk_name_post(own);
    advice_other_make_other(other, own);
    advice_other_check_row(test, other);
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 0u);
    CHECK_EQ_U64(test, advice_stats_get()->findings, 0u);
    CHECK_EQ_U64(test, advice_stats_get()->other_post, 1u);
    advice_other_reset_log();
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
    CHECK_EQ_U64(test, advice_other_count_calls, 1u);
    advice_set_audit_reporter(NULL);
}

static void t_advice_taught_leads_are_read(ctest_t *test) {
    CHECK(test, advice_leads_match("today became a quiet day, so it does not go out unless that is taken back: withdraw it"));
    CHECK(test, advice_leads_match("proposed: no free time is left before the start; after the approval, call schedule"));
    CHECK(test, advice_leads_match("ch=1 lang=en post=44aa5c648612a602e8c60341032374c3 rev=1 post_state=scheduled"));
    CHECK(test, !advice_leads_match("check whether the key for this channel is set on the server"));
    CHECK(test, !advice_leads_match("switch publishing on with switch_set"));
    CHECK(test, !advice_leads_match("switch publishing on with switch_set, or withdraw it"));
    CHECK(test, !advice_leads_match("leave the channel as it is: this text does not go out any more; `show` says why"));
    CHECK(test, !advice_leads_match("brand new phrasing: call edit now"));
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "leads_cover_known_sentences");
}

static void t_advice_outside_lead_stays_unknown(ctest_t *test) {
    advice_context context;
    memset(&context, 0, sizeof context);
    advice_stats_reset();
    advice_set_reporter(&advice_other_log_ops);
    advice_check_reply(test, &context, "do=check whether the key for this channel is set on the server\n");
    CHECK_EQ_U64(test, advice_stats_get()->unexpected, 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_EVERY, "unknown_lead_is_reported");
}

CTEST_SUITE("posting_advice_kit_other",
            {"other_program_totals_are_known", t_advice_other_program_totals_are_known},
            {"other_check_exact_is_green", t_advice_other_check_exact_is_green},
            {"other_check_one_too_high_is_red", t_advice_other_check_one_too_high_is_red},
            {"other_check_absent_case_is_zero", t_advice_other_check_absent_case_is_zero},
            {"row_reads_each_named_post_form", t_advice_row_reads_each_named_post_form},
            {"pub_id_follows_its_publication", t_advice_pub_id_follows_its_publication},
            {"row_of_own_post_stays_a_finding", t_advice_row_of_own_post_stays_a_finding},
            {"row_of_other_post_is_counted_not_a_finding", t_advice_row_of_other_post_is_counted_not_a_finding},
            {"taught_leads_are_read", t_advice_taught_leads_are_read},
            {"outside_lead_stays_unknown", t_advice_outside_lead_stays_unknown})
