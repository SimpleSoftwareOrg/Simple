#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

static posting_bench posting_refresh_bench;

static void posting_refresh_seed_calendar(ctest_t *test, uint32_t num, const char *title) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    calendar_event_set core;
    calendar_put_name named;
    unsigned char named_buf[sizeof(calendar_put_name) + 32];
    size_t title_len = strlen(title);
    posting_bench_id(event_id, 0x20u, num);
    memset(&core, 0, sizeof core);
    memcpy(core.event_id, event_id, CALENDAR_ID_BYTES);
    core.start_utc = POSTING_BENCH_START_UTC + 7200;
    core.end_utc = core.start_utc + 3600;
    core.brand = 1u;
    core.status = 1u;
    CHECK_EQ_I64(test, posting_bench_routed(&posting_refresh_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                            &core, sizeof core), EVSTEP_DONE);
    memset(&named, 0, sizeof named);
    memcpy(named.event_id, event_id, CALENDAR_ID_BYTES);
    named.text_bytes = (uint16_t)title_len;
    memcpy(named_buf, &named, sizeof named);
    memcpy(named_buf + sizeof named, title, title_len);
    CHECK_EQ_I64(test, posting_bench_routed(&posting_refresh_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                            named_buf, (uint32_t)sizeof named + (uint32_t)title_len),
                 EVSTEP_DONE);
}

static void posting_refresh_setup(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 3u, .mode = 1u, .outcome_class = 1u, .service = 3u, .flags = 0u};
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK(test, e2e_open(&posting_refresh_bench));
    CHECK_EQ_I64(test, posting_bench_step(&posting_refresh_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_refresh_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&posting_refresh_bench, 3u, EDITORIAL_ROUTE_ID_ACCOUNT, "100001"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&posting_refresh_bench, 3u, EDITORIAL_ROUTE_ID_LOCATION, "200002"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&posting_refresh_bench, 3u, 1u), EVSTEP_DONE);
    posting_refresh_seed_calendar(test, 100u, "Winter Show Zero");
    posting_refresh_seed_calendar(test, 101u, "Winter Show One");
    posting_refresh_seed_calendar(test, 102u, "Winter Show Two");
    posting_refresh_seed_calendar(test, 103u, "Winter Show Three");
    posting_refresh_seed_calendar(test, 104u, "Winter Show Four");
}

static void posting_refresh_answer_latest(ctest_t *test, const e2e_answer_spec *spec) {
    CHECK_EQ_I64(test, e2e_answer_latest_go(&posting_refresh_bench, spec), EVSTEP_DONE);
}

static void posting_refresh_answer_captured(ctest_t *test) {
    outcall_answered ans;
    uint64_t go_seq = e2e_latest_go_seq(&posting_refresh_bench, 0u);
    memset(&ans, 0, sizeof ans);
    ans.go_seq = go_seq;
    ans.status = 200u;
    ans.outcome = 0u;
    ans.exchanged = 1u;
    ans.captured = 1u;
    ans.plain_count = 1u;
    ans.plain_state[0] = 1u;
    ans.plain_number[0] = 3599u;
    CHECK(test, go_seq != 0u);
    CHECK_EQ_I64(test, posting_bench_step(&posting_refresh_bench, CHANNELS_OUTCALL_ANSWERED, &ans, sizeof ans),
                 EVSTEP_DONE);
}

static void posting_refresh_first_token(ctest_t *test) {
    static const char live_body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/live100\",\"state\":\"LIVE\"}";
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = live_body};
    e2e_post_spec spec = {.num = 100u, .channel = 3u, .mode = 1u, .text = "Post before the expiry",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_refresh_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    posting_refresh_answer_latest(test, &answer);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_refresh_bench, EDITORIAL_CLOCK_TICK, 1000u), EVSTEP_DONE);
}

static void posting_refresh_send_two_posts(ctest_t *test) {
    e2e_post_spec first = {.num = 101u, .channel = 3u, .mode = 1u, .text = "First refresh post",
                           .due_utc = POSTING_BENCH_START_UTC + 50};
    e2e_post_spec second = {.num = 102u, .channel = 3u, .mode = 1u, .text = "Second waiting post",
                            .due_utc = POSTING_BENCH_START_UTC + 50};
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_refresh_bench, &first), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_refresh_bench, &second), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "Winter Show One"));
}

static void posting_refresh_answer_unauthorized(ctest_t *test) {
    static const char unauthorized_body[] =
        "{\"error\":{\"code\":401,\"message\":\"Invalid credentials\",\"status\":\"UNAUTHENTICATED\"}}";
    e2e_answer_spec answer = {.status = 401u, .outcome = 0u, .exchanged = 1u, .body = unauthorized_body};
    posting_refresh_answer_latest(test, &answer);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->halted, 1u);
}

static void posting_refresh_run_refresh(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_channels_only(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 4u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "oauth2.googleapis.com"));
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "grant_type=refresh_token"));
    posting_refresh_answer_captured(test);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->halted, 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->refresh_used, 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_ALERT), 0u);
}

static void posting_refresh_send_waiting_post(ctest_t *test) {
    static const char live_body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example.test/live99\"}";
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = live_body};
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 5u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "Second waiting post"));
    posting_refresh_answer_latest(test, &answer);
    e2e_drain_editorial(&posting_refresh_bench, 8u);
}

static void posting_refresh_second_expiry_schedule(ctest_t *test) {
    e2e_post_spec third = {.num = 103u, .channel = 3u, .mode = 1u, .text = "Third refresh post",
                           .due_utc = POSTING_BENCH_START_UTC + 50};
    e2e_post_spec fourth = {.num = 104u, .channel = 3u, .mode = 1u, .text = "Fourth refresh post",
                            .due_utc = POSTING_BENCH_START_UTC + 50};
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_refresh_bench, EDITORIAL_CLOCK_TICK, 1000u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_refresh_bench, &third), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_refresh_bench, &fourth), EVSTEP_DONE);
}

static void posting_refresh_second_expiry_expire(ctest_t *test) {
    static const char unauthorized_body[] =
        "{\"error\":{\"code\":401,\"message\":\"Invalid credentials\",\"status\":\"UNAUTHENTICATED\"}}";
    e2e_answer_spec answer = {.status = 401u, .outcome = 0u, .exchanged = 1u, .body = unauthorized_body};
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 6u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "Third refresh post"));
    posting_refresh_answer_latest(test, &answer);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->halted, 1u);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->refresh_used, 0u);
}

static void posting_refresh_second_expiry_refresh(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_channels_only(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 7u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "grant_type=refresh_token"));
    posting_refresh_answer_captured(test);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->halted, 0u);
    CHECK_EQ_U64(test, chan_sync_channel_of(posting_bench_sync(&posting_refresh_bench), 3u)->refresh_used, 1u);
}

static void posting_refresh_second_expiry_post(ctest_t *test) {
    static const char live_body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/live104\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example.test/live104\"}";
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = live_body};
    uint8_t fourth_pub[EDITORIAL_ID_BYTES];
    const publications_record *fourth_rec;
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_refresh_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_OUTCALL_REQUEST), 8u);
    CHECK(test, e2e_area_has_request_text(&posting_refresh_bench, "Fourth refresh post"));
    posting_refresh_answer_latest(test, &answer);
    e2e_drain_editorial(&posting_refresh_bench, 8u);
    e2e_pub_id_of(104u, 1u, 3u, fourth_pub);
    fourth_rec = publications_by_id(posting_bench_pubs(&posting_refresh_bench), fourth_pub);
    CHECK(test, fourth_rec != NULL);
    CHECK_EQ_U64(test, fourth_rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&posting_refresh_bench), fourth_rec),
                            core_str_from_cstr("live104")));
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_ALERT), 0u);
}

static void t_posting_refresh_expired_token_refreshes_and_posts(ctest_t *test) {
    uint8_t first_pub[EDITORIAL_ID_BYTES];
    uint8_t second_pub[EDITORIAL_ID_BYTES];
    const publications_record *first_rec;
    const publications_record *second_rec;
    posting_refresh_setup(test);
    posting_refresh_first_token(test);
    posting_refresh_send_two_posts(test);
    posting_refresh_answer_unauthorized(test);
    posting_refresh_run_refresh(test);
    posting_refresh_send_waiting_post(test);
    e2e_pub_id_of(101u, 1u, 3u, first_pub);
    e2e_pub_id_of(102u, 1u, 3u, second_pub);
    first_rec = publications_by_id(posting_bench_pubs(&posting_refresh_bench), first_pub);
    second_rec = publications_by_id(posting_bench_pubs(&posting_refresh_bench), second_pub);
    CHECK(test, first_rec != NULL && second_rec != NULL);
    CHECK_EQ_U64(test, first_rec->state, 5u);
    CHECK_EQ_U64(test, second_rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&posting_refresh_bench), second_rec),
                            core_str_from_cstr("live99")));
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_refresh_bench, CHANNELS_ALERT), 0u);
    posting_refresh_second_expiry_schedule(test);
    posting_refresh_second_expiry_expire(test);
    posting_refresh_second_expiry_refresh(test);
    posting_refresh_second_expiry_post(test);
}

CTEST_SUITE("posting_refresh_system",
            {"expired_token_refreshes_and_posts", t_posting_refresh_expired_token_refreshes_and_posts})
