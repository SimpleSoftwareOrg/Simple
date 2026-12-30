#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/named_nights/named_nights.h"

enum {
    NAMED_TEST_NOW_S = 1000,
    NAMED_TEST_END_S = 5000,
    NAMED_TEST_OLD_END_S = 500,
    NAMED_TEST_PUBLISHED = 1,
    NAMED_TEST_HIDDEN = 4,
    NAMED_TEST_POST = 0xAA
};

static const int64_t NAMED_TEST_NOW_US = INT64_C(1000) * 1000000;

static const char NAMED_TEST_LIST_ONE[] = "[\"01000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_AB[] =
    "[\"01000000000000000000000000000000\","
    "\"02000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_BA[] =
    "[\"02000000000000000000000000000000\","
    "\"01000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_THREE[] =
    "[\"01000000000000000000000000000000\","
    "\"02000000000000000000000000000000\","
    "\"03000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_EIGHT[] =
    "[\"01000000000000000000000000000000\","
    "\"02000000000000000000000000000000\","
    "\"03000000000000000000000000000000\","
    "\"04000000000000000000000000000000\","
    "\"05000000000000000000000000000000\","
    "\"06000000000000000000000000000000\","
    "\"07000000000000000000000000000000\","
    "\"08000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_NINE[] =
    "[\"01000000000000000000000000000000\","
    "\"02000000000000000000000000000000\","
    "\"03000000000000000000000000000000\","
    "\"04000000000000000000000000000000\","
    "\"05000000000000000000000000000000\","
    "\"06000000000000000000000000000000\","
    "\"07000000000000000000000000000000\","
    "\"08000000000000000000000000000000\","
    "\"09000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_31[] =
    "[\"0100000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_33[] =
    "[\"010000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_BAD_HEX[] =
    "[\"0100000000000000000000000000000g\"]";
static const char NAMED_TEST_LIST_NUMBER[] = "[7]";
static const char NAMED_TEST_LIST_TWICE[] =
    "[\"01000000000000000000000000000000\","
    "\"01000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_UPPER[] =
    "[\"0A000000000000000000000000000000\"]";
static const char NAMED_TEST_LIST_UPPER_TWICE[] =
    "[\"0a000000000000000000000000000000\","
    "\"0A000000000000000000000000000000\"]";
static const char NAMED_TEST_FULL_WORDS[] =
    "Refused: 32 other hand-written posts are watched already, so nobody could be told when an event that this text names"
    " changes. Nothing was stored. Write the post without `events` (in an edit: `events` as []), or wait until the week"
    " and the named events of one of them are over. Withdraw only a post that is not out yet: withdrawing one that is online takes its message down.";
static const char NAMED_TEST_OWN_WORDS[] =
    "Refused: this post is about one event and follows it already; events is only for a post without an event of its own.";
static const char NAMED_TEST_BLOB_WORDS[] =
    "Refused: together with events give the text itself (text), not text_blob.";

static _Alignas(16) unsigned char named_nights_test_arena_memory[65536];
static core_arena_t named_nights_test_arena;
static posting_content_state named_nights_test_content;
static week_watch_state named_nights_test_week;
static char named_nights_test_room[1024];
static uint8_t named_nights_test_post_id[POST_NIGHTS_ID_BYTES] = {NAMED_TEST_POST};
static uint8_t named_nights_test_event_mark[EDITORIAL_ID_BYTES];

static void named_nights_test_make_id(uint32_t number, uint8_t out[EDITORIAL_ID_BYTES]) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = (uint8_t)(number & UINT8_MAX);
    out[1] = (uint8_t)((number >> 8) & UINT8_MAX);
}

static const json_value_t *named_nights_test_json(ctest_t *test, const char *text) {
    const json_value_t *root = NULL;
    size_t offset = 0;
    CHECK(test, core_arena_init(&named_nights_test_arena, named_nights_test_arena_memory,
                                sizeof named_nights_test_arena_memory));
    CHECK_EQ_I64(test, json_parse(&named_nights_test_arena, core_str_from_cstr(text), NULL, (json_output_t){&root, &offset}), JSON_OK);
    return root;
}

static bool named_nights_test_read(ctest_t *test, const char *text, named_nights *given) {
    const json_value_t *root = named_nights_test_json(test, text);
    return named_nights_read(root, given);
}

static void named_nights_test_open(void) {
    memset(&named_nights_test_content, 0, sizeof named_nights_test_content);
    memset(&named_nights_test_week, 0, sizeof named_nights_test_week);
    named_nights_test_content.times.has_newest = 1u;
    named_nights_test_content.times.newest_us = NAMED_TEST_NOW_US;
}

static void named_nights_test_add_times(uint32_t slot, uint32_t number, int64_t end_utc) {
    posting_event_row *row = &named_nights_test_content.times.rows[slot];
    memset(row, 0, sizeof *row);
    row->used = 1u;
    named_nights_test_make_id(number, row->event_id);
    row->held = 1u;
    row->end_utc = end_utc;
}

static void named_nights_test_add_event(uint32_t slot, uint32_t number, int64_t end_utc, uint8_t status) {
    posting_event_book_event *event = &named_nights_test_content.events[slot];
    *event = (posting_event_book_event){.start_utc = 0, .end_utc = end_utc, .used = 1u, .has_core = 1u,
                                        .status = status, .brand = 1u};
    named_nights_test_make_id(number, event->event_id);
    named_nights_test_add_times(slot, number, end_utc);
}

static void named_nights_test_add_removed(uint32_t slot, uint8_t number) {
    posting_event_row *row = &named_nights_test_content.times.rows[slot];
    memset(row, 0, sizeof *row);
    row->used = 1u;
    named_nights_test_make_id(number, row->event_id);
    row->has_removed = 1u;
}

static void named_nights_test_make_ask(named_nights_ask *ask) {
    posting_approval_mark_no_event(named_nights_test_event_mark);
    ask->content = &named_nights_test_content;
    ask->week = &named_nights_test_week;
    ask->post_id = named_nights_test_post_id;
    ask->event_id = named_nights_test_event_mark;
    ask->now_utc = NAMED_TEST_NOW_S;
}

static void named_nights_test_reset_buf(posting_view_buf *buf) {
    memset(named_nights_test_room, 0, sizeof named_nights_test_room);
    *buf = (posting_view_buf){.data = named_nights_test_room, .cap = sizeof named_nights_test_room - 1u};
}

static void named_nights_test_read_three(ctest_t *test) {
    named_nights given;
    const uint8_t zeroes[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, named_nights_test_read(test, "[\"03000000000000000000000000000000\","
                                             "\"01000000000000000000000000000000\","
                                             "\"02000000000000000000000000000000\"]", &given));
    CHECK_EQ_U64(test, given.is_given, 1u);
    CHECK_EQ_U64(test, given.fact.count, 3u);
    CHECK_EQ_U64(test, given.fact.event_ids[0], 3u);
    CHECK_EQ_U64(test, given.fact.event_ids[EDITORIAL_ID_BYTES], 1u);
    CHECK_EQ_U64(test, given.fact.event_ids[2u * EDITORIAL_ID_BYTES], 2u);
    CHECK_EQ_MEM(test, given.fact.event_ids + 3u * EDITORIAL_ID_BYTES, EDITORIAL_ID_BYTES, zeroes, EDITORIAL_ID_BYTES);
}

static void named_nights_test_read_eight(ctest_t *test) {
    named_nights given;
    CHECK(test, named_nights_test_read(test, NAMED_TEST_LIST_EIGHT, &given));
    CHECK_EQ_U64(test, given.fact.count, 8u);
    CHECK_EQ_U64(test, given.fact.event_ids[0], 1u);
    CHECK_EQ_U64(test, given.fact.event_ids[7u * EDITORIAL_ID_BYTES], 8u);
}

static void named_nights_test_a_list_is_read_in_its_order(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_read_three(test);
    named_nights_test_read_eight(test);
}

static void named_nights_test_wrong_one(ctest_t *test, const char *text) {
    named_nights given;
    const json_value_t *root;
    memset(&given, 0xFF, sizeof given);
    root = named_nights_test_json(test, text);
    CHECK(test, !named_nights_read(root, &given));
    CHECK_EQ_U64(test, given.is_given, 0u);
}

static void named_nights_test_a_wrong_list_is_not_read(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_wrong_one(test, "\"all\"");
    named_nights_test_wrong_one(test, "{}");
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_NINE);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_31);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_33);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_BAD_HEX);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_NUMBER);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_TWICE);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_UPPER);
    named_nights_test_wrong_one(test, NAMED_TEST_LIST_UPPER_TWICE);
}

static void named_nights_test_reason_open(void) {
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_add_removed(2u, 3u);
}

static void named_nights_test_reason_check(ctest_t *test, const char *expected) {
    named_nights given;
    named_nights_ask ask;
    posting_view_buf buf;
    named_nights_test_make_ask(&ask);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, NAMED_TEST_LIST_THREE, &given));
    CHECK(test, named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_STR(test, buf.data, expected);
}

static void named_nights_test_reason_removed(ctest_t *test) {
    named_nights_test_reason_open();
    named_nights_test_add_removed(1u, 2u);
    named_nights_test_reason_check(test, "Refused: event 02000000000000000000000000000000 was removed from the calendar. Leave it out of `events`.");
}

static void named_nights_test_reason_over(ctest_t *test) {
    named_nights_test_reason_open();
    named_nights_test_add_event(1u, 2u, NAMED_TEST_OLD_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_reason_check(test, "Refused: event 02000000000000000000000000000000 is over. Leave it out of `events`.");
}

static void named_nights_test_reason_unknown(ctest_t *test) {
    named_nights_test_reason_open();
    named_nights_test_reason_check(test, "Refused: event 02000000000000000000000000000000 is not in the calendar.");
}

static void named_nights_test_reason_hidden(ctest_t *test) {
    named_nights_test_reason_open();
    named_nights_test_add_event(1u, 2u, NAMED_TEST_END_S, NAMED_TEST_HIDDEN);
    named_nights_test_reason_check(test,
        "Refused: event 02000000000000000000000000000000 is not published in the calendar. Publish it there first.");
}

static void named_nights_test_fill_book(void) {
    uint32_t slot = 1u;
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_add_removed(2u, 3u);
    for (uint32_t number = 4u; number <= POSTING_EVENT_BOOK_ROWS + 1u; number++) {
        if (slot == 2u) slot += 1u;
        named_nights_test_add_event(slot, number, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
        slot += 1u;
    }
    named_nights_test_add_times(POSTING_EVENT_BOOK_ROWS, 2u, NAMED_TEST_END_S);
}

static void named_nights_test_reason_no_seat(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_fill_book();
    named_nights_test_reason_check(test,
        "Refused: event 02000000000000000000000000000000 has no room in posting now (it holds the 128 nearest). Leave it out of `events`.");
}

static void named_nights_test_each_reason_has_its_words(ctest_t *test) {
    named_nights_test_reason_removed(test);
    named_nights_test_reason_over(test);
    named_nights_test_reason_unknown(test);
    named_nights_test_reason_no_seat(test);
    named_nights_test_reason_hidden(test);
}

static void named_nights_test_a_post_of_an_event_takes_no_list(ctest_t *test) {
    named_nights given;
    named_nights_ask ask;
    posting_view_buf buf;
    uint8_t own_event[EDITORIAL_ID_BYTES] = {7};
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_make_ask(&ask);
    ask.event_id = own_event;
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, NAMED_TEST_LIST_ONE, &given));
    CHECK(test, named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_STR(test, buf.data, NAMED_TEST_OWN_WORDS);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, "[]", &given));
    CHECK(test, named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_STR(test, buf.data, NAMED_TEST_OWN_WORDS);
}

static void named_nights_test_fill_names(post_nights_book *book) {
    uint32_t place = 0u;
    for (uint8_t number = 1u; number <= 32u; number++) {
        post_nights_row *row = &book->rows[place];
        row->count = 1u;
        row->post_id[0] = number;
        row->event_ids[0][0] = 1u;
        row->end_utc[0] = NAMED_TEST_END_S;
        place += 1u;
    }
}

static void named_nights_test_fill_posts(void) {
    for (uint8_t number = 1u; number <= 32u; number++) {
        week_watch_post *post = &named_nights_test_week.posts[number - 1u];
        post->used = 1u;
        post->post_id[0] = number;
        post->start_utc = NAMED_TEST_NOW_S;
    }
}

static void named_nights_test_full_checks(ctest_t *test) {
    named_nights given;
    named_nights_ask ask;
    posting_view_buf buf;
    named_nights_test_make_ask(&ask);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, NAMED_TEST_LIST_ONE, &given));
    CHECK(test, named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_STR(test, buf.data, NAMED_TEST_FULL_WORDS);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, "[]", &given));
    CHECK(test, !named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_U64(test, buf.used, 0u);
    memset(&given, 0, sizeof given);
    named_nights_test_reset_buf(&buf);
    CHECK(test, !named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void named_nights_test_full_content(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_fill_names(&named_nights_test_content.names);
    named_nights_test_full_checks(test);
}

static void named_nights_test_full_week_book(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_fill_names(&named_nights_test_week.names);
    named_nights_test_full_checks(test);
}

static void named_nights_test_full_week_posts(ctest_t *test) {
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_fill_posts();
    named_nights_test_full_checks(test);
}

static void named_nights_test_a_full_book_refuses_only_when_nights_are_named(ctest_t *test) {
    named_nights_test_full_content(test);
    named_nights_test_full_week_book(test);
    named_nights_test_full_week_posts(test);
}

static void named_nights_test_put_book(post_nights_book *book, const uint8_t *ids, uint8_t count) {
    static const int64_t ends[POST_NIGHTS_MOST] = {5000, 5000, 5000, 5000, 5000, 5000, 5000, 5000};
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES] = {{0}};
    for (uint32_t index = 0u; index < count; index++) {
        memcpy(event_ids[index], ids + (size_t)index * POST_NIGHTS_ID_BYTES, POST_NIGHTS_ID_BYTES);
    }
    const post_nights_list list = {.event_ids = event_ids, .end_utc = ends, .post_id = named_nights_test_post_id, .count = count};
    memset(book, 0, sizeof *book);
    (void)post_nights_set(book, &list, NAMED_TEST_NOW_S);
}

static void named_nights_test_put_both(const uint8_t *ids, uint8_t count) {
    named_nights_test_put_book(&named_nights_test_content.names, ids, count);
    named_nights_test_put_book(&named_nights_test_week.names, ids, count);
}

static void named_nights_test_check_new(ctest_t *test, const char *given_text, uint8_t expected) {
    named_nights given;
    named_nights_ask ask;
    posting_view_buf buf;
    named_nights_test_make_ask(&ask);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_test_read(test, given_text, &given));
    CHECK(test, !named_nights_refused(&buf, &ask, &given));
    CHECK_EQ_U64(test, given.is_new, expected);
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void named_nights_test_same_both(ctest_t *test, const named_nights *seed) {
    named_nights_test_put_both(seed->fact.event_ids, seed->fact.count);
    named_nights_test_check_new(test, NAMED_TEST_LIST_AB, 0u);
    named_nights_test_check_new(test, NAMED_TEST_LIST_BA, 1u);
    named_nights_test_check_new(test, "[]", 1u);
}

static void named_nights_test_same_one(ctest_t *test, const named_nights *seed) {
    memset(&named_nights_test_content.names, 0, sizeof named_nights_test_content.names);
    memset(&named_nights_test_week.names, 0, sizeof named_nights_test_week.names);
    named_nights_test_put_book(&named_nights_test_content.names, seed->fact.event_ids, seed->fact.count);
    named_nights_test_check_new(test, NAMED_TEST_LIST_AB, 1u);
    memset(&named_nights_test_content.names, 0, sizeof named_nights_test_content.names);
    named_nights_test_put_book(&named_nights_test_week.names, seed->fact.event_ids, seed->fact.count);
    named_nights_test_check_new(test, NAMED_TEST_LIST_AB, 1u);
    memset(&named_nights_test_week.names, 0, sizeof named_nights_test_week.names);
    named_nights_test_check_new(test, "[]", 0u);
}

static void named_nights_test_the_same_list_is_not_new(ctest_t *test) {
    named_nights seed;
    named_nights_test_open();
    named_nights_test_add_event(0u, 1u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    named_nights_test_add_event(1u, 2u, NAMED_TEST_END_S, NAMED_TEST_PUBLISHED);
    CHECK(test, named_nights_test_read(test, NAMED_TEST_LIST_AB, &seed));
    named_nights_test_same_both(test, &seed);
    named_nights_test_same_one(test, &seed);
}

static void named_nights_test_events_with_a_blob_is_refused_in_words(ctest_t *test) {
    named_nights given;
    const json_value_t *root;
    posting_view_buf buf;
    root = named_nights_test_json(test, NAMED_TEST_LIST_ONE);
    named_nights_test_reset_buf(&buf);
    CHECK(test, named_nights_unread(&buf, root, false, &given));
    CHECK_EQ_STR(test, buf.data, NAMED_TEST_BLOB_WORDS);
    CHECK_EQ_U64(test, given.is_given, 0u);
    CHECK_EQ_U64(test, given.fact.count, 0u);
    named_nights_test_reset_buf(&buf);
    CHECK(test, !named_nights_unread(&buf, root, true, &given));
    CHECK_EQ_U64(test, given.is_given, 1u);
    CHECK_EQ_U64(test, buf.used, 0u);
}

CTEST_SUITE("named_nights",
            {"a_list_is_read_in_its_order", named_nights_test_a_list_is_read_in_its_order},
            {"a_wrong_list_is_not_read", named_nights_test_a_wrong_list_is_not_read},
            {"each_reason_has_its_words", named_nights_test_each_reason_has_its_words},
            {"a_post_of_an_event_takes_no_list", named_nights_test_a_post_of_an_event_takes_no_list},
            {"a_full_book_refuses_only_when_nights_are_named",
             named_nights_test_a_full_book_refuses_only_when_nights_are_named},
            {"the_same_list_is_not_new", named_nights_test_the_same_list_is_not_new},
            {"events_with_a_blob_is_refused_in_words", named_nights_test_events_with_a_blob_is_refused_in_words})
