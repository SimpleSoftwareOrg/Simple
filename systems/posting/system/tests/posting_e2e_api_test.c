#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

static posting_bench bench;

static const char tg_ok_body[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char tg_429_body[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":360}}";
static const char tg_400_body[] =
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad entity text\"}";

static evstep_rc ans_ok(const char *body) {
    e2e_answer_spec ans = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = body};
    return e2e_answer_latest_go(&bench, &ans);
}

static evstep_rc ans_code(uint16_t status, uint8_t outcome, const char *body) {
    e2e_answer_spec ans = {.status = status, .outcome = outcome, .exchanged = 1u, .body = body};
    return e2e_answer_latest_go(&bench, &ans);
}

static void setup_telegram(ctest_t *test, uint8_t switch_on) {
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 0u};
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 1u, switch_on), EVSTEP_DONE);
}

static void t_api_live_telegram_end_to_end(ctest_t *test) {
    e2e_post_spec spec = {.num = 1u, .channel = 1u, .mode = 1u, .text = "Winter band tonight",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, e2e_area_has_request_text(&bench, "Winter band tonight"));
    CHECK_EQ_I64(test, ans_ok(tg_ok_body), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(1u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&bench), rec),
                            core_str_from_cstr("-1009998887776:42")));
}

static void t_api_live_telegram_with_restart(ctest_t *test) {
    e2e_post_spec spec = {.num = 2u, .channel = 1u, .mode = 1u, .text = "Restart live check",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, posting_bench_restart(&bench));
    CHECK(test, e2e_area_has_alert(&bench, 1u, 4u));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    e2e_drain_editorial(&bench, 4u);
    e2e_pub_id_of(2u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 6u);
    CHECK_EQ_U64(test, rec->reason, 2u);
}

static void t_switch_off_waits_and_survives_restart(ctest_t *test) {
    e2e_post_spec spec = {.num = 3u, .channel = 1u, .mode = 1u, .text = "Held post text",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    setup_telegram(test, 0u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 5u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 0u);
    CHECK_EQ_U64(test, chan_sync_waiting(posting_bench_sync(&bench), 1u).switch_off, 1u);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 5u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 0u);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
}

static void t_rate_limit_holds_and_retries_after_restart(ctest_t *test) {
    e2e_post_spec spec = {.num = 4u, .channel = 1u, .mode = 1u, .text = "Rate limited post",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, ans_code(429u, 0u, tg_429_body), EVSTEP_DONE);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 60u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 360u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK_EQ_I64(test, ans_ok(tg_ok_body), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(4u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
}

static void t_content_refusal_carries_far_side_words(ctest_t *test) {
    e2e_post_spec spec = {.num = 5u, .channel = 1u, .mode = 1u, .text = "Refused post text",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, ans_code(400u, 0u, tg_400_body), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_REFUSAL_TEXT), 1u);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(5u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 4u);
    CHECK_EQ_U64(test, rec->retryable, 0u);
    CHECK(test, core_str_eq(publications_text(posting_bench_pubs(&bench), rec),
                            core_str_from_cstr("Bad entity text")));
}

static void t_unknown_on_record_only_waits_person_without_repeat(ctest_t *test) {
    e2e_post_spec spec = {.num = 6u, .channel = 1u, .mode = 1u, .text = "Maybe sent post",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, ans_code(0u, 3u, ""), EVSTEP_DONE);
    CHECK(test, e2e_area_has_alert(&bench, 1u, 4u));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    e2e_drain_editorial(&bench, 4u);
    e2e_pub_id_of(6u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 6u);
    CHECK_EQ_U64(test, rec->reason, 2u);
}

static void api_ig_single_channel(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 5u, .mode = 1u, .outcome_class = 1u, .service = 5u, .flags = 8u};
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 5u, 7u, "17841400000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 5u, 1u), EVSTEP_DONE);
}

static void t_two_step_instagram_publishes_live(ctest_t *test) {
    e2e_post_spec spec = {.num = 7u, .channel = 5u, .mode = 1u, .has_image = 1u,
                          .text = "Photo caption", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    api_ig_single_channel(test);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 7u, "poster", "https://media.example.test/poster.jpg"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, e2e_area_has_request_text(&bench, "content_publishing_limit?fields=quota_usage,config"));
    CHECK_EQ_I64(test, ans_ok("{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK_EQ_I64(test, ans_ok("{\"id\":\"1789000000001\"}"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK(test, e2e_area_has_request_text(&bench, "1789000000001"));
    CHECK_EQ_I64(test, ans_ok("{\"id\":\"1789000000002\"}"), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(7u, 1u, 5u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&bench), rec),
                            core_str_from_cstr("1789000000002")));
}

static void setup_facebook_listing(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 4u, .mode = 1u, .outcome_class = 1u, .service = 4u, .flags = 0u};
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 4u, 2u, "100000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 4u, 1u), EVSTEP_DONE);
}

static void t_restart_on_listing_checks_without_resend(ctest_t *test) {
    e2e_post_spec spec = {.num = 8u, .channel = 4u, .mode = 1u, .text = "Listing restart text",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    static const char check_ok[] =
        "{\"data\":[{\"id\":\"100000000001_901\",\"message\":\"Listing restart text\","
        "\"created_time\":\"2027-01-15T08:05:00+0000\"}]}";
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    setup_facebook_listing(test);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_CHECK_WANTED), 1u);
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 61u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&bench, "fields=id,message,created_time"));
    CHECK_EQ_I64(test, ans_ok(check_ok), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 4u);
    e2e_pub_id_of(8u, 1u, 4u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&bench), rec),
                            core_str_from_cstr("100000000001_901")));
}

static void t_facebook_photo_send_and_answer_live(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 4u, .mode = 1u, .outcome_class = 1u, .service = 4u, .flags = 0u};
    e2e_post_spec spec = {.num = 9u, .channel = 4u, .mode = 1u, .has_image = 1u,
                          .text = "Photo post copy", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 4u, 2u, "100000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 4u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 9u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK(test, e2e_area_has_request_text(&bench, "/photos"));
    CHECK_EQ_I64(test, ans_ok("{\"id\":\"101\",\"post_id\":\"100000000001_777\"}"), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(9u, 1u, 4u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&bench), rec),
                            core_str_from_cstr("100000000001_777")));
}

static void t_refusal_text_is_capped_and_sanitized_and_echo_blocked(ctest_t *test) {
    static const char long_refusal[] =
        "{\"ok\":false,\"error_code\":400,\"description\":\"line\\none\\t"
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
        "bbbbbbbbbbbbbbbbbbbb\"}";
    e2e_post_spec spec = {.num = 13u, .channel = 1u, .mode = 1u, .text = "Bad long refusal",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    core_str_t saved;
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, ans_code(400u, 0u, long_refusal), EVSTEP_DONE);
    e2e_drain_editorial(&bench, 3u);
    e2e_pub_id_of(13u, 1u, 1u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    saved = publications_text(posting_bench_pubs(&bench), rec);
    CHECK_EQ_U64(test, saved.len, 128u);
    for (size_t idx = 0; idx < saved.len; idx++) CHECK(test, (unsigned char)saved.ptr[idx] >= 0x20u && (unsigned char)saved.ptr[idx] != 0x7Fu);
}

static void t_echo_blocked_refusal_emits_no_refusal_text(ctest_t *test) {
    e2e_post_spec spec = {.num = 14u, .channel = 1u, .mode = 1u, .text = "Echo blocked",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    setup_telegram(test, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, ans_code(400u, 5u, ""), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_REFUSAL_TEXT), 0u);
}

CTEST_SUITE("posting_e2e_api",
            {"api_live_telegram_end_to_end", t_api_live_telegram_end_to_end},
            {"api_live_telegram_with_restart", t_api_live_telegram_with_restart},
            {"switch_off_waits_and_survives_restart", t_switch_off_waits_and_survives_restart},
            {"rate_limit_holds_and_retries_after_restart", t_rate_limit_holds_and_retries_after_restart},
            {"content_refusal_carries_far_side_words", t_content_refusal_carries_far_side_words},
            {"unknown_on_record_only_waits_person_without_repeat",
             t_unknown_on_record_only_waits_person_without_repeat},
            {"two_step_instagram_publishes_live", t_two_step_instagram_publishes_live},
            {"restart_on_listing_checks_without_resend", t_restart_on_listing_checks_without_resend},
            {"facebook_photo_send_and_answer_live", t_facebook_photo_send_and_answer_live},
            {"refusal_text_is_capped_and_sanitized_and_echo_blocked",
             t_refusal_text_is_capped_and_sanitized_and_echo_blocked},
            {"echo_blocked_refusal_emits_no_refusal_text",
             t_echo_blocked_refusal_emits_no_refusal_text})
