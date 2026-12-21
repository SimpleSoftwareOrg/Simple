#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

static posting_bench bench;

static const char ig_quota_free[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char ig_quota_full[] = "{\"data\":[{\"quota_usage\":100,\"config\":{\"quota_total\":100}}]}";
static const char ig_quota_near[] = "{\"data\":[{\"quota_usage\":99,\"config\":{\"quota_total\":100}}]}";
static const char ig_listing_match[] =
    "{\"data\":[{\"id\":\"med_unknown\",\"caption\":\"Unknown publish caption\","
    "\"timestamp\":\"2027-01-15T08:05:00+0000\"}]}";
static const char *const ig_carousel_variants[3] = {"poster", "wide", "square"};
static const e2e_image_spec ig_carousel_rows[3] = {
    {.variant = "poster", .url = "https://media.example.test/poster.jpg"},
    {.variant = "wide", .url = "https://media.example.test/wide.jpg"},
    {.variant = "square", .url = "https://media.example.test/square.jpg"}
};

static void ig_setup(ctest_t *test, uint8_t image_max) {
    e2e_chan_spec chan = {.channel = 5u, .mode = 1u, .outcome_class = 1u, .service = 5u,
                          .flags = 8u | 32u, .image_max = image_max};
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&bench, 5u, 7u, "17841400000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&bench, 5u, 1u), EVSTEP_DONE);
}

static void ig_tick(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
}

static void ig_answer_json(ctest_t *test, const char *body) {
    e2e_answer_spec ans = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(&bench, &ans), EVSTEP_DONE);
}

static void ig_answer_code(ctest_t *test, uint16_t status, uint8_t outcome, const char *body) {
    e2e_answer_spec ans = {.status = status, .outcome = outcome, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(&bench, &ans), EVSTEP_DONE);
}

static void ig_restart_expect(ctest_t *test, uint32_t count, const char *needle, const char *extra) {
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), count);
    CHECK(test, e2e_area_has_request_text(&bench, needle));
    CHECK(test, e2e_area_has_request_text(&bench, extra));
}

static void ig_finish_live(ctest_t *test, uint32_t num, const char *remote) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    e2e_drain_editorial(&bench, 4u);
    e2e_pub_id_of(num, 1u, 5u, pub_id);
    rec = publications_by_id(posting_bench_pubs(&bench), pub_id);
    CHECK(test, rec != NULL);
    CHECK_EQ_U64(test, rec != NULL ? rec->state : 99u, 3u);
    if (rec != NULL) {
        CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&bench), rec),
                                core_str_from_cstr(remote)));
    }
}

static void t_instagram_carousel_restart_steps(ctest_t *test) {
    e2e_post_spec spec = {.num = 20u, .channel = 5u, .mode = 1u, .has_image = 1u, .image_count = 3u,
                          .text = "Carousel caption", .variants = ig_carousel_variants,
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    ig_setup(test, 4u);
    CHECK_EQ_I64(test, e2e_seed_event_images(&bench, 20u, ig_carousel_rows, 3u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, e2e_area_has_request_text(&bench, "content_publishing_limit?fields=quota_usage,config"));
    ig_answer_json(test, ig_quota_free);
    ig_restart_expect(test, 2u, "is_carousel_item=true", "poster.jpg");
    ig_answer_json(test, "{\"id\":\"ctr_item_1\"}");
    ig_restart_expect(test, 3u, "is_carousel_item=true", "wide.jpg");
    ig_answer_json(test, "{\"id\":\"ctr_item_2\"}");
    ig_restart_expect(test, 4u, "is_carousel_item=true", "square.jpg");
    ig_answer_json(test, "{\"id\":\"ctr_item_3\"}");
    ig_restart_expect(test, 5u, "media_type=CAROUSEL", "children=ctr_item_1%2Cctr_item_2%2Cctr_item_3");
    CHECK(test, !e2e_area_has_request_text(&bench, "alt_text"));
    ig_answer_json(test, "{\"id\":\"ctr_car\"}");
    ig_restart_expect(test, 6u, "media_publish", "creation_id=ctr_car");
    ig_answer_json(test, "{\"id\":\"med_car\"}");
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 6u);
    ig_finish_live(test, 20u, "med_car");
}

static void ig_quota_wait_until_reread(ctest_t *test) {
    e2e_post_spec spec = {.num = 21u, .channel = 5u, .mode = 1u, .has_image = 1u,
                          .text = "Waited caption", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    chan_sync_waiting_info info;
    ig_setup(test, 4u);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 21u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    ig_answer_json(test, ig_quota_full);
    ig_tick(test);
    info = chan_sync_waiting(posting_bench_sync(&bench), 5u);
    CHECK_EQ_U64(test, info.quota, 1u);
    CHECK_EQ_I64(test, info.reason, CHAN_WAIT_QUOTA);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 3598u), EVSTEP_DONE);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
}

static void t_instagram_quota_full_waits_then_publishes(ctest_t *test) {
    ig_quota_wait_until_reread(test);
    CHECK(test, e2e_area_has_request_text(&bench, "content_publishing_limit"));
    ig_answer_json(test, ig_quota_near);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK(test, e2e_area_has_request_text(&bench, "Waited%20caption"));
    ig_answer_json(test, "{\"id\":\"ctr_wait\"}");
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 4u);
    CHECK(test, e2e_area_has_request_text(&bench, "media_publish"));
    ig_answer_json(test, "{\"id\":\"med_wait\"}");
    ig_finish_live(test, 21u, "med_wait");
}

static void t_instagram_unknown_publish_resolves_by_listing(ctest_t *test) {
    e2e_post_spec spec = {.num = 22u, .channel = 5u, .mode = 1u, .has_image = 1u,
                          .text = "Unknown publish caption", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    ig_setup(test, 4u);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 22u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    ig_answer_json(test, ig_quota_free);
    ig_tick(test);
    ig_answer_json(test, "{\"id\":\"ctr_unknown\"}");
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK(test, e2e_area_has_request_text(&bench, "media_publish"));
    ig_answer_code(test, 0u, 3u, "");
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_CHECK_WANTED), 1u);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 59u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 4u);
    CHECK(test, e2e_area_has_request_text(&bench, "fields=id,caption,timestamp,permalink&limit=10"));
    ig_answer_json(test, ig_listing_match);
    ig_finish_live(test, 22u, "med_unknown");
}

static void t_instagram_unknown_container_without_id_never_repeats(ctest_t *test) {
    e2e_post_spec spec = {.num = 23u, .channel = 5u, .mode = 1u, .has_image = 1u,
                          .text = "Unknown container caption", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    ig_setup(test, 4u);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 23u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    ig_answer_json(test, ig_quota_free);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    ig_answer_code(test, 0u, 3u, "");
    CHECK(test, e2e_area_has_alert(&bench, 5u, CHANNELS_ALERT_UNKNOWN_GAVE_UP));
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_CHECK_WANTED), 0u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 600u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 2u);
    e2e_drain_editorial(&bench, 4u);
}

static const posting_alert_record *ig_story_alert(const posting_bench *item, const uint8_t pub_id[16],
                                                  uint8_t reason) {
    const posting_alerts_state *alerts = posting_bench_alerts(item);
    if (alerts == NULL) return NULL;
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *rec = &alerts->records[slot];
        if (rec->active == 0u || rec->kind != POSTING_ALERT_PUB_ATTENTION || rec->reason != reason) continue;
        if (memcmp(rec->subject, pub_id, EDITORIAL_ID_BYTES) == 0) return rec;
    }
    return NULL;
}

static void ig_story_setup(ctest_t *test) {
    ig_setup(test, 4u);
    CHECK_EQ_I64(test, e2e_set_route(&bench, 1u, 5u, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_story(&bench, 1u, 5u, 1u), EVSTEP_DONE);
}

static void t_instagram_story_two_step_publishes(ctest_t *test) {
    e2e_post_spec spec = {.num = 30u, .channel = 5u, .mode = 1u, .has_image = 1u,
                          .text = "Story caption ignored", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    ig_story_setup(test);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 30u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    ig_answer_json(test, ig_quota_free);
    ig_restart_expect(test, 2u, "media_type=STORIES", "poster.jpg");
    CHECK(test, !e2e_area_has_request_text(&bench, "caption="));
    CHECK(test, !e2e_area_has_request_text(&bench, "Story%20caption"));
    ig_answer_json(test, "{\"id\":\"ctr_story\"}");
    ig_restart_expect(test, 3u, "media_publish", "creation_id=ctr_story");
    ig_answer_json(test, "{\"id\":\"med_story\"}");
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 3u);
    ig_finish_live(test, 30u, "med_story");
}

static void ig_story_refusal_case(ctest_t *test, uint32_t num, uint8_t images, uint8_t reason) {
    e2e_post_spec spec = {.num = num, .channel = 5u, .mode = 1u, .has_image = images != 0u,
                          .image_count = images, .text = "Refused story", .variant = "poster",
                          .variants = ig_carousel_variants, .due_utc = POSTING_BENCH_START_UTC + 50};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    ig_story_setup(test);
    if (images > 0u) {
        CHECK_EQ_I64(test, e2e_seed_event_images(&bench, num, ig_carousel_rows, images), EVSTEP_DONE);
    }
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
    ig_tick(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    ig_answer_json(test, ig_quota_free);
    ig_tick(test);
    e2e_pub_id_of(num, 1u, 5u, pub_id);
    CHECK(test, ig_story_alert(&bench, pub_id, reason) != NULL);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK(test, !e2e_area_has_request_text(&bench, "media_type=STORIES"));
    CHECK(test, !e2e_area_has_request_text(&bench, "media_publish"));
}

static void t_instagram_story_refuses_zero_and_many_images(ctest_t *test) {
    ig_story_refusal_case(test, 31u, 0u, 7u);
    ig_story_refusal_case(test, 32u, 2u, 8u);
}

CTEST_SUITE("posting_instagram_e2e",
            {"instagram_carousel_restart_steps", t_instagram_carousel_restart_steps},
            {"instagram_quota_full_waits_then_publishes", t_instagram_quota_full_waits_then_publishes},
            {"instagram_unknown_publish_resolves_by_listing", t_instagram_unknown_publish_resolves_by_listing},
            {"instagram_unknown_container_without_id_never_repeats",
             t_instagram_unknown_container_without_id_never_repeats},
            {"instagram_story_two_step_publishes", t_instagram_story_two_step_publishes},
            {"instagram_story_refuses_zero_and_many_images",
             t_instagram_story_refuses_zero_and_many_images})
