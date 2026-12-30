#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { NAMES_WINTER_UTC = 1800043200, NAMES_SUMMER_UTC = 1815850800 };

static const char NAMES_CYRILLIC[] = "Лятна вечер под звездите с музика ";

static posting_view_bench names_bench;

static editorial_posting_answered names_answer(uint8_t action) {
    editorial_posting_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer.call.address = (call_address){.system = 1u, .slot = 1u};
    answer.action = action;
    answer.outcome = 1u;
    return answer;
}

static void names_channel_named(uint8_t channel, const char *name) {
    drafting_channel *slot = &posting_view_bench_drafting()->channels[channel - 1u];
    slot->used = 1u;
    slot->channel = channel;
    slot->name_bytes = (uint8_t)strlen(name);
    memcpy(slot->name, name, slot->name_bytes);
}

static void names_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                           .dst_start = {.month = 3u, .hour_utc = 1u}, .dst_end = {.month = 10u, .hour_utc = 1u}};
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
}

static posting_content_event *names_event(uint32_t num, const char *name, int64_t start_utc) {
    posting_content_event *event = &posting_view_bench_content()->events[num % POSTING_CONTENT_EVENTS_CAP];
    memset(event, 0, sizeof *event);
    posting_view_bench_id(event->event_id, 0x20u, num);
    event->used = 1u;
    event->has_core = 1u;
    event->start_utc = start_utc;
    event->has_name = 1u;
    event->name_len = (uint8_t)strlen(name);
    memcpy(event->name, name, event->name_len);
    return event;
}

static posts_entry *names_post(uint32_t num, uint8_t state, int64_t start_utc) {
    posting_view_bench_post_spec spec = {.num = num, .channel = 1u, .state = state, .text = "Post",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US + num, .event_start_utc = start_utc};
    posting_view_bench_seed_post(&spec);
    return &posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u];
}

static void names_open(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&names_bench));
    names_channel_named(1u, "Test channel");
}

static void names_render(ctest_t *test, const editorial_posting_answered *answer) {
    CHECK_EQ_I64(test, posting_view_bench_render(&names_bench, answer, NULL, 0), EVTEST_OK);
}

static bool names_has(const char *needle) {
    return strstr(names_bench.rendered, needle) != NULL;
}

static void t_waiting_names_winter_and_summer_local_time(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WAITING);
    names_open(test);
    names_zone(test);
    (void)names_post(1u, EDITORIAL_POST_DRAFT, 1);
    (void)names_post(2u, EDITORIAL_POST_DRAFT, 1);
    (void)names_event(1u, "Winter night", NAMES_WINTER_UTC);
    (void)names_event(2u, "Summer night", NAMES_SUMMER_UTC);
    names_render(test, &answer);
    CHECK(test, names_has("action=show do=look at it with show; `approve` refuses this post now, and show says why"
                          " channel=Test channel date=2027-01-15 22:00 title=Winter night\n"));
    CHECK(test, names_has("action=show do=look at it with show; `approve` refuses this post now, and show says why"
                          " channel=Test channel date=2027-07-17 22:00 title=Summer night\n"));
}

static void t_date_without_zone_rule_is_utc_with_z(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WAITING);
    names_open(test);
    (void)names_post(1u, EDITORIAL_POST_DRAFT, NAMES_WINTER_UTC);
    (void)names_event(1u, "Winter night", NAMES_WINTER_UTC);
    names_render(test, &answer);
    CHECK(test, names_has(" date=2027-01-15 20:00Z title=Winter night\n"));
}

static void names_cyrillic_setup(ctest_t *test, editorial_posting_answered *answer) {
    char title[57] = {0};
    names_open(test);
    memcpy(title, NAMES_CYRILLIC, 56u);
    (void)names_post(1u, EDITORIAL_POST_DRAFT, NAMES_WINTER_UTC);
    (void)names_event(1u, title, NAMES_WINTER_UTC);
    posting_view_bench_id(answer->event_id, 0x20u, 1u);
    posting_view_bench_id(answer->post_id, 0x10u, 1u);
}

static void t_cyrillic_title_of_56_bytes_is_whole(ctest_t *test) {
    static const uint8_t actions[3] = {POSTING_TOOL_WAITING, POSTING_TOOL_WHERE, POSTING_TOOL_SHOW};
    for (size_t index = 0; index < 3u; index++) {
        editorial_posting_answered answer = names_answer(actions[index]);
        char expected[80] = {0};
        names_cyrillic_setup(test, &answer);
        memcpy(expected, NAMES_CYRILLIC, 56u);
        expected[56] = '\n';
        names_render(test, &answer);
        CHECK_EQ_U64(test, posting_view_bench_content()->events[1].name_len, 56);
        CHECK(test, names_has(expected));
    }
}

static void t_a_post_without_an_event_never_moves_behind_the_ended_ones(ctest_t *test) {
    const posting_view_facts facts = {.content = posting_view_bench_content()};
    const post_known_books books = posting_facts_books(&facts);
    posts_entry *entry;
    names_open(test);
    entry = names_post(1u, EDITORIAL_POST_DRAFT, 1800000000);
    CHECK(test, post_known_rank(&books, entry, 1800000001) != 1800000000);
    posting_approval_mark_no_event(entry->event_id);
    CHECK_EQ_I64(test, post_known_rank(&books, entry, 1800000001), 1800000000);
}

static void t_composed_post_is_written_by_a_person(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WAITING);
    names_open(test);
    names_zone(test);
    names_post(1u, EDITORIAL_POST_DRAFT, NAMES_SUMMER_UTC)->origin = EDITORIAL_ORIGIN_PERSON;
    names_render(test, &answer);
    CHECK(test, names_has("channel=Test channel date=2027-07-17 22:00 title=(written by a person)\n"));
    answer = names_answer(POSTING_TOOL_SHOW);
    posting_view_bench_id(answer.post_id, 0x10u, 1u);
    names_render(test, &answer);
    CHECK(test, names_has("\ntitle: (written by a person)\ndate: 2027-07-17 22:00\nchannel_name: Test channel\n"));
    CHECK(test, strstr(names_bench.rendered, "channel_name: ") < strstr(names_bench.rendered, "text_blob: "));
}

static void t_removed_event_is_named_as_removed(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WHERE);
    posts_entry *entry;
    names_open(test);
    entry = names_post(1u, EDITORIAL_POST_WITHDRAWN_STATE, NAMES_WINTER_UTC);
    entry->reason = EDITORIAL_WITHDRAW_EVENT_REMOVED;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    posting_view_bench_id(answer.event_id, 0x20u, 1u);
    names_render(test, &answer);
    CHECK(test, names_has("pub=none state=none channel=Test channel date=2027-01-15 20:00Z title=(event removed)\n"));
    entry->state = EDITORIAL_POST_DRAFT;
    entry->origin = EDITORIAL_ORIGIN_SYSTEM;
    names_render(test, &answer);
    CHECK(test, names_has("title=(event not known)\n"));
}

static void t_unknown_channel_is_left_out_and_controls_are_spaces(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WAITING);
    names_open(test);
    posting_view_bench_drafting()->channels[0].used = 0u;
    (void)names_post(1u, EDITORIAL_POST_DRAFT, NAMES_WINTER_UTC);
    (void)names_event(1u, "Two\nlines\x7f", NAMES_WINTER_UTC);
    names_render(test, &answer);
    CHECK(test, names_has("action=show do=look at it with show; `approve` refuses this post now, and show says why"
                          " date=2027-01-15 20:00Z title=Two lines \n"));
    CHECK(test, !names_has("channel="));
}

static void names_long_rows(void) {
    static const char title[] = "A very long event name that fills all of its fifty-six b";
    for (uint32_t num = 1u; num <= 16u; num++) {
        (void)names_post(num, EDITORIAL_POST_SCHEDULED_STATE, NAMES_WINTER_UTC);
        (void)names_event(num, title, NAMES_WINTER_UTC);
    }
    names_channel_named(1u, "A channel name of thirty-two byt");
}

static void names_long_waiting_pubs(void) {
    for (uint32_t num = 1u; num <= 16u; num++) {
        posting_view_bench_pub_spec spec = {.num = num, .channel = 1u, .state = EDITORIAL_PUB_WAITS_PERSON_STATE,
                                            .reason = EDITORIAL_WAIT_DESK_CONTENT,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US + num};
        posting_view_bench_seed_pub(&spec);
    }
}

static uint32_t names_rows(const char *text, size_t len, const char *prefix) {
    uint32_t rows_found = 0;
    size_t start = 0;
    size_t width = strlen(prefix);
    for (size_t index = 0; index < len; index++) {
        if (text[index] != '\n') continue;
        if (index - start >= width && memcmp(text + start, prefix, width) == 0) rows_found += 1u;
        start = index + 1u;
    }
    return rows_found;
}

static uint64_t names_number_after(const char *label) {
    const char *found = strstr(names_bench.rendered, label);
    uint64_t value = 0;
    if (found == NULL) return UINT64_MAX;
    for (found += strlen(label); *found >= '0' && *found <= '9'; found++) value = value * 10u + (uint64_t)(*found - '0');
    return value;
}

static void names_check_more(ctest_t *test, const char *prefix, const char *ending) {
    uint32_t inline_rows = names_rows(names_bench.rendered, names_bench.rendered_len, prefix);
    CHECK(test, inline_rows > 0u && inline_rows < 16u);
    CHECK(test, names_bench.rendered_len <= 4096u);
    CHECK_EQ_U64(test, names_number_after("\nmore="), 16u - inline_rows);
    CHECK_EQ_U64(test, names_number_after(" offset="), inline_rows);
    CHECK(test, names_has("list_blob: "));
    CHECK_EQ_U64(test, names_rows(names_bench.rendered, names_bench.rendered_len, ending), 1);
}

static void names_check_blob(ctest_t *test, const char *prefix) {
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    CHECK(test, posting_view_bench_blob(&names_bench, &blob, &blob_len));
    CHECK_EQ_U64(test, names_rows((const char *)blob, blob_len, prefix), 16);
}

static void names_check_rest(ctest_t *test, editorial_posting_answered *answer, const char *prefix) {
    uint32_t first = names_rows(names_bench.rendered, names_bench.rendered_len, prefix);
    answer->revision = first;
    names_render(test, answer);
    CHECK(test, names_rows(names_bench.rendered, names_bench.rendered_len, prefix) > 0u);
    if (!names_has("more=")) {
        CHECK_EQ_U64(test, names_rows(names_bench.rendered, names_bench.rendered_len, prefix), 16u - first);
    }
}

static void t_long_waiting_rows_that_do_not_fit_say_more(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_WAITING);
    answer.count = 16u;
    names_open(test);
    names_long_rows();
    names_long_waiting_pubs();
    names_render(test, &answer);
    names_check_more(test, "pub ", "waiting: 16");
    names_check_blob(test, "pub ");
    names_check_rest(test, &answer, "pub ");
}

static void names_alert(uint32_t num, uint8_t kind, uint8_t channel) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num - 1u];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->channel = channel;
    record->count = 1u;
    record->first_us = POSTING_VIEW_BENCH_BASE_US;
    record->last_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num;
    posting_view_bench_id(record->subject, 0x30u, num);
    posting_view_bench_id(record->post_id, 0x10u, num);
}

static void t_long_alert_rows_that_do_not_fit_say_more(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_ALERTS);
    answer.count = 16u;
    names_open(test);
    names_long_rows();
    for (uint32_t num = 1u; num <= 16u; num++) names_alert(num, POSTING_ALERT_PUB_ATTENTION, 1u);
    names_render(test, &answer);
    names_check_more(test, "alert ", "alerts: 16 dropped=0");
    names_check_blob(test, "alert ");
    names_check_rest(test, &answer, "alert ");
}

static void t_alert_rows_name_the_channel_without_a_second_key(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_ALERTS);
    names_open(test);
    (void)names_post(1u, EDITORIAL_POST_APPROVED_STATE, NAMES_WINTER_UTC);
    (void)names_event(1u, "Winter night", NAMES_WINTER_UTC);
    names_alert(1u, POSTING_ALERT_PUB_ATTENTION, 1u);
    names_render(test, &answer);
    CHECK(test, names_has(" channel=1 event="));
    CHECK(test, names_has(" channel_name=Test channel date=2027-01-15 20:00Z title=Winter night\n"));
    names_alert(1u, POSTING_ALERT_DESK_STOPPED, 0u);
    names_render(test, &answer);
    CHECK(test, names_has(" channel=Test channel date=2027-01-15 20:00Z title=Winter night\n"));
}

static void t_alert_row_of_a_post_online_prints_its_address(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_ALERTS);
    posting_view_bench_pub_spec online = {.num = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                          .url = "https://desk.example/p/1"};
    names_open(test);
    (void)names_post(1u, EDITORIAL_POST_WITHDRAWN_STATE, NAMES_WINTER_UTC);
    (void)names_event(1u, "Winter night", NAMES_WINTER_UTC);
    names_alert(1u, POSTING_ALERT_PUB_ATTENTION, 1u);
    names_render(test, &answer);
    CHECK(test, !names_has(" address="));
    posting_view_bench_seed_pub(&online);
    names_render(test, &answer);
    CHECK(test, names_has(" address=https://desk.example/p/1 channel_name=Test channel "));
    names_alert(1u, POSTING_ALERT_DESK_STOPPED, 0u);
    names_render(test, &answer);
    CHECK(test, !names_has(" address="));
}

static void names_image_row(posting_content_event *event, uint16_t order, const char *variant, const char *url) {
    posting_pictures_image *row = &event->images[event->images_count];
    row->order = order;
    row->var_len = (uint8_t)strlen(variant);
    row->url_len = (uint16_t)strlen(url);
    memcpy(row->variant, variant, row->var_len);
    memcpy(row->url, url, row->url_len);
    event->images_count += 1u;
    event->has_images = 1u;
}

static void names_image_setup(ctest_t *test) {
    static const char base[] = "https://images.example/";
    posting_content_state *content = posting_view_bench_content();
    posting_content_event *event;
    posts_entry *entry;
    names_open(test);
    entry = names_post(1u, EDITORIAL_POST_DRAFT, NAMES_WINTER_UTC);
    entry->image_count = 3u;
    memcpy(entry->images, "square", 6u);
    memcpy(entry->images + EDITORIAL_IMAGE_NAME_BYTES, "story", 5u);
    memcpy(entry->images + 2 * EDITORIAL_IMAGE_NAME_BYTES, "wide", 4u);
    content->has_image_base = 1u;
    content->image_base_bytes = (uint16_t)strlen(base);
    memcpy(content->image_base, base, content->image_base_bytes);
    event = names_event(1u, "Winter night", NAMES_WINTER_UTC);
    names_image_row(event, 2u, "square", "https://images.example/later.jpg");
    names_image_row(event, 1u, "square", "https://images.example/first.jpg");
    names_image_row(event, 1u, "story", "https://elsewhere.example/story.jpg");
}

static void names_content_pub(const posts_entry *entry) {
    posting_content_state *content = posting_view_bench_content();
    posting_content_post *post = &content->posts[0];
    posting_content_pub *pub = &content->pubs[0];
    post->used = 1u;
    post->revision = 1u;
    post->image_count = entry->image_count;
    memcpy(post->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(post->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    memcpy(post->images, entry->images, EDITORIAL_IMAGES_BYTES);
    pub->used = 1u;
    pub->revision = 1u;
    memcpy(pub->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(pub->pub_id, 0x30u, 1u);
}

static void t_show_prints_each_picture_as_posting_content_resolves_it(ctest_t *test) {
    editorial_posting_answered answer = names_answer(POSTING_TOOL_SHOW);
    static posting_content_view resolved;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    names_image_setup(test);
    posting_view_bench_id(answer.post_id, 0x10u, 1u);
    posting_view_bench_id(pub_id, 0x30u, 1u);
    names_content_pub(&posting_view_bench_posts()->entries[0]);
    names_render(test, &answer);
    CHECK(test, names_has("image: square https://images.example/first.jpg\n"
                          "image: story (no address)\nimage: wide (no address)\n"));
    CHECK(test, posting_content_lookup(posting_view_bench_content(), pub_id, &resolved));
    CHECK_EQ_U64(test, resolved.images[0].has_url, 1);
    CHECK_EQ_U64(test, resolved.images[0].url_len, strlen("https://images.example/first.jpg"));
    CHECK_EQ_U64(test, resolved.images[1].has_url, 0);
    CHECK_EQ_U64(test, resolved.images[2].has_url, 0);
}

CTEST_SUITE("posting_view_names",
            {"waiting_names_winter_and_summer_local_time", t_waiting_names_winter_and_summer_local_time},
            {"date_without_zone_rule_is_utc_with_z", t_date_without_zone_rule_is_utc_with_z},
            {"cyrillic_title_of_56_bytes_is_whole", t_cyrillic_title_of_56_bytes_is_whole},
            {"a_post_without_an_event_never_moves_behind_the_ended_ones",
             t_a_post_without_an_event_never_moves_behind_the_ended_ones},
            {"composed_post_is_written_by_a_person", t_composed_post_is_written_by_a_person},
            {"removed_event_is_named_as_removed", t_removed_event_is_named_as_removed},
            {"unknown_channel_is_left_out_and_controls_are_spaces",
             t_unknown_channel_is_left_out_and_controls_are_spaces},
            {"long_waiting_rows_that_do_not_fit_say_more", t_long_waiting_rows_that_do_not_fit_say_more},
            {"long_alert_rows_that_do_not_fit_say_more", t_long_alert_rows_that_do_not_fit_say_more},
            {"alert_rows_name_the_channel_without_a_second_key", t_alert_rows_name_the_channel_without_a_second_key},
            {"alert_row_of_a_post_online_prints_its_address", t_alert_row_of_a_post_online_prints_its_address},
            {"show_prints_each_picture_as_posting_content_resolves_it",
             t_show_prints_each_picture_as_posting_content_resolves_it})
