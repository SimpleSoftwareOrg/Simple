#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/system/tests/posting_bench.h"

static posting_bench week_bench;

static uint32_t week_bench_alert_count(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(&week_bench);
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0u && alerts->records[slot].kind == kind) count += 1u;
    }
    return count;
}

static evstep_rc week_bench_rule_events(void) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    editorial_rule_cadence_set cadence = {.lead_s = 3600, .max_per_day = 4, .channel = 1, .pref_hour = 9};
    editorial_rule_week_batch rule = {.channel = 1, .enabled = 1};
    evstep_rc result = posting_bench_step(&week_bench, EDITORIAL_RULE_ZONE_SET, &zone, (uint32_t)sizeof zone);
    if (result != EVSTEP_DONE) return result;
    result = posting_bench_step(&week_bench, EDITORIAL_RULE_CADENCE_SET, &cadence, (uint32_t)sizeof cadence);
    if (result != EVSTEP_DONE) return result;
    return posting_bench_step(&week_bench, EDITORIAL_RULE_WEEK_BATCH_SET, &rule, (uint32_t)sizeof rule);
}

static evstep_rc week_bench_draft_post(uint32_t num, const char *text) {
    posting_bench_call call = {.num = num, .rev = 1u, .text = text, .actor = EDITORIAL_ORIGIN_SYSTEM};
    return posting_bench_draft(&week_bench, &call);
}

static evstep_rc week_bench_approve_post(uint32_t num) {
    posting_bench_call call = {.num = num, .rev = 1u, .person = 7u, .actor = EDITORIAL_ORIGIN_PERSON};
    return posting_bench_approve(&week_bench, &call);
}

static void t_week_batch_system_liveness_releases_and_alerts(ctest_t *test) {
    evwire_report report;
    CHECK(test, posting_bench_open(&week_bench, EVWIRE_STRICT, &report));
    CHECK_EQ_I64(test, week_bench_rule_events(), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_draft_post(1u, "Week batch first"), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_draft_post(2u, "Week batch second"), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_approve_post(1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 3599u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_SCHEDULED), 1);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_U64(test, week_bench_alert_count(POSTING_ALERT_WEEK_BATCH_INCOMPLETE), 1);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_PUB_DUE), 1);
    CHECK(test, posting_bench_pubs(&week_bench)->count >= 1u);
}

static void t_week_batch_system_releases_when_last_approved(ctest_t *test) {
    evwire_report report;
    CHECK(test, posting_bench_open(&week_bench, EVWIRE_STRICT, &report));
    CHECK_EQ_I64(test, week_bench_rule_events(), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_draft_post(1u, "Week batch first"), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_draft_post(2u, "Week batch second"), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_bench_approve_post(1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, week_bench_approve_post(2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_SCHEDULED), 2);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_U64(test, week_bench_alert_count(POSTING_ALERT_WEEK_BATCH_INCOMPLETE), 0);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 7200u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_PUB_DUE), 2);
}

CTEST_SUITE("posting_week_batch_system",
            {"liveness_releases_and_alerts", t_week_batch_system_liveness_releases_and_alerts},
            {"releases_when_last_approved", t_week_batch_system_releases_when_last_approved})
