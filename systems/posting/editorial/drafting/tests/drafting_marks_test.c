#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum { MARKS_CHANNEL = 1, MARKS_NIGHTS = 40, MARKS_POSTS = 80, MARKS_FIRST_EVENT = 5, MARKS_TITLE = 1, MARKS_DATE = 2,
       MARKS_OFFSET = 7200, MARKS_NEW_OFFSET = 10800 };

typedef struct marks_who {
    uint32_t night;
    const char *lang;
} marks_who;

static marks_who marks_at(uint32_t index) {
    return (marks_who){.night = index / 2u, .lang = index % 2u == 0u ? "en" : "bg"};
}

static const drafting_post *marks_post(ctest_t *test, uint32_t index) {
    const marks_who who = marks_at(index);
    uint8_t event_id[16];
    uint8_t post_id[16];
    drafting_bench_event_id(event_id, MARKS_FIRST_EVENT + who.night);
    CHECK(test, drafting_post_id(event_id, MARKS_CHANNEL, who.lang, post_id));
    return drafting_post_find(drafting_bench_state(), post_id);
}

static void marks_set_form(ctest_t *test, uint16_t route_id) {
    const editorial_route_form_set form = {.route_id = route_id, .channel = MARKS_CHANNEL, .enabled = 1u,
                                           .parts = MARKS_TITLE | MARKS_DATE, .image_max = 4u};
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
}

static void marks_set_zone(ctest_t *test, int32_t offset_s) {
    const editorial_rule_zone_set zone = {.std_offset_s = offset_s, .dst_offset_s = offset_s};
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_step(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVTEST_OK);
}

static void marks_put_night(ctest_t *test, uint32_t night) {
    calendar_event_set event = {.brand = 1u, .status = 1u};
    event.start_utc = DRAFTING_BENCH_START_UTC + 86400 + (int64_t)night * 3600;
    event.end_utc = event.start_utc + 3600;
    drafting_bench_event_id(event.event_id, MARKS_FIRST_EVENT + night);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_name(event.event_id, "Harbour Night"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
}

static void marks_open(ctest_t *test) {
    const drafting_bench_route english = {.route_id = 1u, .channel = MARKS_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                          .enabled = 1u, .lang = "en"};
    const drafting_bench_route bulgarian = {.route_id = 2u, .channel = MARKS_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                            .enabled = 1u, .lang = "bg"};
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(MARKS_CHANNEL, 1u, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&english), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&bulgarian), EVTEST_OK);
    marks_set_zone(test, MARKS_OFFSET);
    marks_set_form(test, 1u);
    marks_set_form(test, 2u);
    for (uint32_t night = 0; night < MARKS_NIGHTS; night++) marks_put_night(test, night);
    for (uint32_t index = 0; index < MARKS_POSTS; index++) CHECK(test, marks_post(test, index) != NULL);
}

static void marks_edit(ctest_t *test, uint32_t index) {
    const drafting_post *post = marks_post(test, index);
    const marks_who who = marks_at(index);
    editorial_post_drafted edited = {.editor = 7u, .channel = MARKS_CHANNEL, .brand = 1u, .origin = EDITORIAL_ORIGIN_PERSON};
    if (post == NULL) return;
    edited.revision = post->revision + 1u;
    edited.event_start_utc = DRAFTING_BENCH_START_UTC + 86400 + (int64_t)who.night * 3600;
    memcpy(edited.lang, who.lang, sizeof edited.lang);
    memcpy(edited.post_id, post->post_id, sizeof edited.post_id);
    memcpy(edited.event_id, post->event_id, sizeof edited.event_id);
    memcpy(edited.source_hash, post->source_hash, sizeof edited.source_hash);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_DRAFTED, &edited, sizeof edited, true), EVTEST_OK);
}

static void marks_approve(ctest_t *test, uint32_t index) {
    const drafting_post *post = marks_post(test, index);
    editorial_post_approved approved = {.person = 7u};
    posting_content_approval found;
    if (post == NULL) return;
    CHECK(test, posting_content_approval_of(drafting_bench_places(), post->post_id, &found));
    memcpy(approved.content_hash, found.hash, sizeof approved.content_hash);
    approved.revision = post->revision;
    memcpy(approved.post_id, post->post_id, sizeof approved.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
}

static void marks_open_mixed(ctest_t *test) {
    marks_open(test);
    for (uint32_t index = 0; index < MARKS_POSTS; index++) {
        if (index % 3u == 0u) marks_edit(test, index);
        else marks_approve(test, index);
    }
}

static uint32_t marks_take_stales(ctest_t *test, uint8_t reason) {
    uint32_t count = drafting_bench_count(EDITORIAL_STALE_WANTED);
    for (uint32_t index = 0; index < count; index++) {
        editorial_stale_wanted wanted = {0};
        editorial_post_stale stale = {0};
        uint32_t bytes = 0;
        const unsigned char *payload = drafting_bench_record(EDITORIAL_STALE_WANTED, index, &bytes);
        CHECK(test, payload != NULL && bytes == sizeof wanted);
        if (payload == NULL || bytes != sizeof wanted) return 0;
        memcpy(&wanted, payload, sizeof wanted);
        if (reason != 0) CHECK_EQ_U64(test, wanted.reason, reason);
        stale.revision = wanted.revision;
        stale.reason = wanted.reason;
        memcpy(stale.post_id, wanted.post_id, sizeof stale.post_id);
        CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, true), EVTEST_OK);
    }
    return count;
}

static uint32_t marks_tick(ctest_t *test, uint8_t reason) {
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(1u), EVTEST_OK);
    return marks_take_stales(test, reason);
}

static uint32_t marks_wake_s(void) {
    clock_wake wake = {0};
    uint32_t bytes = 0;
    const unsigned char *payload = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &bytes);
    if (payload == NULL || bytes != sizeof wake) return 0;
    memcpy(&wake, payload, sizeof wake);
    return wake.after_s;
}

static uint32_t marks_in_state(ctest_t *test, uint8_t state) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < MARKS_POSTS; index++) {
        const drafting_post *post = marks_post(test, index);
        if (post != NULL && post->state == state) count += 1u;
    }
    return count;
}

static void marks_settle(ctest_t *test) {
    CHECK_EQ_U64(test, marks_tick(test, 0u), 0u);
    CHECK(test, marks_wake_s() != 1u);
    drafting_bench_forget();
}

static void marks_rest_follows(ctest_t *test, uint8_t reason) {
    CHECK_EQ_U64(test, marks_take_stales(test, reason), 64u);
    CHECK_EQ_U64(test, marks_wake_s(), 1u);
    for (uint32_t tick = 0; tick < 4u; tick++) {
        if (tick == 2u) CHECK(test, drafting_bench_restart());
        CHECK_EQ_U64(test, marks_tick(test, reason), 4u);
    }
    CHECK_EQ_U64(test, marks_in_state(test, EDITORIAL_POST_STALE_STATE), MARKS_POSTS);
    CHECK_EQ_U64(test, marks_tick(test, 0u), 0u);
    CHECK(test, marks_wake_s() != 1u);
}

static void t_a_moved_clock_reaches_all_eighty(ctest_t *test) {
    uint32_t rest = 0;
    marks_open_mixed(test);
    marks_settle(test);
    marks_set_zone(test, MARKS_NEW_OFFSET);
    CHECK_EQ_U64(test, marks_take_stales(test, 0u), 64u);
    CHECK_EQ_U64(test, marks_wake_s(), 1u);
    for (uint32_t tick = 0; tick < 6u; tick++) {
        uint32_t asked = marks_tick(test, 0u);
        CHECK(test, asked <= 4u);
        CHECK(test, rest + asked >= 16u || marks_wake_s() == 1u);
        rest += asked;
    }
    CHECK_EQ_U64(test, rest, 16u);
    CHECK_EQ_U64(test, marks_in_state(test, EDITORIAL_POST_STALE_STATE), MARKS_POSTS);
}

static void t_a_moved_clock_reaches_eighty_edited_drafts(ctest_t *test) {
    marks_open(test);
    for (uint32_t index = 0; index < MARKS_POSTS; index++) marks_edit(test, index);
    marks_settle(test);
    marks_set_zone(test, MARKS_NEW_OFFSET);
    marks_rest_follows(test, EDITORIAL_STALE_RULE_CHANGED);
}

static void t_a_channel_that_goes_off_reaches_all_eighty(ctest_t *test) {
    marks_open(test);
    for (uint32_t index = 0; index < MARKS_POSTS; index += 2u) marks_edit(test, index);
    marks_settle(test);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(MARKS_CHANNEL, 0u, "one"), EVTEST_OK);
    marks_rest_follows(test, EDITORIAL_STALE_CHANNEL_DISABLED);
}

static void t_a_channel_that_comes_back_stops_the_rest(ctest_t *test) {
    marks_open(test);
    for (uint32_t index = 0; index < MARKS_POSTS; index++) marks_edit(test, index);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_enable_channel(MARKS_CHANNEL, 0u, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, marks_take_stales(test, EDITORIAL_STALE_CHANNEL_DISABLED), 64u);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(MARKS_CHANNEL, 1u, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, marks_tick(test, 0u), 0u);
    CHECK_EQ_U64(test, marks_in_state(test, EDITORIAL_POST_DRAFT), 16u);
}

static void t_the_same_setting_again_asks_nobody(ctest_t *test) {
    marks_open_mixed(test);
    marks_set_zone(test, MARKS_OFFSET);
    CHECK_EQ_U64(test, marks_take_stales(test, 0u), 0u);
    CHECK_EQ_U64(test, marks_tick(test, 0u), 0u);
    CHECK_EQ_U64(test, marks_in_state(test, EDITORIAL_POST_STALE_STATE), 0u);
}

static void t_a_new_edit_is_not_asked_again(ctest_t *test) {
    uint32_t left = MARKS_POSTS;
    marks_open_mixed(test);
    marks_set_zone(test, MARKS_NEW_OFFSET);
    CHECK_EQ_U64(test, marks_take_stales(test, 0u), 64u);
    for (uint32_t index = 0; index < MARKS_POSTS; index++) {
        const drafting_post *post = marks_post(test, index);
        if (post != NULL && post->state != EDITORIAL_POST_STALE_STATE) left = index;
    }
    CHECK(test, left < MARKS_POSTS);
    if (left >= MARKS_POSTS) return;
    marks_edit(test, left);
    marks_approve(test, left);
    for (uint32_t tick = 0; tick < 5u; tick++) (void)marks_tick(test, 0u);
    CHECK_EQ_U64(test, marks_in_state(test, EDITORIAL_POST_STALE_STATE), MARKS_POSTS - 1u);
    CHECK_EQ_U64(test, marks_post(test, left)->state, EDITORIAL_POST_APPROVED_STATE);
}

static void t_the_changed_facts_stay_with_an_edited_post(ctest_t *test) {
    uint8_t event_id[16];
    marks_open(test);
    marks_edit(test, 0u);
    drafting_bench_event_id(event_id, MARKS_FIRST_EVENT);
    CHECK_EQ_I64(test, drafting_bench_put_name(event_id, "Harbour Night"), EVTEST_OK);
    CHECK_EQ_U64(test, marks_post(test, 0u)->changed, 0u);
    CHECK_EQ_I64(test, drafting_bench_put_name(event_id, "Lantern Night"), EVTEST_OK);
    CHECK_EQ_U64(test, marks_post(test, 0u)->changed, DRAFT_EVENT_CHANGED_NAME);
    CHECK_EQ_U64(test, marks_post(test, 1u)->changed, 0u);
    CHECK_EQ_U64(test, marks_post(test, 2u)->changed, 0u);
    CHECK(test, drafting_bench_refold());
    CHECK_EQ_U64(test, marks_post(test, 0u)->changed, DRAFT_EVENT_CHANGED_NAME);
    marks_edit(test, 0u);
    CHECK_EQ_U64(test, marks_post(test, 0u)->changed, 0u);
}

static void marks_go_stale(ctest_t *test, uint32_t index, uint8_t reason) {
    const drafting_post *post = marks_post(test, index);
    editorial_post_stale stale = {.reason = reason};
    if (post == NULL) return;
    stale.revision = post->revision;
    memcpy(stale.post_id, post->post_id, sizeof stale.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, true), EVTEST_OK);
}

static void marks_send(ctest_t *test, uint32_t index, uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const drafting_post *post = marks_post(test, index);
    editorial_pub_due due = {.channel = MARKS_CHANNEL, .mode = EDITORIAL_MODE_API};
    if (post == NULL) return;
    due.revision = post->revision;
    CHECK(test, publications_key(post->post_id, post->revision, MARKS_CHANNEL, due.pub_id));
    memcpy(due.post_id, post->post_id, sizeof due.post_id);
    memcpy(pub_id, due.pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
}

static uint32_t marks_goes_live(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    editorial_pub_live live = {.live_utc = DRAFTING_BENCH_START_UTC, .channel = MARKS_CHANNEL,
                               .actor = EDITORIAL_PUB_ACTOR_WORKER, .confirmed = 1u};
    memcpy(live.pub_id, pub_id, sizeof live.pub_id);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_deliver(EDITORIAL_PUB_LIVE, &live, sizeof live), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0u);
    return drafting_bench_count(EDITORIAL_CLOCK_WAKE);
}

static uint32_t marks_told(ctest_t *test) {
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(1u), EVTEST_OK);
    return drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED);
}

static void t_marks_tell_when_the_event_overtook_a_send(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_edit(test, 0u);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_go_stale(test, 0u, EDITORIAL_STALE_EVENT_CHANGED);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 1u);
    CHECK_EQ_U64(test, marks_wake_s(), 1u);
    CHECK_EQ_U64(test, marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void t_marks_tell_when_a_new_draft_came_before_the_answer(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_go_stale(test, 0u, EDITORIAL_STALE_EVENT_CHANGED);
    marks_edit(test, 0u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 1u);
    CHECK_EQ_U64(test, marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void t_marks_tell_when_the_event_changes_while_a_correction_waits(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint32_t told = 0;
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 0u);
    marks_edit(test, 0u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    drafting_bench_forget();
    drafting_bench_event_id(event_id, MARKS_FIRST_EVENT);
    CHECK_EQ_I64(test, drafting_bench_put_name(event_id, "Lantern Night"), EVTEST_OK);
    told = drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED);
    CHECK_EQ_U64(test, told + marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void marks_rename(ctest_t *test, const char *name) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    drafting_bench_event_id(event_id, MARKS_FIRST_EVENT);
    CHECK_EQ_I64(test, drafting_bench_put_name(event_id, name), EVTEST_OK);
}

static void t_marks_tell_when_the_event_overtook_a_send_of_a_stale_post(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_edit(test, 0u);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_go_stale(test, 0u, EDITORIAL_STALE_RULE_CHANGED);
    marks_rename(test, "Lantern Night");
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 1u);
    CHECK_EQ_U64(test, marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void marks_reject(ctest_t *test, uint32_t index) {
    const drafting_post *post = marks_post(test, index);
    editorial_post_rejected rejected = {.reason = 1u, .actor = 1u};
    if (post == NULL) return;
    rejected.revision = post->revision;
    memcpy(rejected.post_id, post->post_id, sizeof rejected.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_REJECTED, &rejected, sizeof rejected, true), EVTEST_OK);
}

static void t_marks_tell_when_the_event_overtook_a_send_below_a_rejected_text(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_edit(test, 0u);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_edit(test, 0u);
    marks_reject(test, 0u);
    marks_rename(test, "Lantern Night");
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 1u);
    CHECK_EQ_U64(test, marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void t_marks_stay_quiet_when_only_the_pictures_of_a_stale_post_change(ctest_t *test) {
    const calendar_image_row picture = {.order = 1u, .var_len = 4u, .url_len = 29u, .variant = "main",
                                        .url = "https://img.example.test/lamp"};
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    uint8_t event_id[CALENDAR_ID_BYTES];
    marks_open(test);
    marks_edit(test, 0u);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_go_stale(test, 0u, EDITORIAL_STALE_RULE_CHANGED);
    drafting_bench_event_id(event_id, MARKS_FIRST_EVENT);
    CHECK_EQ_I64(test, drafting_bench_put_images(event_id, &picture, 1u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, marks_post(test, 0u)->changed, DRAFT_EVENT_CHANGED_PICTURES);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 0u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void t_marks_stay_quiet_when_nothing_overtook_it(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 0u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    marks_go_stale(test, 0u, EDITORIAL_STALE_RULE_CHANGED);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 0u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static void t_marks_tell_every_overtaken_send_over_the_ticks(ctest_t *test) {
    static uint8_t pub_ids[10][EDITORIAL_ID_BYTES];
    uint32_t told = 0;
    marks_open(test);
    for (uint32_t index = 0; index < 10u; index++) {
        marks_approve(test, index);
        marks_send(test, index, pub_ids[index]);
        marks_go_stale(test, index, EDITORIAL_STALE_EVENT_CHANGED);
    }
    for (uint32_t index = 0; index < 10u; index++) (void)marks_goes_live(test, pub_ids[index]);
    told = marks_told(test);
    CHECK(test, told < 10u);
    CHECK_EQ_U64(test, marks_wake_s(), 1u);
    for (uint32_t round = 0; round < 2u; round++) told += marks_told(test);
    CHECK_EQ_U64(test, told, 10u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
}

static uint32_t marks_set_status(ctest_t *test, uint8_t status, uint8_t reason) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400, .brand = 1u, .status = status};
    editorial_pub_attention told = {0};
    const unsigned char *bytes;
    uint32_t count;
    uint32_t len = 0;
    event.end_utc = event.start_utc + 3600;
    drafting_bench_event_id(event.event_id, MARKS_FIRST_EVENT);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    count = drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED);
    bytes = count == 0 ? NULL : drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0u, &len);
    if (bytes != NULL && len == sizeof told) memcpy(&told, bytes, sizeof told);
    CHECK_EQ_U64(test, told.reason, count == 0 ? 0u : reason);
    return count;
}

static void t_marks_tell_when_a_correction_lands_while_hidden(ctest_t *test) {
    uint8_t first[EDITORIAL_ID_BYTES] = {0};
    uint8_t second[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, first);
    CHECK_EQ_U64(test, marks_goes_live(test, first), 0u);
    CHECK_EQ_U64(test, marks_set_status(test, DRAFTING_STATUS_HIDDEN, EDITORIAL_ATTENTION_EVENT_HIDDEN), 1u);
    marks_edit(test, 0u);
    marks_approve(test, 0u);
    marks_send(test, 0u, second);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, second), 1u);
    CHECK_EQ_U64(test, marks_wake_s(), 1u);
    CHECK_EQ_U64(test, marks_told(test), 1u);
    CHECK_EQ_U64(test, marks_told(test), 0u);
    CHECK_EQ_U64(test, marks_goes_live(test, second), 0u);
}

static void t_marks_tell_every_time_the_event_is_hidden(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    marks_open(test);
    marks_approve(test, 0u);
    marks_send(test, 0u, pub_id);
    CHECK_EQ_U64(test, marks_goes_live(test, pub_id), 0u);
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK_EQ_U64(test, marks_set_status(test, DRAFTING_STATUS_HIDDEN, EDITORIAL_ATTENTION_EVENT_HIDDEN), 1u);
        CHECK_EQ_U64(test, marks_set_status(test, DRAFTING_STATUS_HIDDEN, EDITORIAL_ATTENTION_EVENT_HIDDEN), 0u);
        CHECK(test, marks_set_status(test, DRAFTING_STATUS_PUBLISHED, EDITORIAL_ATTENTION_EVENT_CHANGED) > 0u);
        CHECK_EQ_U64(test, marks_set_status(test, DRAFTING_STATUS_PUBLISHED, EDITORIAL_ATTENTION_EVENT_CHANGED), 0u);
    }
}

CTEST_SUITE("drafting_marks",
            {"a_moved_clock_reaches_all_eighty", t_a_moved_clock_reaches_all_eighty},
            {"a_moved_clock_reaches_eighty_edited_drafts", t_a_moved_clock_reaches_eighty_edited_drafts},
            {"a_channel_that_goes_off_reaches_all_eighty", t_a_channel_that_goes_off_reaches_all_eighty},
            {"a_channel_that_comes_back_stops_the_rest", t_a_channel_that_comes_back_stops_the_rest},
            {"the_same_setting_again_asks_nobody", t_the_same_setting_again_asks_nobody},
            {"a_new_edit_is_not_asked_again", t_a_new_edit_is_not_asked_again},
            {"the_changed_facts_stay_with_an_edited_post", t_the_changed_facts_stay_with_an_edited_post},
            {"tell_when_the_event_overtook_a_send", t_marks_tell_when_the_event_overtook_a_send},
            {"tell_when_a_new_draft_came_before_the_answer", t_marks_tell_when_a_new_draft_came_before_the_answer},
            {"tell_when_the_event_changes_while_a_correction_waits", t_marks_tell_when_the_event_changes_while_a_correction_waits},
            {"stay_quiet_when_nothing_overtook_it", t_marks_stay_quiet_when_nothing_overtook_it},
            {"tell_when_the_event_overtook_a_send_of_a_stale_post", t_marks_tell_when_the_event_overtook_a_send_of_a_stale_post},
            {"tell_when_the_event_overtook_a_send_below_a_rejected_text", t_marks_tell_when_the_event_overtook_a_send_below_a_rejected_text},
            {"stay_quiet_when_only_the_pictures_of_a_stale_post_change", t_marks_stay_quiet_when_only_the_pictures_of_a_stale_post_change},
            {"tell_every_overtaken_send_over_the_ticks", t_marks_tell_every_overtaken_send_over_the_ticks},
            {"tell_when_a_correction_lands_while_hidden", t_marks_tell_when_a_correction_lands_while_hidden},
            {"tell_every_time_the_event_is_hidden", t_marks_tell_every_time_the_event_is_hidden})
