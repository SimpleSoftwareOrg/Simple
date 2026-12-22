#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { FORM_EVENT = 5, FORM_ROUTE = 1, FORM_CHANNEL = 1, FORM_TITLE = 1, FORM_DATE_AND_TITLE = 3 };

static uint8_t form_event_id[16];
static uint8_t form_post_id[16];
static drafting_bench_draft_view form_view;

static editorial_route_form_set form_with(uint8_t parts) {
    return (editorial_route_form_set){.route_id = FORM_ROUTE, .channel = FORM_CHANNEL, .enabled = 1u, .parts = parts,
                                      .image_max = 4u};
}

static void form_send(ctest_t *test, uint8_t parts) {
    const editorial_route_form_set form = form_with(parts);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
}

static void form_open(ctest_t *test) {
    const drafting_bench_route route = {.route_id = FORM_ROUTE, .channel = FORM_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                        .enabled = 1u, .lang = "en"};
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(FORM_CHANNEL, 1u, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    drafting_bench_event_id(form_event_id, FORM_EVENT);
    CHECK(test, drafting_post_id(form_event_id, FORM_CHANNEL, "en", form_post_id));
}

static void form_put_event(ctest_t *test) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400, .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1u, .status = 1u};
    memcpy(event.event_id, form_event_id, sizeof event.event_id);
    CHECK_EQ_I64(test, drafting_bench_put_name(form_event_id, "Lantern Night"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
}

static void form_put_more_events(ctest_t *test, uint32_t count) {
    for (uint32_t index = 1u; index <= count; index++) {
        calendar_event_set event = {.brand = 1u, .status = 1u};
        event.start_utc = DRAFTING_BENCH_START_UTC + 86400 + (int64_t)index * 3600;
        event.end_utc = event.start_utc + 3600;
        drafting_bench_event_id(event.event_id, FORM_EVENT + index);
        drafting_bench_forget();
        CHECK_EQ_I64(test, drafting_bench_put_name(event.event_id, "Harbour Night"), EVTEST_OK);
        CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
        CHECK(test, drafting_bench_fold_emitted_drafts());
    }
}

static void form_open_drafted(ctest_t *test) {
    form_open(test);
    CHECK_EQ_I64(test, drafting_bench_set_zone(), EVTEST_OK);
    form_send(test, FORM_DATE_AND_TITLE);
    form_put_event(test);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1u);
    CHECK(test, drafting_bench_fold_emitted_drafts());
}

static void form_wanted_is(ctest_t *test, uint16_t kind, const char *expected) {
    bool found = drafting_bench_read_draft(kind, 0, &form_view);
    CHECK_EQ_U64(test, drafting_bench_count(kind), 1u);
    CHECK(test, found);
    if (found) CHECK_EQ_MEM(test, form_view.text, form_view.req.text_bytes, expected, strlen(expected));
}

static void form_seed_live(ctest_t *test) {
    editorial_pub_due due = {.revision = 1u, .channel = FORM_CHANNEL, .mode = 1u};
    editorial_pub_live live = {.channel = FORM_CHANNEL, .actor = 1u};
    memset(due.pub_id, 0x44, sizeof due.pub_id);
    memcpy(due.post_id, form_post_id, sizeof due.post_id);
    memcpy(live.pub_id, due.pub_id, sizeof live.pub_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
}

static void form_approve(ctest_t *test) {
    editorial_post_approved approved = {.revision = 1u, .person = 7u};
    memcpy(approved.post_id, form_post_id, sizeof approved.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
}

static void t_a_changed_form_refreshes_the_draft_once(ctest_t *test) {
    form_open_drafted(test);
    form_wanted_is(test, EDITORIAL_DRAFT_WANTED, "16.01 | 10:00\nLantern Night");
    form_send(test, FORM_TITLE);
    form_wanted_is(test, EDITORIAL_EDIT_WANTED, "Lantern Night");
    CHECK_EQ_U64(test, form_view.req.revision, 2u);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
}

static void t_an_approved_post_asks_again(ctest_t *test) {
    form_open_drafted(test);
    form_approve(test);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
}

static void t_a_live_post_is_left_alone(ctest_t *test) {
    form_open_drafted(test);
    form_seed_live(test);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0u);
    CHECK_EQ_U64(test, drafting_live_changed_count(drafting_bench_state(), drafting_bench_places()), 1u);
}

static void t_nothing_is_drafted_before_the_zone(ctest_t *test) {
    form_open(test);
    form_send(test, FORM_TITLE);
    form_put_event(test);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK_EQ_I64(test, drafting_bench_set_zone(), EVTEST_OK);
    CHECK(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE) > 0u);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    form_wanted_is(test, EDITORIAL_DRAFT_WANTED, "Lantern Night");
}

static void t_a_moved_clock_rewrites_the_date(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    form_open_drafted(test);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_step(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVTEST_OK);
    form_wanted_is(test, EDITORIAL_EDIT_WANTED, "16.01 | 11:00\nLantern Night");
}

static void t_a_draft_that_cannot_be_rebuilt_goes_stale(ctest_t *test) {
    editorial_route_form_set form = form_with(FORM_DATE_AND_TITLE);
    form_open_drafted(test);
    drafting_bench_forget();
    form.text_max_chars = 10u;
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0u);
}

static void t_a_story_draft_goes_stale_without_an_alert(ctest_t *test) {
    form_open_drafted(test);
    CHECK_EQ_I64(test, drafting_bench_set_route_story(FORM_ROUTE, FORM_CHANNEL, 1u), EVTEST_OK);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0u);
}

static void t_a_past_event_and_another_channel_are_left_alone(ctest_t *test) {
    editorial_route_form_set other = form_with(FORM_TITLE);
    form_open_drafted(test);
    other.channel = FORM_CHANNEL + 1u;
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_form(&other), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    drafting_bench_advance(86400);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
}

static void t_the_nearest_sixteen_are_written_again(ctest_t *test) {
    uint8_t last_event[16];
    uint8_t last_post[16];
    editorial_stale_wanted stale = {0};
    const unsigned char *record;
    uint32_t record_len = 0;
    form_open_drafted(test);
    form_put_more_events(test, 16u);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 16u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
    record = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &record_len);
    CHECK_EQ_U64(test, record_len, sizeof stale);
    if (record != NULL && record_len == sizeof stale) memcpy(&stale, record, sizeof stale);
    drafting_bench_event_id(last_event, FORM_EVENT + 16u);
    CHECK(test, drafting_post_id(last_event, FORM_CHANNEL, "en", last_post));
    CHECK_EQ_MEM(test, stale.post_id, sizeof stale.post_id, last_post, sizeof last_post);
}

CTEST_SUITE("drafting_form",
            {"a_changed_form_refreshes_the_draft_once", t_a_changed_form_refreshes_the_draft_once},
            {"an_approved_post_asks_again", t_an_approved_post_asks_again},
            {"a_live_post_is_left_alone", t_a_live_post_is_left_alone},
            {"nothing_is_drafted_before_the_zone", t_nothing_is_drafted_before_the_zone},
            {"a_moved_clock_rewrites_the_date", t_a_moved_clock_rewrites_the_date},
            {"a_draft_that_cannot_be_rebuilt_goes_stale", t_a_draft_that_cannot_be_rebuilt_goes_stale},
            {"a_story_draft_goes_stale_without_an_alert", t_a_story_draft_goes_stale_without_an_alert},
            {"a_past_event_and_another_channel_are_left_alone", t_a_past_event_and_another_channel_are_left_alone},
            {"the_nearest_sixteen_are_written_again", t_the_nearest_sixteen_are_written_again})
