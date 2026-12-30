#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notice_words_bench.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

enum { STEP_REASONS = POSTING_ALERT_REASON_ATTENTION_MAX, STEP_NAME_MAX = 32, STEP_GATE_PARTS = 8 };

static notice_words_bench step_bench;

static bool step_starts(const char *text, const char *word) {
    return strncmp(text, word, strlen(word)) == 0;
}

static bool step_same_advice(const char *row, const char *step) {
    const char *advice = strstr(row, " do=");
    if (advice == NULL) return false;
    return step_starts(advice + strlen(" do="), step);
}

static bool step_names_action(const char *row, const char *step) {
    char name[STEP_NAME_MAX] = {0};
    const char *action = strstr(row, " action=");
    if (action == NULL) return false;
    action += strlen(" action=");
    for (size_t place = 0; place + 1u < sizeof name && action[place] != ' ' && action[place] != '\n'; place++) {
        name[place] = action[place];
    }
    if (strcmp(name, "review") == 0) return strstr(step, "alerts") != NULL;
    return strstr(step, name) != NULL;
}

static void step_check(ctest_t *test, uint8_t kind, uint8_t reason) {
    const posting_alert_record *record;
    const char *row;
    const char *step;
    notice_bench_clear(&step_bench);
    record = notice_bench_add(&step_bench, 1u, kind, reason);
    row = notice_bench_tool(&step_bench);
    step = notice_bench_step(&step_bench, record);
    CHECK(test, strlen(step) > 0u);
    if (strstr(row, " do=") != NULL) CHECK(test, step_same_advice(row, step));
    else CHECK(test, step_names_action(row, step));
    if (strstr(step, "by hand") != NULL && kind != POSTING_ALERT_MANUAL_PACK && kind != POSTING_ALERT_PUB_WAIT) {
        CHECK(test, strstr(row, "by hand") != NULL);
    }
}

static void step_kinds(ctest_t *test, uint8_t first, uint8_t last) {
    notice_bench_open(&step_bench);
    posting_view_bench_alerts()->switched_on = UINT16_MAX;
    for (uint8_t kind = first; kind <= last; kind++) {
        for (uint8_t reason = 0u; reason <= STEP_REASONS; reason++) step_check(test, kind, reason);
    }
}

static void t_notice_step_is_the_step_of_alerts_for_every_kind(ctest_t *test) {
    step_kinds(test, 1u, POSTING_ALERT_MAX / 2u);
}

static void t_notice_step_is_the_step_of_alerts_for_the_other_kinds(ctest_t *test) {
    step_kinds(test, POSTING_ALERT_MAX / 2u + 1u, POSTING_ALERT_MAX);
}

static void t_notice_step_names_the_hand_only_where_simple_cannot(ctest_t *test) {
    posting_content_channel *channel;
    const posting_alert_record *record;
    notice_bench_open(&step_bench);
    posting_view_bench_alerts()->switched_on = UINT16_MAX;
    record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT_CANCELLED);
    CHECK(test, strstr(notice_bench_step(&step_bench, record), "remove it by hand") != NULL);
    channel = &posting_view_bench_content()->channels[NOTICE_BENCH_CHANNEL - 1u];
    channel->has_desc = 1u;
    channel->desc.mode = EDITORIAL_MODE_API;
    channel->desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    CHECK_EQ_STR(test, notice_bench_step(&step_bench, record), "if it should not stay online, call withdraw to take it down");
    CHECK(test, step_same_advice(notice_bench_tool(&step_bench), notice_bench_step(&step_bench, record)));
}

static void t_notice_step_leaves_an_unclear_post_alone_first(ctest_t *test) {
    const posting_alert_record *record;
    notice_bench_open(&step_bench);
    posting_view_bench_alerts()->switched_on = UINT16_MAX;
    record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_PUB_WAIT, EDITORIAL_WAIT_UNKNOWN);
    CHECK(test, step_starts(notice_bench_step(&step_bench, record),
                            "do nothing else with this post first; look whether it is online, then call resolve"));
}

static void t_notice_step_of_a_later_kind_leads_to_alerts(ctest_t *test) {
    const posting_alert_record *record;
    notice_bench_open(&step_bench);
    posting_view_bench_alerts()->switched_on = UINT16_MAX;
    record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_MAX + 1u, 0u);
    CHECK_EQ_STR(test, notice_bench_step(&step_bench, record), "look at it with alerts");
}

static const char STEP_GATE[] = "; at the end switch publishing on with switch_set, until then nothing goes out there";

static char step_open_row[4096];

static const char *step_row(uint8_t kind, uint8_t reason, uint16_t switched_on) {
    notice_bench_clear(&step_bench);
    (void)notice_bench_add(&step_bench, 1u, kind, reason);
    posting_view_bench_alerts()->switched_on = switched_on;
    return notice_bench_tool(&step_bench);
}

static bool step_only_gained_the_gate(const char *row, const char *open) {
    const char *gate = strstr(row, STEP_GATE);
    if (gate == NULL) return strcmp(row, open) == 0;
    const size_t before = (size_t)(gate - row);
    return strncmp(row, open, before) == 0 && strcmp(gate + strlen(STEP_GATE), open + before) == 0;
}

static bool step_stays_off(const char *row, const char *open, const char *promise) {
    const char *words = posting_halt_next_words(POSTING_HALT_NEXT_STAYS_OFF);
    const size_t before = (size_t)(promise - open);
    if (strncmp(row, open, before) != 0 || strncmp(row + before, words, strlen(words)) != 0) return false;
    return strcmp(row + before + strlen(words), promise + strlen(posting_halt_next_words(POSTING_HALT_NEXT_GOES_ON))) == 0;
}

static bool step_only_the_switch_shows(const char *row, const char *open) {
    const char *promise = strstr(open, posting_halt_next_words(POSTING_HALT_NEXT_GOES_ON));
    return promise == NULL ? step_only_gained_the_gate(row, open) : step_stays_off(row, open, promise);
}

static bool step_gate_check(ctest_t *test, uint8_t kind, uint8_t reason) {
    const uint16_t own = (uint16_t)(1u << (NOTICE_BENCH_CHANNEL - 1u));
    (void)snprintf(step_open_row, sizeof step_open_row, "%s", step_row(kind, reason, UINT16_MAX));
    CHECK(test, strstr(step_open_row, STEP_GATE) == NULL);
    CHECK_EQ_STR(test, step_row(kind, reason, own), step_open_row);
    const char *shut = step_row(kind, reason, (uint16_t)(UINT16_MAX ^ own));
    CHECK(test, step_only_the_switch_shows(shut, step_open_row));
    return strstr(shut, STEP_GATE) != NULL;
}

static const uint8_t STEP_GATED_KINDS[] = {
    POSTING_ALERT_CHANNEL_HALTED, POSTING_ALERT_REFRESH_FAILED, POSTING_ALERT_POST_GONE, POSTING_ALERT_REJECTED_AFTER,
    POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_POST_MISSED, POSTING_ALERT_APPROVAL_LOST, POSTING_ALERT_POST_FAILED,
    POSTING_ALERT_LOOK_FAILED, POSTING_ALERT_WEEK_CHANGED};

static bool step_is_listed_as_gated(uint8_t kind) {
    for (size_t index = 0u; index < sizeof STEP_GATED_KINDS / sizeof STEP_GATED_KINDS[0]; index++) {
        if (STEP_GATED_KINDS[index] == kind) return true;
    }
    return false;
}

static void step_gate_kinds(ctest_t *test, uint8_t part) {
    notice_bench_open(&step_bench);
    for (uint8_t kind = (uint8_t)(1u + part); kind <= POSTING_ALERT_MAX; kind = (uint8_t)(kind + STEP_GATE_PARTS)) {
        bool is_gated = false;
        for (uint8_t reason = 0u; reason <= STEP_REASONS; reason++) is_gated = step_gate_check(test, kind, reason) || is_gated;
        CHECK_EQ_U64(test, is_gated, step_is_listed_as_gated(kind));
    }
}

static void t_notice_step_gate_of_the_first_kinds(ctest_t *test) {
    step_gate_kinds(test, 0u);
}

static void t_notice_step_gate_of_the_second_kinds(ctest_t *test) {
    step_gate_kinds(test, 1u);
}

static void t_notice_step_gate_of_the_third_kinds(ctest_t *test) {
    step_gate_kinds(test, 2u);
}

static void t_notice_step_gate_of_the_fourth_kinds(ctest_t *test) {
    step_gate_kinds(test, 3u);
}

static void t_notice_step_gate_of_the_fifth_kinds(ctest_t *test) {
    step_gate_kinds(test, 4u);
}

static void t_notice_step_gate_of_the_sixth_kinds(ctest_t *test) {
    step_gate_kinds(test, 5u);
}

static void t_notice_step_gate_of_the_seventh_kinds(ctest_t *test) {
    step_gate_kinds(test, 6u);
}

static void t_notice_step_gate_of_the_eighth_kinds(ctest_t *test) {
    step_gate_kinds(test, 7u);
}

static void t_notice_step_of_a_changed_week_is_the_one_the_post_can_take(ctest_t *test) {
    static const uint8_t states[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    notice_bench_open(&step_bench);
    const posting_alert_record *record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_WEEK_CHANGED, 0u);
    for (size_t index = 0u; index < sizeof states / sizeof states[0]; index++) {
        posting_view_bench_posts()->entries[0].state = states[index];
        CHECK(test, strstr(notice_bench_step(&step_bench, record), "call withdraw, then edit, approve and schedule") != NULL);
    }
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    CHECK(test, strstr(notice_bench_step(&step_bench, record), "call edit, then approve") != NULL);
}

CTEST_SUITE("notice_words_step",
            {"gate_of_the_first_kinds", t_notice_step_gate_of_the_first_kinds},
            {"gate_of_the_second_kinds", t_notice_step_gate_of_the_second_kinds},
            {"gate_of_the_third_kinds", t_notice_step_gate_of_the_third_kinds},
            {"gate_of_the_fourth_kinds", t_notice_step_gate_of_the_fourth_kinds},
            {"gate_of_the_fifth_kinds", t_notice_step_gate_of_the_fifth_kinds},
            {"gate_of_the_sixth_kinds", t_notice_step_gate_of_the_sixth_kinds},
            {"gate_of_the_seventh_kinds", t_notice_step_gate_of_the_seventh_kinds},
            {"gate_of_the_eighth_kinds", t_notice_step_gate_of_the_eighth_kinds},
            {"is_the_step_of_alerts_for_every_kind", t_notice_step_is_the_step_of_alerts_for_every_kind},
            {"is_the_step_of_alerts_for_the_other_kinds", t_notice_step_is_the_step_of_alerts_for_the_other_kinds},
            {"names_the_hand_only_where_simple_cannot", t_notice_step_names_the_hand_only_where_simple_cannot},
            {"leaves_an_unclear_post_alone_first", t_notice_step_leaves_an_unclear_post_alone_first},
            {"of_a_later_kind_leads_to_alerts", t_notice_step_of_a_later_kind_leads_to_alerts},
            {"of_a_changed_week_is_the_one_the_post_can_take", t_notice_step_of_a_changed_week_is_the_one_the_post_can_take})
