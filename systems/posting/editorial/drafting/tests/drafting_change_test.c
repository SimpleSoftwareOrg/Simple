#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static void seed_published_draft(const calendar_event_set *event, uint8_t post_id[16]);
static void seed_live_pub(const uint8_t post_id[16], uint8_t tag);

static void story_pub_id(const uint8_t post_id[16], uint8_t channel, uint8_t out[16]) {
    uint8_t raw[21];
    uint8_t digest[SHA256_BYTES];
    memcpy(raw, post_id, 16u);
    raw[16] = 1u;
    raw[17] = 0u;
    raw[18] = 0u;
    raw[19] = 0u;
    raw[20] = channel;
    (void)sha256_of(raw, sizeof raw, digest);
    memcpy(out, digest, 16u);
}

static void seed_story_draft(const calendar_event_set *event, uint8_t post_id[16]) {
    seed_published_draft(event, post_id);
    (void)drafting_bench_set_route_story(1u, 1u, 1u);
    drafting_bench_forget();
}

static void t_story_change_raises_attention_without_edit(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_bench_content content = {.description_en = "Story changed"};
    editorial_pub_attention attention;
    uint8_t post_id[16];
    uint8_t expect_pub[16];
    const unsigned char *raw;
    uint32_t len = 0;
    drafting_bench_event_id(event.event_id, 10);
    CHECK(test, drafting_bench_open());
    seed_story_draft(&event, post_id);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &len);
    CHECK(test, raw != NULL && len == sizeof attention);
    memcpy(&attention, raw, sizeof attention);
    story_pub_id(post_id, 1u, expect_pub);
    CHECK_EQ_MEM(test, attention.pub_id, 16, expect_pub, 16);
    CHECK_EQ_MEM(test, attention.post_id, 16, post_id, 16);
    CHECK_EQ_U64(test, attention.reason, 1);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, drafting_attention_count(drafting_bench_state()), 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
}

static void t_story_change_approved_emits_stale_and_attention(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    editorial_post_approved approved;
    drafting_bench_content content = {.description_en = "Approved story changed"};
    editorial_stale_wanted stale;
    uint8_t post_id[16];
    const unsigned char *raw;
    uint32_t len = 0;
    drafting_bench_event_id(event.event_id, 11);
    CHECK(test, drafting_bench_open());
    seed_story_draft(&event, post_id);
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, 16);
    approved.revision = 1;
    approved.person = 7;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1);
    raw = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &len);
    CHECK(test, raw != NULL && len == sizeof stale);
    memcpy(&stale, raw, sizeof stale);
    CHECK_EQ_U64(test, stale.reason, 1);
    CHECK_EQ_U64(test, stale.revision, 1);
}

static void t_story_change_notifies_live_pub_without_stale(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_bench_content content = {.description_en = "Live story changed"};
    editorial_pub_attention attention;
    uint8_t post_id[16];
    const unsigned char *raw;
    uint32_t len = 0;
    drafting_bench_event_id(event.event_id, 12);
    CHECK(test, drafting_bench_open());
    seed_story_draft(&event, post_id);
    seed_live_pub(post_id, 0x88u);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &len);
    CHECK(test, raw != NULL && len == sizeof attention);
    memcpy(&attention, raw, sizeof attention);
    CHECK_EQ_U64(test, attention.pub_id[0], 0x88u);
    CHECK_EQ_MEM(test, attention.post_id, 16, post_id, 16);
    CHECK_EQ_U64(test, attention.reason, 1);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, drafting_attention_count(drafting_bench_state()), 1);
}

static void seed_published_draft(const calendar_event_set *event, uint8_t post_id[16]) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    (void)drafting_bench_enable_channel(1, 1, "one");
    (void)drafting_bench_set_route(&route);
    (void)drafting_bench_put_event(event);
    (void)drafting_bench_fold_emitted_drafts();
    (void)drafting_post_id(event->event_id, 1, "en", post_id);
    drafting_bench_forget();
}

static void t_changed_draft_gets_edit_wanted_with_next_revision(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_bench_content content = {.description_en = "Updated body"};
    static drafting_bench_draft_view edit_view;
    uint8_t post_id[16];
    drafting_bench_event_id(event.event_id, 1);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 1);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_EDIT_WANTED, 0, &edit_view));
    CHECK_EQ_U64(test, edit_view.req.revision, 2);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
}

static void t_changed_approved_and_scheduled_posts_get_stale_wanted(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    editorial_post_approved approved;
    editorial_stale_wanted stale;
    uint8_t post_id[16];
    uint32_t len = 0;
    const unsigned char *raw;
    drafting_bench_event_id(event.event_id, 2);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, 16);
    approved.revision = 1;
    approved.person = 7;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
    event.start_utc += 3600;
    event.end_utc += 3600;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1);
    raw = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &len);
    CHECK(test, raw != NULL && len == 32);
    memcpy(&stale, raw, sizeof stale);
    CHECK_EQ_U64(test, stale.reason, 1);
}

static void t_changed_live_post_is_left_alone_and_counted(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    editorial_pub_due due;
    editorial_pub_live live;
    drafting_bench_content content = {.description_en = "Changed after live"};
    uint8_t post_id[16];
    drafting_bench_event_id(event.event_id, 3);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    memset(&due, 0, sizeof due);
    memset(due.pub_id, 0x77, 16);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, drafting_live_changed_count(drafting_bench_state(), drafting_bench_places()), 1);
}

static void seed_live_pub(const uint8_t post_id[16], uint8_t tag) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    memset(due.pub_id, tag, 16);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    (void)drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    (void)drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true);
}

static void t_a_picture_alone_leaves_a_live_post_alone(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    static const char address[] = "https://img.example.test/blue.webp";
    static calendar_image_row row = {.order = 1, .var_len = 4, .url_len = sizeof address - 1u, .variant = "main"};
    drafting_bench_content content = {.description_en = "Changed after the picture"};
    uint8_t post_id[16];
    drafting_bench_event_id(event.event_id, 11);
    memcpy(row.url, address, sizeof address - 1u);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    seed_live_pub(post_id, 0x79);
    CHECK_EQ_I64(test, drafting_bench_put_images(event.event_id, &row, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
}

static void t_a_picture_alone_writes_a_waiting_draft_anew(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    static const char address[] = "https://img.example.test/blue.webp";
    static calendar_image_row row = {.order = 1, .var_len = 4, .url_len = sizeof address - 1u, .variant = "main"};
    uint8_t post_id[16];
    drafting_bench_event_id(event.event_id, 13);
    memcpy(row.url, address, sizeof address - 1u);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    CHECK_EQ_I64(test, drafting_bench_put_images(event.event_id, &row, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 1);
}

static void t_cancelled_event_withdraws_draft(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    uint8_t post_id[16];
    drafting_bench_event_id(event.event_id, 4);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    event.status = 3;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
}

static void t_hidden_and_removed_flag_live_pubs_once_per_reason(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    editorial_pub_attention attention;
    uint8_t post_id[16];
    const unsigned char *raw;
    uint32_t len = 0;
    drafting_bench_event_id(event.event_id, 5);
    CHECK(test, drafting_bench_open());
    seed_published_draft(&event, post_id);
    seed_live_pub(post_id, 0x88);
    event.status = 4;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &len);
    CHECK(test, raw != NULL && len == 40);
    memcpy(&attention, raw, sizeof attention);
    CHECK_EQ_U64(test, attention.reason, 4);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, drafting_attention_count(drafting_bench_state()), 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event.event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
}

CTEST_SUITE("drafting_change",
            {"changed_draft_gets_edit_wanted_with_next_revision",
             t_changed_draft_gets_edit_wanted_with_next_revision},
            {"changed_approved_and_scheduled_posts_get_stale_wanted",
             t_changed_approved_and_scheduled_posts_get_stale_wanted},
            {"changed_live_post_is_left_alone_and_counted",
             t_changed_live_post_is_left_alone_and_counted},
            {"a_picture_alone_leaves_a_live_post_alone", t_a_picture_alone_leaves_a_live_post_alone},
            {"a_picture_alone_writes_a_waiting_draft_anew", t_a_picture_alone_writes_a_waiting_draft_anew},
            {"cancelled_event_withdraws_draft", t_cancelled_event_withdraws_draft},
            {"hidden_and_removed_flag_live_pubs_once_per_reason",
             t_hidden_and_removed_flag_live_pubs_once_per_reason},
            {"story_change_raises_attention_without_edit", t_story_change_raises_attention_without_edit},
            {"story_change_approved_emits_stale_and_attention",
             t_story_change_approved_emits_stale_and_attention},
            {"story_change_notifies_live_pub_without_stale", t_story_change_notifies_live_pub_without_stale})
