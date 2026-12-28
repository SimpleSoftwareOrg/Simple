#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

enum { NAMED_START = 1800007200, NAMED_PUBLISHED = 1, NAMED_CANCELLED = 3, NAMED_HIDDEN = 4 };

static posting_content_state named_content;
static posting_content_approval named_found;
static char named_room[APPROVAL_WORDS_MAX];
static uint8_t named_hash[2][EDITORIAL_HASH_BYTES];
static const uint8_t named_post[EDITORIAL_ID_BYTES] = {0xA1};
static const uint8_t named_other[EDITORIAL_ID_BYTES] = {0xA2};
static const uint8_t named_no_event[EDITORIAL_ID_BYTES] = {0xA3};
static const uint8_t named_nights[2][EDITORIAL_ID_BYTES] = {{0x21}, {0x22}};

static void named_night(uint32_t which, uint8_t status) {
    posting_content_event *event = &named_content.events[which];
    memset(event, 0, sizeof *event);
    memcpy(event->event_id, named_nights[which], sizeof event->event_id);
    event->start_utc = NAMED_START + (int64_t)which * 86400;
    event->end_utc = event->start_utc + 7200;
    event->used = 1u;
    event->has_core = 1u;
    event->status = status;
    event->name_len = 4u;
    memcpy(event->name, "Jazz", 4u);
}

static void named_list(const uint8_t *post_id, uint8_t count) {
    static const int64_t ends[2] = {NAMED_START + 7200, NAMED_START + 86400 + 7200};
    const post_nights_list list = {.event_ids = named_nights, .end_utc = ends, .post_id = post_id, .count = count};
    (void)post_nights_set(&named_content.names, &list, 0);
}

static void named_open(uint8_t count) {
    memset(&named_content, 0, sizeof named_content);
    memset(&named_found, 0, sizeof named_found);
    named_night(0u, NAMED_PUBLISHED);
    named_night(1u, NAMED_PUBLISHED);
    named_list(named_post, count);
}

static const char *named_says(void) {
    posting_view_buf buf = {.data = named_room, .cap = sizeof named_room - 1u};
    const approval_words_case item = {.lead = "Not approved: ", .content = &named_content, .post_id = named_post, .found = &named_found,
                                      .why = APPROVAL_WORDS_NAMED_OFF, .state = EDITORIAL_POST_DRAFT};
    approval_words_say(&buf, &item);
    named_room[buf.used] = '\0';
    return named_room;
}

static approval_words_post named_ask(void) {
    return (approval_words_post){.content = &named_content, .post_id = named_post, .event_id = named_no_event, .state = EDITORIAL_POST_DRAFT,
                                 .revision = 1u, .channel = 1u};
}

static bool named_sum(uint32_t which) {
    const approval_words_post post = named_ask();
    return approval_words_sheet_hash(&post, &named_found, named_hash[which]);
}

static bool named_same(void) {
    return named_sum(1u) && memcmp(named_hash[0], named_hash[1], EDITORIAL_HASH_BYTES) == 0;
}

static void t_a_hidden_night_is_named_by_its_time_and_id(ctest_t *test) {
    named_open(2u);
    named_night(1u, NAMED_HIDDEN);
    CHECK_EQ_STR(test, named_says(), "Not approved: the post names the event on Saturday, 16 January 2027 at 10:00 UTC"
                                     " (22000000000000000000000000000000), and it is not published in the calendar. Publish it there, or take it out"
                                     " of the post: call edit with `events`, the list without it.");
    CHECK(test, strstr(named_room, "Jazz") == NULL);
}

static void t_a_removed_night_is_named_by_its_id(ctest_t *test) {
    const posting_event_fact fact = {.event_id = named_nights[0], .source_seq = 9u, .time_us = INT64_C(1000000) * NAMED_START,
                                     .kind = POSTING_EVENT_REMOVED};
    named_open(1u);
    CHECK(test, posting_event_times_take(&named_content.times, &fact));
    CHECK_EQ_STR(test, named_says(), "Not approved: the post names an event that was removed from the calendar (21000000000000000000000000000000)."
                                     " Take it out of the post: call edit with `events`, the list without it.");
}

static void t_a_night_that_is_public_again_asks_for_a_look(ctest_t *test) {
    named_open(1u);
    CHECK(test, strstr(named_says(), "look at the post with show, then approve it.") != NULL);
}

static bool named_may(void) {
    const approval_words_post post = named_ask();
    return approval_words_may_approve(&post, &named_found);
}

static void t_only_a_night_that_is_off_stops_the_yes(ctest_t *test) {
    named_open(2u);
    CHECK(test, named_may());
    named_night(0u, NAMED_CANCELLED);
    CHECK(test, named_may());
    named_night(1u, NAMED_HIDDEN);
    CHECK(test, !named_may());
    named_list(named_post, 1u);
    CHECK(test, named_may());
    named_list(named_post, 0u);
    named_list(named_other, 2u);
    CHECK(test, named_may());
}

static void t_the_sheet_covers_each_named_night(ctest_t *test) {
    named_open(2u);
    CHECK(test, named_sum(0u) && named_same());
    named_night(1u, NAMED_CANCELLED);
    CHECK(test, !named_same());
    named_night(1u, NAMED_PUBLISHED);
    CHECK(test, named_same());
    named_content.events[1].start_utc += 60;
    CHECK(test, !named_same());
    named_night(1u, NAMED_PUBLISHED);
    named_content.events[0].name[0] = 'L';
    CHECK(test, !named_same());
    named_night(0u, NAMED_PUBLISHED);
    named_list(named_post, 1u);
    CHECK(test, !named_same());
}

static void t_without_a_list_the_sheet_is_the_one_from_before(ctest_t *test) {
    named_open(0u);
    CHECK(test, named_sum(0u));
    named_list(named_other, 2u);
    CHECK(test, named_same());
    named_night(1u, NAMED_HIDDEN);
    CHECK(test, named_same());
}

CTEST_SUITE("approval_named",
            {"a_hidden_night_is_named_by_its_time_and_id", t_a_hidden_night_is_named_by_its_time_and_id},
            {"a_removed_night_is_named_by_its_id", t_a_removed_night_is_named_by_its_id},
            {"a_night_that_is_public_again_asks_for_a_look", t_a_night_that_is_public_again_asks_for_a_look},
            {"only_a_night_that_is_off_stops_the_yes", t_only_a_night_that_is_off_stops_the_yes},
            {"the_sheet_covers_each_named_night", t_the_sheet_covers_each_named_night},
            {"without_a_list_the_sheet_is_the_one_from_before", t_without_a_list_the_sheet_is_the_one_from_before})
