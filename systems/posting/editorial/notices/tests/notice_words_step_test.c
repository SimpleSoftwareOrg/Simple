#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notice_words_bench.h"

enum { STEP_REASONS = POSTING_ALERT_REASON_ATTENTION_MAX, STEP_NAME_MAX = 32 };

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
    record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_PUB_WAIT, EDITORIAL_WAIT_UNKNOWN);
    CHECK(test, step_starts(notice_bench_step(&step_bench, record),
                            "do nothing else with this post first; look whether it is online, then call resolve"));
}

static void t_notice_step_of_a_later_kind_leads_to_alerts(ctest_t *test) {
    const posting_alert_record *record;
    notice_bench_open(&step_bench);
    record = notice_bench_add(&step_bench, 1u, POSTING_ALERT_MAX + 1u, 0u);
    CHECK_EQ_STR(test, notice_bench_step(&step_bench, record), "look at it with alerts");
}

CTEST_SUITE("notice_words_step",
            {"is_the_step_of_alerts_for_every_kind", t_notice_step_is_the_step_of_alerts_for_every_kind},
            {"is_the_step_of_alerts_for_the_other_kinds", t_notice_step_is_the_step_of_alerts_for_the_other_kinds},
            {"names_the_hand_only_where_simple_cannot", t_notice_step_names_the_hand_only_where_simple_cannot},
            {"leaves_an_unclear_post_alone_first", t_notice_step_leaves_an_unclear_post_alone_first},
            {"of_a_later_kind_leads_to_alerts", t_notice_step_of_a_later_kind_leads_to_alerts})
