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

static manual_state pack_state_room;
static char pack_text_room[8192];
static char pack_url_room[512];
static manual_pack_image pack_images[16];
static post_image_choice pack_picked[16];
static uint8_t pack_checklist[4];

static post_image_row pack_img_row;
static post_event pack_event;
static editorial_channel_desc pack_desc;
static manual_pack_view pack_view;

static void fill_manual_pack_event(void) {
    static const char img_url[] = "https://media.example.test/poster.jpg";
    memset(&pack_img_row, 0, sizeof pack_img_row);
    pack_img_row.order = 0u;
    pack_img_row.variant_len = 6u;
    pack_img_row.url_len = (uint16_t)(sizeof img_url - 1u);
    memcpy(pack_img_row.variant, "poster", 6u);
    memcpy(pack_img_row.url, img_url, sizeof img_url - 1u);
    memset(&pack_event, 0, sizeof pack_event);
    pack_event.name = core_str_from_cstr("Manual Show");
    pack_event.start_local = (post_local_date){.year = 2027u, .month = 1u, .day = 15u, .hour = 21u, .weekday = 5u};
    pack_event.description_en = core_str_from_cstr("Manual copy text");
    pack_event.images = &pack_img_row;
    pack_event.image_count = 1u;
}

static void verify_manual_pack(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t num) {
    static const char base[] = "https://media.example.test/";
    static const char img_url[] = "https://media.example.test/poster.jpg";
    static const core_str_t accepted = {"poster", 6u};
    manual_pack_req req = {.event = &pack_event, .desc = &pack_desc, .accepted_variants = &accepted,
                           .language = POST_LANG_EN, .accepted_count = 1u};
    manual_pack_buf buf = {pack_text_room, sizeof pack_text_room, pack_url_room, sizeof pack_url_room,
                           pack_images, 16u, pack_picked, 16u, pack_checklist, 4u};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t expected_hash[EDITORIAL_HASH_BYTES];
    memset(&pack_desc, 0, sizeof pack_desc);
    pack_desc = (editorial_channel_desc){.flags = EDITORIAL_CHAN_TEXT_UNLIMITED | EDITORIAL_CHAN_IMAGE_UNLIMITED,
                                         .channel = 6u, .mode = EDITORIAL_MODE_MANUAL, .enabled = 1u,
                                         .image_rule = EDITORIAL_IMAGE_PACK, .lang_count = 1u, .langs = {'e', 'n'}};
    fill_manual_pack_event();
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    pack_state_room = *posting_bench_manual(&bench);
    CHECK(test, manual_set_image_base(&pack_state_room, base, 27u));
    CHECK(test, manual_pack(&pack_state_room, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.image_count, 1u);
    CHECK_EQ_U64(test, pack_view.checklist_count, 4u);
    CHECK_EQ_MEM(test, pack_url_room + pack_images[0].url_offset, pack_images[0].url_len, img_url, 37u);
    posting_bench_id(post_id, 0x10u, num);
    CHECK(test, posting_content_post_hash(posting_bench_content(&bench), post_id, 1u, expected_hash));
    CHECK_EQ_MEM(test, pack_view.approval_hash, EDITORIAL_HASH_BYTES, expected_hash, EDITORIAL_HASH_BYTES);
}

static void setup_manual_due(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 6u, .mode = 2u, .outcome_class = 0u, .service = 0u, .flags = 0u};
    e2e_post_spec spec = {.num = 11u, .channel = 6u, .mode = 2u, .has_image = 1u,
                          .text = "Manual copy text", .variant = "poster",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    CHECK(test, e2e_open(&bench));
    CHECK_EQ_I64(test, e2e_set_channel(&bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_seed_event_image(&bench, 11u, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&bench, &spec), EVSTEP_DONE);
}

static void t_manual_channel_pack_link_recorded_live(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    static const char url[] = "https://manual.example.test/posts/9";
    const publications_record *rec;
    setup_manual_due(test);
    CHECK_EQ_I64(test, e2e_tick_kind(&bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, manual_open_count(posting_bench_manual(&bench)), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&bench, ASSIST_MANUAL_ALERTED), 1u);
    e2e_drain_editorial(&bench, 2u);
    e2e_pub_id_of(11u, 1u, 6u, pub_id);
    verify_manual_pack(test, pub_id, 11u);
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
