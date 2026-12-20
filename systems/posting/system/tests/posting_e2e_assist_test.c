#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

static posting_bench bench;
static unsigned char assist_payload[1024];

static void set_desk_playbook(ctest_t *test, uint8_t channel) {
    assist_playbook_set req = {.channel = channel, .name_bytes = 8u};
    req.playbook_hash[0] = 0x5Au;
    memcpy(assist_payload, &req, sizeof req);
    memcpy(assist_payload + sizeof req, "desk_pub", 8u);
    CHECK_EQ_I64(test, posting_bench_step(&bench, ASSIST_PLAYBOOK_SET, assist_payload, (uint32_t)sizeof req + 8u),
                 EVSTEP_DONE);
}

static void send_desk_report(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const uint8_t job_id[ASSIST_ID_BYTES], const char *url) {
    assist_job_reported report = {.lease_seq = 1u, .worker_id = 77u, .url_bytes = 33u, .channel = 7u, .result = 1u,
                                  .submitted = 1u};
    memcpy(report.job_id, job_id, ASSIST_ID_BYTES);
    memcpy(report.pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(assist_payload, &report, sizeof report);
    memcpy(assist_payload + sizeof report, url, 33u);
    CHECK_EQ_I64(test, posting_bench_step(&bench, ASSIST_JOB_REPORTED, assist_payload, (uint32_t)sizeof report + 33u),
                 EVSTEP_DONE);
}

static void send_manual_link(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES], const char *url) {
    assist_manual_link_recorded link = {.recorded_utc = POSTING_BENCH_START_UTC + 300, .person = 9u,
                                        .url_bytes = 35u, .channel = 6u};
    memcpy(link.pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(assist_payload, &link, sizeof link);
    memcpy(assist_payload + sizeof link, url, 35u);
    CHECK_EQ_I64(test, posting_bench_step(&bench, ASSIST_MANUAL_LINK_RECORDED, assist_payload,
                                          (uint32_t)sizeof link + 35u), EVSTEP_DONE);
}

static void t_desk_channel_opened_claimed_reported_live(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 7u, .mode = 3u, .outcome_class = 4u, .service = 0u, .flags = 0u};
    e2e_post_spec spec = {.num = 10u, .channel = 7u, .mode = 3u, .text = "Desk post copy",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_claimed claim = {.lease_seq = 1u, .lease_end_utc = POSTING_BENCH_START_UTC + 1000, .worker_id = 77u};
    static const char url[] = "https://desk.example.test/posts/1";
    const publications_record *rec;
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    set_desk_playbook(test, 7u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, desk_jobs_open_count(posting_bench_desk(&bench)), 1u);
    e2e_pub_id_of(10u, 1u, 7u, pub_id);
    CHECK(test, desk_jobs_job_key(pub_id, job_id));
    memcpy(claim.job_id, job_id, ASSIST_ID_BYTES);
    CHECK_EQ_I64(test, posting_bench_step(&bench, ASSIST_JOB_CLAIMED, &claim, sizeof claim), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 2u);
    send_desk_report(test, pub_id, job_id, url);
    e2e_drain_editorial(&bench, 2u);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK_EQ_U64(test, rec->confirmed, 1u);
    CHECK(test, core_str_eq(publications_url(posting_bench_pubs(&bench), rec), core_str_from_cstr(url)));
}

static void t_manual_channel_pack_link_recorded_live(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 6u, .mode = 2u, .outcome_class = 3u, .service = 0u, .flags = 0u};
    e2e_post_spec spec = {.num = 11u, .channel = 6u, .mode = 2u, .text = "Manual copy text",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    static const char url[] = "https://manual.example.test/posts/9";
    const publications_record *rec;
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, manual_open_count(posting_bench_manual(&bench)), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, ASSIST_MANUAL_ALERTED), 1u);
    e2e_drain_editorial(&bench, 2u);
    e2e_pub_id_of(11u, 1u, 6u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 6u);
    CHECK_EQ_U64(test, rec->reason, 1u);
    send_manual_link(test, pub_id, url);
    e2e_drain_editorial(&bench, 2u);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK(test, core_str_eq(publications_url(posting_bench_pubs(&bench), rec), core_str_from_cstr(url)));
}

static void watch_miss_twice_and_check_gone(ctest_t *test) {
    e2e_answer_spec ans_empty = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"data\":[]}"};
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 601u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_WATCH_STARTED), 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&bench, &ans_empty), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 601u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_WATCH_STARTED), 2u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&bench, &ans_empty), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_GONE), 1u);
    CHECK(test, e2e_area_has_alert(&bench, 4u, 5u));
}

static void t_watcher_reports_live_post_gone(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 4u, .mode = 1u, .outcome_class = 1u, .service = 4u, .flags = 0u};
    e2e_answer_spec ans_ok = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"id\":\"100000000001_555\"}"};
    e2e_post_spec spec = {.num = 12u, .channel = 4u, .mode = 1u, .text = "Watched social post",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 4u, 2u, "100000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 4u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&bench, &ans_ok), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(12u, 1u, 4u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    watch_miss_twice_and_check_gone(test);
}

CTEST_SUITE("posting_e2e_assist",
            {"desk_channel_opened_claimed_reported_live", t_desk_channel_opened_claimed_reported_live},
            {"manual_channel_pack_link_recorded_live", t_manual_channel_pack_link_recorded_live},
            {"watcher_reports_live_post_gone", t_watcher_reports_live_post_gone})
