#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { FORM_EVENT = 5, FORM_ROUTE = 1, FORM_CHANNEL = 1, FORM_TITLE = 1, FORM_DATE = 2, FORM_DATE_AND_TITLE = 3 };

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

static void form_write(ctest_t *test, uint32_t revision, uint8_t origin) {
    const drafting_post *post = drafting_post_find(drafting_bench_state(), form_post_id);
    editorial_post_drafted edited = {.revision = revision, .editor = origin == EDITORIAL_ORIGIN_PERSON ? 7u : 0u,
                                     .channel = FORM_CHANNEL, .brand = 1u,
                                     .lang = {'e', 'n'}, .origin = origin,
                                     .event_start_utc = DRAFTING_BENCH_START_UTC + 86400};
    CHECK(test, post != NULL);
    if (post == NULL) return;
    memcpy(edited.post_id, form_post_id, sizeof edited.post_id);
    memcpy(edited.event_id, form_event_id, sizeof edited.event_id);
    memcpy(edited.source_hash, post->source_hash, sizeof edited.source_hash);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_DRAFTED, &edited, sizeof edited, true), EVTEST_OK);
}

static void form_edit_by_person(ctest_t *test, uint32_t revision) {
    form_write(test, revision, EDITORIAL_ORIGIN_PERSON);
}

static void form_tick_open(ctest_t *test) {
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 1u);
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(1u), EVTEST_OK);
}

static void t_a_changed_form_refreshes_the_draft_once(ctest_t *test) {
    form_open_drafted(test);
    form_wanted_is(test, EDITORIAL_DRAFT_WANTED, "16.01 | 10:00\nLantern Night");
    form_send(test, FORM_TITLE);
    form_tick_open(test);
    form_wanted_is(test, EDITORIAL_EDIT_WANTED, "Lantern Night");
    CHECK_EQ_U64(test, form_view.req.revision, 2u);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    form_send(test, FORM_TITLE);
    form_tick_open(test);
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
    form_tick_open(test);
    form_wanted_is(test, EDITORIAL_EDIT_WANTED, "16.01 | 11:00\nLantern Night");
}

static void t_a_draft_that_cannot_be_rebuilt_goes_stale(ctest_t *test) {
    editorial_route_form_set form = form_with(FORM_DATE_AND_TITLE);
    form_open_drafted(test);
    drafting_bench_forget();
    form.text_max_chars = 10u;
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
    form_tick_open(test);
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

static uint32_t form_tick(ctest_t *test) {
    uint32_t edits;
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(1u), EVTEST_OK);
    edits = drafting_bench_count(EDITORIAL_EDIT_WANTED);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    return edits;
}

static const drafting_post *form_post(ctest_t *test, uint32_t num) {
    uint8_t event_id[16];
    uint8_t post_id[16];
    drafting_bench_event_id(event_id, num);
    CHECK(test, drafting_post_id(event_id, FORM_CHANNEL, "en", post_id));
    return drafting_post_find(drafting_bench_state(), post_id);
}

static uint32_t form_drafts_with(ctest_t *test, uint32_t events) {
    draft_form_aim aim = drafting_bench_aim(FORM_CHANNEL, "en");
    uint32_t fresh = 0;
    aim.content = drafting_bench_places();
    for (uint32_t index = 0; index < events; index++) {
        const drafting_post *post = form_post(test, FORM_EVENT + index);
        const drafting_event *event = post == NULL ? NULL : drafting_event_find(drafting_bench_state(), post->event_id);
        uint8_t hash[EDITORIAL_HASH_BYTES];
        if (event == NULL || post->state != EDITORIAL_POST_DRAFT) continue;
        if (!drafting_source_hash(event, aim, hash)) continue;
        if (memcmp(hash, post->source_hash, sizeof hash) == 0) fresh += 1u;
    }
    return fresh;
}

static uint32_t form_next_tick_s(void) {
    clock_wake wake = {0};
    uint32_t bytes = 0;
    const unsigned char *payload = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &bytes);
    if (payload == NULL || bytes != sizeof wake) return 0;
    memcpy(&wake, payload, sizeof wake);
    return wake.after_s;
}

static uint32_t form_change(ctest_t *test, uint8_t parts) {
    uint32_t edits;
    form_send(test, parts);
    form_tick_open(test);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    edits = drafting_bench_count(EDITORIAL_EDIT_WANTED);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    return edits;
}

static void t_the_seventeenth_draft_is_written_again(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 16u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    CHECK_EQ_U64(test, form_change(test, FORM_TITLE), 16u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1u);
    CHECK_EQ_U64(test, form_drafts_with(test, 16u), 16u);
    CHECK_EQ_U64(test, form_tick(test), 1u);
    CHECK_EQ_U64(test, form_drafts_with(test, 17u), 17u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
}

static void t_twenty_three_drafts_are_written_again(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 22u);
    CHECK_EQ_U64(test, form_change(test, FORM_TITLE), 16u);
    CHECK_EQ_U64(test, form_tick(test), 7u);
    CHECK_EQ_U64(test, form_drafts_with(test, 23u), 23u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
}

static void t_a_restart_before_the_first_tick_loses_nothing(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 2u);
    form_send(test, FORM_TITLE);
    CHECK(test, drafting_bench_restart());
    CHECK_EQ_U64(test, form_drafts_with(test, 3u), 0u);
    CHECK_EQ_U64(test, form_tick(test), 3u);
    CHECK_EQ_U64(test, form_drafts_with(test, 3u), 3u);
}

static void t_forty_drafts_are_written_again_over_a_restart(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 39u);
    CHECK_EQ_U64(test, form_change(test, FORM_TITLE), 16u);
    CHECK(test, drafting_bench_restart());
    CHECK_EQ_U64(test, form_tick(test), 16u);
    CHECK_EQ_U64(test, form_next_tick_s(), 1u);
    CHECK_EQ_U64(test, form_drafts_with(test, 32u), 32u);
    CHECK(test, drafting_bench_restart());
    CHECK_EQ_U64(test, form_tick(test), 8u);
    CHECK(test, form_next_tick_s() > 1u);
    CHECK_EQ_U64(test, form_drafts_with(test, 40u), 40u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
}

static void t_a_second_change_in_the_middle_starts_over(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 39u);
    CHECK_EQ_U64(test, form_change(test, FORM_TITLE), 16u);
    CHECK_EQ_U64(test, form_change(test, FORM_DATE), 16u);
    CHECK_EQ_U64(test, form_drafts_with(test, 16u), 16u);
    CHECK_EQ_U64(test, form_tick(test), 16u);
    CHECK_EQ_U64(test, form_tick(test), 8u);
    CHECK_EQ_U64(test, form_drafts_with(test, 40u), 40u);
}

static void t_a_removed_form_reaches_every_draft(ctest_t *test) {
    editorial_route_form_set removed = {.route_id = FORM_ROUTE, .channel = FORM_CHANNEL};
    form_open_drafted(test);
    form_put_more_events(test, 19u);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_form(&removed), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 16u);
    CHECK_EQ_U64(test, form_tick(test), 4u);
    CHECK_EQ_U64(test, form_drafts_with(test, 20u), 20u);
}

static void t_a_moved_clock_reaches_every_draft(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    form_open_drafted(test);
    form_put_more_events(test, 22u);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_step(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 16u);
    CHECK_EQ_U64(test, form_tick(test), 7u);
    CHECK_EQ_U64(test, form_drafts_with(test, 23u), 23u);
}

static void form_stale_is(ctest_t *test, uint8_t reason) {
    editorial_stale_wanted wanted;
    uint32_t bytes = 0;
    const unsigned char *payload = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &bytes);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    if (payload == NULL || bytes != sizeof wanted) return;
    memcpy(&wanted, payload, sizeof wanted);
    CHECK_EQ_U64(test, wanted.reason, reason);
}

static void t_a_draft_edited_by_a_person_is_kept_and_asks_again(ctest_t *test) {
    form_open_drafted(test);
    form_edit_by_person(test, 2u);
    form_send(test, FORM_TITLE);
    form_stale_is(test, EDITORIAL_STALE_RULE_CHANGED);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    form_edit_by_person(test, 3u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_name(form_event_id, "Lantern Night"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
}

static void t_a_changed_event_keeps_the_text_of_a_person(ctest_t *test) {
    form_open_drafted(test);
    form_edit_by_person(test, 2u);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_name(form_event_id, "The Long Night"), EVTEST_OK);
    form_stale_is(test, EDITORIAL_STALE_EVENT_CHANGED);
    CHECK_EQ_U64(test, form_tick(test), 0u);
}

static void t_an_approved_post_past_the_first_ticks_stays(ctest_t *test) {
    editorial_post_stale stale = {.revision = 1u, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    form_open_drafted(test);
    form_approve(test);
    memcpy(stale.post_id, form_post_id, sizeof stale.post_id);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, true), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    form_send(test, FORM_DATE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
}

static void form_approved_correction(ctest_t *test, uint8_t origin) {
    editorial_post_approved approved = {.revision = 2u, .person = 7u};
    form_open_drafted(test);
    form_seed_live(test);
    form_write(test, 2u, origin);
    memcpy(approved.post_id, form_post_id, sizeof approved.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
}

static void form_correction_goes_stale(ctest_t *test, uint8_t origin) {
    editorial_post_stale stale = {.revision = 2u, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    form_approved_correction(test, origin);
    memcpy(stale.post_id, form_post_id, sizeof stale.post_id);
    CHECK_EQ_I64(test, drafting_bench_put_name(form_event_id, "The Long Night"), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, true), EVTEST_OK);
}

static bool form_waits_for_a_tick(void) {
    return drafting_is_behind(drafting_bench_state(), drafting_bench_places(), form_post_id);
}

static void t_a_stale_correction_of_a_live_post_is_written_anew(ctest_t *test) {
    form_correction_goes_stale(test, EDITORIAL_ORIGIN_SYSTEM);
    CHECK(test, form_waits_for_a_tick());
    CHECK_EQ_U64(test, form_tick(test), 1u);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_EDIT_WANTED, 0, &form_view));
    CHECK_EQ_U64(test, form_view.req.revision, 3u);
    CHECK(test, !form_waits_for_a_tick());
}

static void t_a_stale_correction_written_by_a_person_stays(ctest_t *test) {
    form_correction_goes_stale(test, EDITORIAL_ORIGIN_PERSON);
    CHECK(test, !form_waits_for_a_tick());
    CHECK_EQ_U64(test, form_tick(test), 0u);
}

static void t_an_approved_correction_asks_again_at_once(ctest_t *test) {
    form_approved_correction(test, EDITORIAL_ORIGIN_SYSTEM);
    form_send(test, FORM_TITLE);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1u);
}

static void t_a_form_already_in_the_log_renews_drafts_only(ctest_t *test) {
    const editorial_route_form_set form = form_with(FORM_TITLE);
    uint32_t asked_before;
    form_open_drafted(test);
    form_put_more_events(test, 2u);
    form_approve(test);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    asked_before = drafting_bench_count(EDITORIAL_STALE_WANTED);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_ROUTE_FORM_SET, &form, sizeof form, true), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 2u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), asked_before);
}

static void form_put_long_names(ctest_t *test, uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        uint8_t event_id[16];
        drafting_bench_event_id(event_id, first + index);
        CHECK_EQ_I64(test, drafting_bench_put_name(event_id, "A Harbour Night With A Very Long Name"), EVTEST_OK);
        CHECK(test, drafting_bench_fold_emitted_drafts());
        drafting_bench_forget();
    }
}

static void t_a_tick_asks_at_most_four_times_and_goes_on(ctest_t *test) {
    editorial_route_form_set form = form_with(FORM_TITLE);
    form.text_max_chars = 20u;
    form_open_drafted(test);
    form_put_more_events(test, 21u);
    form_put_long_names(test, FORM_EVENT + 16u, 6u);
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 16u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 4u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1u);
}

static void t_a_tick_leaves_a_story_post(ctest_t *test) {
    form_open_drafted(test);
    form_put_more_events(test, 16u);
    CHECK_EQ_U64(test, form_change(test, FORM_TITLE), 16u);
    CHECK_EQ_I64(test, drafting_bench_set_route_story(FORM_ROUTE, FORM_CHANNEL, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, form_tick(test), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0u);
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
            {"the_seventeenth_draft_is_written_again", t_the_seventeenth_draft_is_written_again},
            {"twenty_three_drafts_are_written_again", t_twenty_three_drafts_are_written_again},
            {"a_moved_clock_reaches_every_draft", t_a_moved_clock_reaches_every_draft},
            {"a_changed_event_keeps_the_text_of_a_person", t_a_changed_event_keeps_the_text_of_a_person},
            {"an_approved_post_past_the_first_ticks_stays", t_an_approved_post_past_the_first_ticks_stays},
            {"a_stale_correction_of_a_live_post_is_written_anew", t_a_stale_correction_of_a_live_post_is_written_anew},
            {"a_stale_correction_written_by_a_person_stays", t_a_stale_correction_written_by_a_person_stays},
            {"an_approved_correction_asks_again_at_once", t_an_approved_correction_asks_again_at_once},
            {"a_tick_asks_at_most_four_times_and_goes_on", t_a_tick_asks_at_most_four_times_and_goes_on},
            {"a_tick_leaves_a_story_post", t_a_tick_leaves_a_story_post},
            {"a_form_already_in_the_log_renews_drafts_only", t_a_form_already_in_the_log_renews_drafts_only},
            {"forty_drafts_are_written_again_over_a_restart", t_forty_drafts_are_written_again_over_a_restart},
            {"a_restart_before_the_first_tick_loses_nothing", t_a_restart_before_the_first_tick_loses_nothing},
            {"a_second_change_in_the_middle_starts_over", t_a_second_change_in_the_middle_starts_over},
            {"a_removed_form_reaches_every_draft", t_a_removed_form_reaches_every_draft},
            {"a_draft_edited_by_a_person_is_kept_and_asks_again", t_a_draft_edited_by_a_person_is_kept_and_asks_again})
