#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_bench_approval.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/posting/system/tests/posting_week_texts.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { WEEK_CHANNEL = 3, WEEK_ROUTE = 1, WEEK_ROOM = 4096, WEEK_ADDRESS = 200, WEEK_LIVE_EVENT = 3 };

static posting_bench week_bench;
static _Alignas(8) unsigned char week_room[WEEK_ROOM];
static uint32_t week_used;
static char week_today[POSTING_WEEK_EVENTS][EDITORIAL_TEXT_MAX + 1u];

static uint16_t week_add(const char *text) {
    size_t len = strlen(text);
    uint16_t bytes = 0;
    if (len > WEEK_ROOM - week_used) return 0;
    memcpy(week_room + week_used, text, len);
    memcpy(&bytes, &len, sizeof bytes);
    week_used += bytes;
    return bytes;
}

static evstep_rc week_put_core(uint32_t num, const posting_week_event *event, uint8_t status) {
    calendar_event_set core = {.start_utc = event->start_utc, .end_utc = event->end_utc, .brand = 1u, .status = status};
    posting_bench_id(core.event_id, 0x20u, num);
    return posting_bench_routed(&week_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}

static evstep_rc week_put_name(uint32_t num, const char *name) {
    calendar_put_name head = {0};
    posting_bench_id(head.event_id, 0x20u, num);
    week_used = sizeof head;
    head.text_bytes = week_add(name);
    memcpy(week_room, &head, sizeof head);
    return posting_bench_routed(&week_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, week_room, week_used);
}

static evstep_rc week_put_content(uint32_t num, const posting_week_event *event) {
    calendar_event_content_set head = {0};
    posting_bench_id(head.event_id, 0x20u, num);
    week_used = sizeof head;
    head.short_description_en_bytes = week_add(event->short_en);
    head.short_description_bg_bytes = week_add(event->short_bg);
    head.dress_code_bytes = week_add(event->dress_en);
    head.dress_code_bg_bytes = week_add(event->dress_bg);
    memcpy(week_room, &head, sizeof head);
    return posting_bench_routed(&week_bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, week_room, week_used);
}

static evstep_rc week_put_images(uint32_t num, const posting_week_event *event) {
    static const char base[] = "https://media.example.test/";
    char address[WEEK_ADDRESS] = {0};
    e2e_image_spec rows[2] = {{"portrait", "https://media.example.test/week/other.jpg"}, {posting_week_variant, address}};
    memcpy(address, base, sizeof base - 1u);
    memcpy(address + sizeof base - 1u, event->picture, strlen(event->picture));
    return e2e_seed_event_images(&week_bench, num, rows, 2u);
}

static void week_put(ctest_t *test, uint32_t num, const posting_week_event *event) {
    CHECK_EQ_I64(test, week_put_name(num, event->name), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_put_content(num, event), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_put_images(num, event), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_put_core(num, event, 1u), EVSTEP_DONE);
}

static editorial_route_form_set week_form(void) {
    editorial_route_form_set form = {.route_id = WEEK_ROUTE, .channel = WEEK_CHANNEL, .enabled = 1u,
                                     .parts = POSTING_WEEK_FORM_PARTS, .date_style = POSTING_WEEK_FORM_DATE_STYLE,
                                     .image_max = POSTING_WEEK_FORM_IMAGE_MAX, .variant_count = 1u,
                                     .text_max_chars = POSTING_WEEK_FORM_TEXT_MAX};
    memcpy(form.lang_two, posting_week_lang_two, sizeof form.lang_two);
    memcpy(form.variants, posting_week_variant, strlen(posting_week_variant));
    return form;
}

static evstep_rc week_send_form(const editorial_route_form_set *form) {
    return posting_bench_step(&week_bench, EDITORIAL_ROUTE_FORM_SET, form, sizeof *form);
}

static evstep_rc week_set_zone(void) {
    editorial_rule_zone_set zone = {.std_offset_s = POSTING_WEEK_OFFSET_S, .dst_offset_s = POSTING_WEEK_OFFSET_S};
    return posting_bench_step(&week_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
}

static evstep_rc week_switch_on(void) {
    static const char name[] = "listing";
    editorial_channel_set head = {.channel = WEEK_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1u, .lang_count = 1u,
                                  .name_bytes = sizeof name - 1u};
    week_used = sizeof head;
    (void)week_add(name);
    memcpy(week_room, &head, sizeof head);
    return posting_bench_step(&week_bench, EDITORIAL_CHANNEL_SET, week_room, week_used);
}

static void week_open(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = WEEK_CHANNEL, .mode = 1u, .outcome_class = 1u, .service = 3u};
    CHECK(test, e2e_open(&week_bench));
    CHECK_EQ_I64(test, week_switch_on(), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&week_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route(&week_bench, WEEK_ROUTE, WEEK_CHANNEL, posting_week_lang_one), EVSTEP_DONE);
}

static void week_put_all(ctest_t *test) {
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) week_put(test, index, &posting_week_events[index]);
    e2e_drain_editorial(&week_bench, 3u);
}

static void week_open_with_form(ctest_t *test) {
    const editorial_route_form_set form = week_form();
    week_open(test);
    CHECK_EQ_I64(test, week_set_zone(), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    week_put_all(test);
}

static const posts_entry *week_post(uint32_t num) {
    static const posts_entry none;
    const posts_entry *post;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, num);
    if (!drafting_post_id(event_id, WEEK_CHANNEL, posting_week_lang_one, post_id)) return &none;
    post = posts_find(posting_bench_posts(&week_bench), post_id);
    return post != NULL ? post : &none;
}

static core_str_t week_text(uint32_t num) {
    return posts_text_of(posting_bench_posts(&week_bench), week_post(num)->post_id);
}

static void week_text_is(ctest_t *test, uint32_t num, const char *expected) {
    core_str_t text = week_text(num);
    CHECK_EQ_MEM(test, text.ptr, text.len, expected, strlen(expected));
}

static void week_state_is(ctest_t *test, uint32_t num, uint8_t state, uint32_t revision) {
    CHECK_EQ_U64(test, week_post(num)->state, state);
    CHECK_EQ_U64(test, week_post(num)->revision, revision);
}

static void week_approve(ctest_t *test, uint32_t num) {
    const posts_entry *post = week_post(num);
    editorial_approve_wanted wanted = {.person = 7u, .actor = 2u};
    memcpy(wanted.post_id, post->post_id, sizeof wanted.post_id);
    wanted.revision = post->revision;
    CHECK(test, posting_bench_approval_hash(&week_bench, post->post_id, wanted.content_hash));
    CHECK_EQ_I64(test, posting_bench_approve_ex(&week_bench, &wanted), EVSTEP_DONE);
    CHECK_EQ_U64(test, week_post(num)->state, EDITORIAL_POST_APPROVED_STATE);
}

static void t_the_week_reads_as_written(ctest_t *test) {
    week_open_with_form(test);
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) {
        const posts_entry *post = week_post(index);
        week_text_is(test, index, posting_week_events[index].text);
        week_state_is(test, index, EDITORIAL_POST_DRAFT, 1u);
        CHECK_EQ_U64(test, post->image_count, 1u);
        CHECK_EQ_STR(test, post->images, posting_week_variant);
    }
}

static void t_a_moved_and_a_renamed_event_get_new_texts(ctest_t *test) {
    week_open_with_form(test);
    week_put(test, POSTING_WEEK_MOVED, &posting_week_moved);
    week_put(test, POSTING_WEEK_RENAMED, &posting_week_renamed);
    CHECK_EQ_I64(test, week_put_core(POSTING_WEEK_CANCELLED, &posting_week_events[POSTING_WEEK_CANCELLED],
                                   DRAFTING_STATUS_CANCELLED), EVSTEP_DONE);
    week_text_is(test, POSTING_WEEK_MOVED, posting_week_moved.text);
    week_text_is(test, POSTING_WEEK_RENAMED, posting_week_renamed.text);
    week_text_is(test, 0u, posting_week_events[0].text);
    CHECK_EQ_U64(test, week_post(POSTING_WEEK_CANCELLED)->state, EDITORIAL_POST_WITHDRAWN_STATE);
}

static void t_without_a_zone_nothing_is_drafted(ctest_t *test) {
    const editorial_route_form_set form = week_form();
    week_open(test);
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    week_put_all(test);
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) CHECK_EQ_U64(test, week_post(index)->revision, 0u);
    CHECK_EQ_I64(test, week_set_zone(), EVSTEP_DONE);
    e2e_drain_editorial(&week_bench, 3u);
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) week_text_is(test, index, posting_week_events[index].text);
}

static void t_a_changed_form_makes_the_next_draft_and_asks_again(ctest_t *test) {
    editorial_route_form_set form = week_form();
    week_open_with_form(test);
    week_approve(test, 1u);
    form.parts = EDITORIAL_FORM_PART_TITLE;
    memset(form.lang_two, 0, sizeof form.lang_two);
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    week_state_is(test, 0u, EDITORIAL_POST_DRAFT, 1u);
    week_text_is(test, 0u, posting_week_events[0].text);
    week_state_is(test, 1u, EDITORIAL_POST_STALE_STATE, 1u);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    week_state_is(test, 0u, EDITORIAL_POST_DRAFT, 2u);
    week_text_is(test, 0u, "Lantern Supper");
    week_state_is(test, 1u, EDITORIAL_POST_STALE_STATE, 1u);
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    week_state_is(test, 0u, EDITORIAL_POST_DRAFT, 2u);
}

static void week_keep_todays_texts(void) {
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) {
        core_str_t text = week_text(index);
        memset(week_today[index], 0, sizeof week_today[index]);
        if (text.len > 0 && text.len <= EDITORIAL_TEXT_MAX) memcpy(week_today[index], text.ptr, text.len);
    }
}

static void t_a_removed_form_gives_the_draft_from_before(ctest_t *test) {
    const editorial_route_form_set form = week_form();
    const editorial_route_form_set removed = {.route_id = WEEK_ROUTE, .channel = WEEK_CHANNEL};
    uint8_t before[EDITORIAL_HASH_BYTES];
    week_open(test);
    week_put_all(test);
    week_keep_todays_texts();
    memcpy(before, week_post(0u)->source_hash, sizeof before);
    CHECK_EQ_I64(test, week_set_zone(), EVSTEP_DONE);
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) week_text_is(test, index, posting_week_events[index].text);
    CHECK_EQ_I64(test, week_send_form(&removed), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    for (uint32_t index = 0; index < POSTING_WEEK_EVENTS; index++) week_text_is(test, index, week_today[index]);
    CHECK(test, strstr(week_today[0], "Lantern Supper") != NULL);
    CHECK_EQ_MEM(test, week_post(0u)->source_hash, sizeof before, before, sizeof before);
}

static void week_publish(ctest_t *test, uint32_t num) {
    editorial_schedule_wanted plan = {.due_utc = POSTING_BENCH_START_UTC + 100, .revision = 1u, .channel = WEEK_CHANNEL,
                                      .actor = 1u};
    editorial_pub_flight_report flight = {.call_seq = 1u, .deadline_utc = POSTING_BENCH_START_UTC + 500, .call = 1u,
                                          .attempt = 1u, .channel = WEEK_CHANNEL, .actor = 1u, .sender = 1u};
    editorial_pub_live_report live = {.live_utc = POSTING_BENCH_START_UTC + 120, .channel = WEEK_CHANNEL, .actor = 1u,
                                      .sender = 1u};
    CHECK_EQ_I64(test, e2e_set_route_id(&week_bench, WEEK_CHANNEL, EDITORIAL_ROUTE_ID_LOCATION, "200002"), EVSTEP_DONE);
    week_approve(test, num);
    memcpy(plan.post_id, week_post(num)->post_id, sizeof plan.post_id);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_SCHEDULE_WANTED, &plan, sizeof plan), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 100u), EVSTEP_DONE);
    CHECK(test, publications_key(plan.post_id, 1u, WEEK_CHANNEL, flight.pub_id));
    memcpy(live.pub_id, flight.pub_id, sizeof live.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_PUB_FLIGHT_REPORT, &flight, sizeof flight), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_PUB_LIVE_REPORT, &live, sizeof live), EVSTEP_DONE);
}

static void t_a_live_post_stays_as_it_is_when_the_form_changes(ctest_t *test) {
    editorial_route_form_set form = week_form();
    uint32_t drafts;
    uint32_t alerts;
    week_open_with_form(test);
    week_publish(test, WEEK_LIVE_EVENT);
    drafts = e2e_area_count_kind(&week_bench, EDITORIAL_POST_DRAFTED);
    alerts = e2e_area_count_kind(&week_bench, EDITORIAL_PUB_ATTENTION_NEEDED);
    CHECK_EQ_U64(test, e2e_area_count_kind(&week_bench, EDITORIAL_PUB_LIVE), 1u);
    form.parts = EDITORIAL_FORM_PART_TITLE;
    CHECK_EQ_I64(test, week_send_form(&form), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_tick(&week_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&week_bench, EDITORIAL_POST_DRAFTED), drafts + POSTING_WEEK_EVENTS - 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&week_bench, EDITORIAL_PUB_ATTENTION_NEEDED), alerts);
    e2e_drain_editorial(&week_bench, 3u);
    week_text_is(test, WEEK_LIVE_EVENT, posting_week_events[WEEK_LIVE_EVENT].text);
    CHECK_EQ_U64(test, week_post(WEEK_LIVE_EVENT)->revision, 1u);
    week_state_is(test, 0u, EDITORIAL_POST_DRAFT, 2u);
}

CTEST_SUITE("posting_week_system",
            {"the_week_reads_as_written", t_the_week_reads_as_written},
            {"a_moved_and_a_renamed_event_get_new_texts", t_a_moved_and_a_renamed_event_get_new_texts},
            {"without_a_zone_nothing_is_drafted", t_without_a_zone_nothing_is_drafted},
            {"a_changed_form_makes_the_next_draft_and_asks_again", t_a_changed_form_makes_the_next_draft_and_asks_again},
            {"a_removed_form_gives_the_draft_from_before", t_a_removed_form_gives_the_draft_from_before},
            {"a_live_post_stays_as_it_is_when_the_form_changes", t_a_live_post_stays_as_it_is_when_the_form_changes})
