#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

static posting_bench alerts_bench;
static unsigned char alerts_payload[1024];

static uint32_t alerts_count_kind(uint8_t kind) {
    const posting_alerts_state *state = posting_bench_alerts(&alerts_bench);
    uint32_t total = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (state->records[slot].active != 0 && state->records[slot].kind == kind) total += 1u;
    }
    return total;
}

static void alerts_send_manual_link(ctest_t *test, const uint8_t pub_id[16], const char *url) {
    assist_manual_link_recorded link = {.recorded_utc = POSTING_BENCH_START_UTC + 300, .person = 9u,
                                        .url_bytes = 35u, .channel = 6u};
    memcpy(link.pub_id, pub_id, 16);
    memcpy(alerts_payload, &link, sizeof link);
    memcpy(alerts_payload + sizeof link, url, 35u);
    CHECK_EQ_I64(test, posting_bench_step(&alerts_bench, ASSIST_MANUAL_LINK_RECORDED, alerts_payload,
                                          (uint32_t)sizeof link + 35u), EVSTEP_DONE);
}

static void t_manual_failure_alert_raised_and_closed(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 6u, .mode = 2u, .outcome_class = 0u, .service = 0u, .flags = 0u};
    e2e_post_spec spec = {.num = 11u, .channel = 6u, .mode = 2u, .has_image = 1u,
                          .text = "Manual copy text", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    static const char url[] = "https://manual.example.test/posts/9";
    CHECK(test, e2e_open(&alerts_bench));
    CHECK_EQ_I64(test, e2e_set_channel(&alerts_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&alerts_bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_seed_event_image(&alerts_bench, 11u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&alerts_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&alerts_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&alerts_bench, 2u);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_MANUAL_PACK), 1);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_PUB_WAIT), 1);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_DRAFT_WAIT), 0);
    e2e_pub_id_of(11u, 1u, 6u, pub_id);
    alerts_send_manual_link(test, pub_id, url);
    e2e_drain_editorial(&alerts_bench, 2u);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_MANUAL_PACK), 0);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_PUB_WAIT), 0);
}

static void t_draft_alert_raised_and_closed(ctest_t *test) {
    posting_bench_call call = {.num = 1u, .rev = 1u, .text = "Draft alert body", .person = 9u, .actor = 1u};
    CHECK(test, e2e_open(&alerts_bench));
    CHECK_EQ_I64(test, posting_bench_draft(&alerts_bench, &call), EVSTEP_DONE);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_DRAFT_WAIT), 1);
    call.actor = 2u;
    CHECK_EQ_I64(test, posting_bench_approve(&alerts_bench, &call), EVSTEP_DONE);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_DRAFT_WAIT), 0);
}

static void t_replay_rebuilds_the_same_alert_table(ctest_t *test) {
    posting_bench_call call = {.num = 2u, .rev = 1u, .text = "Replay alert body", .person = 9u, .actor = 1u};
    const posting_alerts_state *before;
    const posting_alerts_state *after;
    CHECK(test, e2e_open(&alerts_bench));
    CHECK_EQ_I64(test, posting_bench_draft(&alerts_bench, &call), EVSTEP_DONE);
    before = posting_bench_alerts(&alerts_bench);
    CHECK(test, before != NULL);
    CHECK(test, posting_bench_restart(&alerts_bench));
    after = posting_bench_alerts(&alerts_bench);
    CHECK(test, after != NULL);
    if (before == NULL || after == NULL) return;
    CHECK_EQ_MEM(test, before, sizeof *before, after, sizeof *after);
    CHECK_EQ_U64(test, alerts_count_kind(POSTING_ALERT_DRAFT_WAIT), 1);
}

CTEST_SUITE("posting_alerts_system",
            {"manual_failure_alert_raised_and_closed", t_manual_failure_alert_raised_and_closed},
            {"draft_alert_raised_and_closed", t_draft_alert_raised_and_closed},
            {"replay_rebuilds_the_same_alert_table", t_replay_rebuilds_the_same_alert_table})
