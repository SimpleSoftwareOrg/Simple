#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static void seed_published_draft(const calendar_event_set *event, uint8_t post_id[16]) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    drafting_bench_enable_channel(1, 1, "one");
    drafting_bench_set_route(&route);
    drafting_bench_put_event(event);
    drafting_bench_fold_emitted_drafts();
    drafting_post_id(event->event_id, 1, "en", post_id);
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
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, drafting_live_changed_count(drafting_bench_state()), 1);
}

static void seed_live_pub(const uint8_t post_id[16], uint8_t tag) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    memset(due.pub_id, tag, 16);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true);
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
            {"cancelled_event_withdraws_draft", t_cancelled_event_withdraws_draft},
            {"hidden_and_removed_flag_live_pubs_once_per_reason",
             t_hidden_and_removed_flag_live_pubs_once_per_reason})
