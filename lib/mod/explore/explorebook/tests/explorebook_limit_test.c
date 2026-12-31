#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run limit_run;
static explorebook_test_opened_out opened_out;

static const explorebook_test_target_args app_target = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args fuzz_target = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 0, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_RANDOM_INPUT, .is_on = 1, .live = 1, .name = "lib/fmt:fuzz"};

static void open_with_two_targets(void) {
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_number = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&limit_run, &app_target, &fuzz_target);
    explorebook_test_promote_rule(&limit_run, 1, &ref);
}

static uint64_t open_limit_case(uint64_t cause, uint8_t came_back) {
    explorebook_test_simple_case_args args = {.version = 1, .cause = cause, .rule_part = 55, .target = 1,
                                              .rule_number = 1, .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3,
                                              .came_back = came_back};
    return explorebook_test_open_simple_case(&limit_run, &args);
}

static void open_nineteen_cases(ctest_t *test) {
    for (uint32_t idx = 1; idx <= 19; idx++) {
        uint64_t opened = open_limit_case(1000 + idx, idx == 5 ? 2 : 3);
        CHECK(test, opened != 0);
        if (idx != 5) continue;
        explorebook_test_closed_args close_args = {.case_number = opened, .version = 1, .cause = 1000 + idx,
                                                   .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
                                                   .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
        CHECK(test, explorebook_test_close_case(&limit_run, &close_args) == EVTEST_OK);
    }
}

static void open_twenty_cases(ctest_t *test, uint64_t base) {
    for (uint32_t idx = 1; idx <= 20; idx++) {
        CHECK(test, open_limit_case(base + idx, 3) != 0);
    }
}

static void t_r1_default_limit_is_twenty_and_starts_off(ctest_t *test) {
    explorebook_test_switch_args turn_on = {.answer_to = 1, .target = 0, .person = 1, .is_on = 1,
                                            .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_open(&limit_run));
    CHECK(test, explorebook_test_start(&limit_run, 1, 1798100000) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_book(&limit_run)->limit, EXPLOREBOOK_DEFAULT_LIMIT);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&limit_run), 1));
    CHECK(test, explorebook_test_target(&limit_run, &app_target) == EVTEST_OK);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&limit_run), 1));
    CHECK(test, explorebook_test_switch(&limit_run, &turn_on) == EVTEST_OK);
    CHECK(test, explorebook_target_is_on(explorebook_test_book(&limit_run), 1));
}

static void t_r1_the_21st_cause_opens_no_case_and_everything_is_paused(ctest_t *test) {
    ev_head head;
    explore_paused paused;
    open_with_two_targets();
    open_nineteen_cases(test);
    explorebook_test_found_args wait_find = {.version = 1, .cause = 2001, .rule_part = 55, .target = 1, .steps = 10,
                                             .rule_number = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                             .way = EXPLORE_WAY_USED, .rule_text = "text_overlap"};
    uint64_t wait_seq = explorebook_test_found(&limit_run, &wait_find);
    CHECK(test, open_limit_case(1020, 3) != 0);
    CHECK(test, explorebook_test_last_paused(&limit_run, &head, &paused));
    CHECK_EQ_U64(test, paused.why, EXPLORE_PAUSE_LIMIT);
    CHECK_EQ_U64(test, paused.is_on, 1);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&limit_run), 1));
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&limit_run), 2));
    CHECK(test, explorebook_find_wait_by_find(explorebook_test_book(&limit_run), wait_seq) != NULL);
    explorebook_test_checked_args chk = {.find = wait_seq, .cause = 2001, .steps = 3, .runs = 3, .came_back = 3,
                                         .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 8,
                                         .list_bytes = 128};
    CHECK(test, explorebook_test_checked(&limit_run, &chk) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&limit_run, EXPLOREBOOK_BIND_CASE_OPENED), 20);
    CHECK(test, explorebook_find_cause(explorebook_test_book(&limit_run), 2001)->has_checked == 1);
}

static void t_r1_closing_cases_does_not_restart_and_waiting_stays(ctest_t *test) {
    open_with_two_targets();
    open_twenty_cases(test, 3000);
    CHECK(test, explorebook_test_last_opened(&limit_run, &opened_out));
    explorebook_test_closed_args close_args = {.case_number = opened_out.head.seq, .version = 1, .cause = 3020,
                                               .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
                                               .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    CHECK(test, explorebook_test_close_case(&limit_run, &close_args) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_book(&limit_run)->cases_since_limit, 20);
    CHECK(test, explorebook_test_book(&limit_run)->limit_paused == 1);
    CHECK(test, !explorebook_target_is_on(explorebook_test_book(&limit_run), 1));
    CHECK(test, open_limit_case(3099, 3) == 0);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&limit_run, EXPLOREBOOK_BIND_CASE_OPENED), 20);
}

typedef struct direct_emit_ctx {
    unsigned char buf[128];
    uint16_t kind;
    uint32_t len;
    uint32_t count;
} direct_emit_ctx;

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    direct_emit_ctx *ctx = out->host;
    if (len > sizeof ctx->buf) return NULL;
    ctx->kind = kind;
    ctx->len = len;
    return ctx->buf;
}

static void direct_commit(ev_out *out) {
    direct_emit_ctx *ctx = out->host;
    ctx->count++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};

static void check_direct_program_refused(ctest_t *test) {
    direct_emit_ctx ctx = {.count = 0};
    uint16_t slots[EXPLOREBOOK_BIND_COUNT];
    for (uint16_t slot = 0; slot < EXPLOREBOOK_BIND_COUNT; slot++) slots[slot] = explorebook_test_kind(slot);
    ev_view_read read = {.state = explorebook_test_book(&limit_run), .bytes = sizeof(explorebook_book)};
    ev_view view = {.reads = &read, .read_count = 1, .slots = slots, .slot_count = EXPLOREBOOK_BIND_COUNT};
    ev_out out = {.ops = &direct_out_ops, .host = &ctx};
    ev_head input_head = {.len = sizeof(explore_limit_set), .kind = explorebook_test_kind(EXPLOREBOOK_BIND_LIMIT_SET),
                          .seq = 900, .time_us = 1798100000000000LL};
    explore_limit_set bad = {.answer_to = 77, .limit = 50, .person = 1, .caller = EXPLORE_CALLER_PROGRAM};
    unsigned char raw[sizeof bad];
    explore_refused refused;
    memcpy(raw, &bad, sizeof bad);
    explorebook_module.handlers[5].handle(&view, &input_head, raw, &out);
    CHECK_EQ_U64(test, ctx.count, 1);
    memcpy(&refused, ctx.buf, sizeof refused);
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_ONLY_A_PERSON);
    CHECK_EQ_U64(test, refused.answer_to, 77);
}

static void t_r1_only_a_person_raises_the_limit(ctest_t *test) {
    ev_head head;
    explore_paused paused;
    static const explorebook_test_limit_args bad = {.answer_to = 77, .limit = 50, .person = 1, .caller = EXPLORE_CALLER_PROGRAM};
    static const explorebook_test_limit_args good = {.answer_to = 88, .limit = 50, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    open_with_two_targets();
    open_twenty_cases(test, 4000);
    CHECK(test, explorebook_test_limit(&limit_run, &bad) == EVTEST_INVALID);
    CHECK_EQ_U64(test, explorebook_test_book(&limit_run)->limit, 20);
    CHECK(test, explorebook_test_book(&limit_run)->limit_paused == 1);
    check_direct_program_refused(test);
    CHECK(test, explorebook_test_limit(&limit_run, &good) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_book(&limit_run)->limit, 50);
    CHECK_EQ_U64(test, explorebook_test_book(&limit_run)->cases_since_limit, 0);
    CHECK(test, explorebook_test_last_paused(&limit_run, &head, &paused));
    CHECK_EQ_U64(test, paused.why, EXPLORE_PAUSE_LIMIT);
    CHECK_EQ_U64(test, paused.is_on, 0);
    CHECK(test, open_limit_case(4099, 3) != 0);
}

CTEST_SUITE("explorebook_limit",
            {"r1_default_limit_is_twenty_and_starts_off", t_r1_default_limit_is_twenty_and_starts_off},
            {"r1_the_21st_cause_opens_no_case_and_everything_is_paused",
             t_r1_the_21st_cause_opens_no_case_and_everything_is_paused},
            {"r1_closing_cases_does_not_restart_and_waiting_stays",
             t_r1_closing_cases_does_not_restart_and_waiting_stays},
            {"r1_only_a_person_raises_the_limit", t_r1_only_a_person_raises_the_limit})
