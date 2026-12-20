#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_bench.h"

static posting_bench bench;
static evwire_report wire_report;
static unsigned char payload_room[32768];
static char text_copy[EDITORIAL_TEXT_MAX + 1u];

static void event_id_of(uint32_t num, uint8_t out[16]) {
    posting_bench_id(out, 0xE1u, num);
}

static evstep_rc enable_channel(uint8_t channel, const char *name) {
    editorial_channel_set req;
    size_t len = strlen(name);
    memset(&req, 0, sizeof req);
    req.channel = channel;
    req.mode = EDITORIAL_MODE_API;
    req.enabled = 1;
    req.lang_count = 1;
    req.name_bytes = (uint8_t)len;
    memcpy(payload_room, &req, sizeof req);
    memcpy(payload_room + sizeof req, name, len);
    return posting_bench_step(&bench, EDITORIAL_CHANNEL_SET, payload_room,
                              (uint32_t)sizeof req + (uint32_t)len);
}

static evstep_rc set_route(uint16_t route_id, uint8_t channel, uint8_t brand, const char lang[2]) {
    editorial_route_set req;
    memset(&req, 0, sizeof req);
    req.route_id = route_id;
    req.channel = channel;
    req.brand = brand;
    req.kind_mask = 1;
    req.enabled = 1;
    memcpy(req.lang, lang, 2);
    return posting_bench_step(&bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

static evstep_rc put_content(const uint8_t event_id[16], const char *desc_en, const char *desc_bg) {
    calendar_event_content_set req;
    uint32_t offset = sizeof req;
    memset(&req, 0, sizeof req);
    memcpy(req.event_id, event_id, 16);
    req.description_en_bytes = (uint16_t)strlen(desc_en);
    req.description_bg_bytes = (uint16_t)strlen(desc_bg);
    if (req.description_en_bytes > 0) memcpy(payload_room + offset, desc_en, req.description_en_bytes);
    offset += req.description_en_bytes;
    if (req.description_bg_bytes > 0) memcpy(payload_room + offset, desc_bg, req.description_bg_bytes);
    offset += req.description_bg_bytes;
    memcpy(payload_room, &req, sizeof req);
    return posting_bench_routed(&bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, payload_room, offset);
}

static evstep_rc put_images(const uint8_t event_id[16]) {
    calendar_event_images_set req;
    calendar_image_row row;
    memset(&req, 0, sizeof req);
    memset(&row, 0, sizeof row);
    memcpy(req.event_id, event_id, 16);
    req.count = 1;
    row.order = 10;
    row.var_len = 8;
    row.url_len = 36;
    memcpy(row.variant, "portrait", 8);
    memcpy(row.url, "https://media.club.example/e/pic.jpg", 36);
    memcpy(payload_room, &req, sizeof req);
    memcpy(payload_room + sizeof req, &row, sizeof row);
    return posting_bench_routed(&bench, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, payload_room,
                                (uint32_t)sizeof req + (uint32_t)sizeof row);
}

static evstep_rc put_event(uint32_t num, int64_t days_ahead, uint8_t status) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    event_id_of(num, event.event_id);
    event.start_utc = POSTING_BENCH_START_UTC + days_ahead * 86400;
    event.end_utc = event.start_utc + 10800;
    event.brand = 1;
    event.status = status;
    event.kind = 0;
    return posting_bench_routed(&bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static evstep_rc approve_post(const uint8_t post_id[16], uint32_t rev) {
    const posts_state *posts = posting_bench_posts(&bench);
    const posts_entry *entry = posts_find(posts, post_id);
    core_str_t text = posts_text_of(posts, post_id);
    editorial_approve_wanted req;
    posts_content_ref ref;
    if (entry == NULL) return EVSTEP_ARG;
    memset(&req, 0, sizeof req);
    memcpy(req.post_id, post_id, 16);
    req.revision = rev;
    req.person = 7;
    req.actor = 2;
    memset(&ref, 0, sizeof ref);
    ref.text = text.ptr;
    ref.text_bytes = (uint16_t)text.len;
    ref.image_count = entry->image_count;
    ref.images = entry->images;
    memcpy(ref.lang, entry->lang, 2);
    (void)posts_content_hash(&ref, req.content_hash);
    return posting_bench_approve_ex(&bench, &req);
}

static void publish_post_live(const uint8_t post_id[16], uint8_t channel) {
    editorial_schedule_wanted sched = {.due_utc = POSTING_BENCH_START_UTC + 10, .revision = 1,
                                       .channel = channel, .actor = 1};
    editorial_pub_flight_report flight = {.call_seq = 1, .deadline_utc = POSTING_BENCH_START_UTC + 500,
                                          .call = 1, .attempt = 1, .channel = channel, .actor = 1, .sender = 1};
    editorial_pub_live_report live = {.live_utc = POSTING_BENCH_START_UTC + 20, .channel = channel,
                                      .actor = 1, .sender = 1};
    uint8_t pub_id[16];
    (void)approve_post(post_id, 1);
    memcpy(sched.post_id, post_id, 16);
    (void)posting_bench_step(&bench, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
    (void)posting_bench_tick(&bench, 10);
    (void)publications_key(post_id, 1, channel, pub_id);
    memcpy(flight.pub_id, pub_id, 16);
    (void)posting_bench_step(&bench, EDITORIAL_PUB_FLIGHT_REPORT, &flight, sizeof flight);
    memcpy(live.pub_id, pub_id, 16);
    (void)posting_bench_step(&bench, EDITORIAL_PUB_LIVE_REPORT, &live, sizeof live);
}

static const char *copy_post_text(const uint8_t post_id[16]) {
    core_str_t slice = posts_text_of(posting_bench_posts(&bench), post_id);
    size_t safe = slice.len <= EDITORIAL_TEXT_MAX ? slice.len : EDITORIAL_TEXT_MAX;
    memset(text_copy, 0, sizeof text_copy);
    if (safe > 0 && slice.ptr != NULL) memcpy(text_copy, slice.ptr, safe);
    return text_copy;
}

static void t_routed_event_creates_two_drafts_in_posts(ctest_t *test) {
    uint8_t event_id[16];
    uint8_t first_id[16];
    uint8_t second_id[16];
    const posts_entry *first;
    const posts_entry *second;
    event_id_of(1, event_id);
    CHECK(test, drafting_post_id(event_id, 1, "en", first_id));
    CHECK(test, drafting_post_id(event_id, 2, "bg", second_id));
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, enable_channel(1, "one"), EVSTEP_DONE);
    CHECK_EQ_I64(test, enable_channel(2, "two"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(1, 1, 1, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(2, 2, 1, "bg"), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_content(event_id, "English body", "Bulgarian body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_images(event_id), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_event(1, 5, 1), EVSTEP_DONE);
    first = posts_find(posting_bench_posts(&bench), first_id);
    second = posts_find(posting_bench_posts(&bench), second_id);
    CHECK(test, first != NULL && second != NULL);
    CHECK_EQ_U64(test, first->state, 1);
    CHECK_EQ_U64(test, second->state, 1);
    CHECK(test, strstr(copy_post_text(first_id), "English body") != NULL);
    CHECK(test, strstr(copy_post_text(second_id), "Bulgarian body") != NULL);
    CHECK(test, strstr(copy_post_text(first_id), "https://") == NULL);
    CHECK_EQ_U64(test, first->image_count, 1);
    CHECK_EQ_STR(test, first->images, "portrait");
}

static void t_change_after_approval_marks_stale_and_refreshes_draft(ctest_t *test) {
    uint8_t event_id[16];
    uint8_t first_id[16];
    uint8_t second_id[16];
    event_id_of(2, event_id);
    CHECK(test, drafting_post_id(event_id, 1, "en", first_id));
    CHECK(test, drafting_post_id(event_id, 2, "bg", second_id));
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, enable_channel(1, "one"), EVSTEP_DONE);
    CHECK_EQ_I64(test, enable_channel(2, "two"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(1, 1, 1, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(2, 2, 1, "bg"), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_content(event_id, "First EN", "First BG"), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_event(2, 5, 1), EVSTEP_DONE);
    CHECK_EQ_I64(test, approve_post(first_id, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), first_id)->state, 3);
    CHECK_EQ_I64(test, put_content(event_id, "Second EN", "Second BG"), EVSTEP_DONE);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), first_id)->state, 2);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), second_id)->state, 1);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), second_id)->revision, 2);
    CHECK(test, strstr(copy_post_text(second_id), "Second BG") != NULL);
}

static void t_cancel_withdraws_draft_and_flags_live_publication(ctest_t *test) {
    uint8_t event_id[16];
    uint8_t first_id[16];
    uint8_t second_id[16];
    uint8_t pub_id[16];
    event_id_of(3, event_id);
    CHECK(test, drafting_post_id(event_id, 1, "en", first_id));
    CHECK(test, drafting_post_id(event_id, 2, "bg", second_id));
    CHECK(test, publications_key(first_id, 1, 1, pub_id));
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, enable_channel(1, "one"), EVSTEP_DONE);
    CHECK_EQ_I64(test, enable_channel(2, "two"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(1, 1, 1, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(2, 2, 1, "bg"), EVSTEP_DONE);
    CHECK_EQ_I64(test, put_event(3, 5, 1), EVSTEP_DONE);
    publish_post_live(first_id, 1);
    CHECK_EQ_I64(test, put_event(3, 5, 3), EVSTEP_DONE);
    CHECK_EQ_U64(test, posts_find(posting_bench_posts(&bench), second_id)->state, 6);
    CHECK_EQ_U64(test, publications_by_id(posting_bench_pubs(&bench), pub_id)->state, 3);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    CHECK_EQ_U64(test, drafting_attention_count(posting_bench_drafting(&bench)), 1);
}

static void t_window_tick_batch_limit_and_restart(ctest_t *test) {
    CHECK(test, posting_bench_open(&bench, EVWIRE_STRICT, &wire_report));
    CHECK_EQ_I64(test, enable_channel(1, "one"), EVSTEP_DONE);
    CHECK_EQ_I64(test, set_route(1, 1, 1, "en"), EVSTEP_DONE);
    for (uint32_t num = 1; num <= 20; num++) {
        CHECK_EQ_I64(test, put_event(num, 35, 1), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, posting_bench_posts(&bench)->count, 0);
    CHECK_EQ_U64(test, drafting_waiting_count(posting_bench_drafting(&bench)), 20);
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 6 * 86400), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_posts(&bench)->count, 16);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_posts(&bench)->count, 20);
    CHECK(test, posting_bench_restart(&bench));
    CHECK_EQ_I64(test, posting_bench_tick(&bench, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&bench, EDITORIAL_POST_DRAFTED), 0);
}

CTEST_SUITE("posting_drafting",
            {"routed_event_creates_two_drafts_in_posts", t_routed_event_creates_two_drafts_in_posts},
            {"change_after_approval_marks_stale_and_refreshes_draft",
             t_change_after_approval_marks_stale_and_refreshes_draft},
            {"cancel_withdraws_draft_and_flags_live_publication",
             t_cancel_withdraws_draft_and_flags_live_publication},
            {"window_tick_batch_limit_and_restart", t_window_tick_batch_limit_and_restart})
