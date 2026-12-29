#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/post_nights/post_nights_fold.h"

static post_nights_book post_nights_fold_book;
static post_nights_book post_nights_fold_before;
static posting_event_times post_nights_fold_times;
static uint8_t post_nights_fold_post[POST_NIGHTS_ID_BYTES];
static uint8_t post_nights_fold_events[POST_NIGHTS_MOST + 1][POST_NIGHTS_ID_BYTES];
static int64_t post_nights_fold_ends[POST_NIGHTS_MOST];

static void post_nights_fold_make_id(uint8_t out[POST_NIGHTS_ID_BYTES], uint8_t number) {
    memset(out, number, POST_NIGHTS_ID_BYTES);
}

static void post_nights_fold_open(void) {
    memset(&post_nights_fold_book, 0, sizeof post_nights_fold_book);
    memset(&post_nights_fold_times, 0, sizeof post_nights_fold_times);
    memset(post_nights_fold_post, 0, sizeof post_nights_fold_post);
    memset(post_nights_fold_events, 0, sizeof post_nights_fold_events);
    memset(post_nights_fold_ends, 0, sizeof post_nights_fold_ends);
    post_nights_fold_make_id(post_nights_fold_post, 9);
}

static void post_nights_fold_know(uint8_t number, uint64_t source_seq, int64_t end_utc) {
    uint8_t event_id[POSTING_EVENT_TIMES_ID_BYTES];
    memset(event_id, number, sizeof event_id);
    posting_event_fact fact = {.event_id = event_id, .source_seq = source_seq, .time_us = (int64_t)source_seq * 1000000,
                               .end_utc = end_utc, .kind = POSTING_EVENT_CORE};
    (void)posting_event_times_take(&post_nights_fold_times, &fact);
}

static void post_nights_fold_choose(uint32_t index, uint8_t number) {
    post_nights_fold_make_id(post_nights_fold_events[index], number);
}

static void post_nights_fold_the_ends_come_from_the_calendar(ctest_t *test) {
    const post_nights_row *row;
    post_nights_fold_open();
    post_nights_fold_know(1, 1, 1100);
    post_nights_fold_know(2, 2, 2200);
    post_nights_fold_choose(0, 1);
    post_nights_fold_choose(1, 2);
    post_nights_fold_choose(2, 3);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 3}));
    row = post_nights_find(&post_nights_fold_book, post_nights_fold_post);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->count, 3);
    CHECK_EQ_I64(test, row->end_utc[0], 1100);
    CHECK_EQ_I64(test, row->end_utc[1], 2200);
    CHECK_EQ_I64(test, row->end_utc[2], 0);
    CHECK_EQ_I64(test, row->end_utc[3], 0);
}

static void post_nights_fold_an_empty_list_frees_the_row(ctest_t *test) {
    static post_nights_book empty;
    post_nights_fold_open();
    memset(&empty, 0, sizeof empty);
    post_nights_fold_know(1, 1, 1100);
    post_nights_fold_choose(0, 1);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 1}));
    CHECK(test, post_nights_find(&post_nights_fold_book, post_nights_fold_post) != NULL);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 0}));
    CHECK(test, post_nights_find(&post_nights_fold_book, post_nights_fold_post) == NULL);
    CHECK_EQ_I64(test, memcmp(&post_nights_fold_book, &empty, sizeof empty), 0);
}

static void post_nights_fold_more_than_eight_changes_nothing(ctest_t *test) {
    post_nights_fold_open();
    for (uint32_t index = 0; index < POST_NIGHTS_MOST; index++) {
        post_nights_fold_know((uint8_t)(index + 1u), index + 1u, 1000 + (int64_t)index);
        post_nights_fold_choose(index, (uint8_t)(index + 1u));
    }
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 8}));
    post_nights_fold_before = post_nights_fold_book;
    post_nights_fold_choose(POST_NIGHTS_MOST, 9);
    CHECK(test, !post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 9}));
    CHECK_EQ_I64(test, memcmp(&post_nights_fold_book, &post_nights_fold_before, sizeof post_nights_fold_before), 0);
}

static void post_nights_fold_a_later_end_is_noted_in_every_row(ctest_t *test) {
    uint8_t event_one[POST_NIGHTS_ID_BYTES];
    post_nights_fold_open();
    post_nights_fold_know(1, 1, 1100);
    post_nights_fold_know(2, 1, 2200);
    post_nights_fold_make_id(event_one, 1);
    post_nights_fold_choose(0, 1);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 1}));
    post_nights_fold_make_id(post_nights_fold_post, 10);
    post_nights_fold_choose(0, 2);
    post_nights_fold_choose(1, 1);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 2}));
    post_nights_fold_know(1, 2, 5500);
    post_nights_note_end(&post_nights_fold_book, &post_nights_fold_times, event_one);
    CHECK_EQ_I64(test, post_nights_fold_book.rows[0].end_utc[0], 5500);
    CHECK_EQ_I64(test, post_nights_fold_book.rows[1].end_utc[1], 5500);
    CHECK_EQ_I64(test, post_nights_fold_book.rows[1].end_utc[0], 2200);
}

static bool post_nights_fold_take_as(uint8_t post, int64_t now_utc) {
    post_nights_fold_make_id(post_nights_fold_post, post);
    return post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = now_utc, .count = 1});
}

static void post_nights_fold_fill(ctest_t *test) {
    post_nights_fold_open();
    post_nights_fold_know(1, 1, 1100);
    post_nights_fold_choose(0, 1);
    for (uint8_t post = 100; post < 100 + POST_NIGHTS_ROWS; post++) CHECK(test, post_nights_fold_take_as(post, 500));
    CHECK(test, !post_nights_fold_take_as(200u, 500));
}

static void post_nights_fold_a_full_book_takes_the_row_of_a_finished_post(ctest_t *test) {
    uint8_t sought[POST_NIGHTS_ID_BYTES];
    uint8_t given_up[POST_NIGHTS_ID_BYTES] = {0};
    post_nights_fold_fill(test);
    post_nights_fold_make_id(sought, 107u);
    post_nights_note_use(&post_nights_fold_book, sought, POST_NIGHTS_ONLINE);
    post_nights_note_use(&post_nights_fold_book, sought, POST_NIGHTS_DRAFT);
    CHECK(test, !post_nights_fold_take_as(200u, 500));
    post_nights_note_use(&post_nights_fold_book, sought, POST_NIGHTS_ONLINE);
    CHECK(test, post_nights_find(&post_nights_fold_book, sought) != NULL && post_nights_has_room(&post_nights_fold_book, post_nights_fold_post, 500));
    CHECK(test, post_nights_takes_from(&post_nights_fold_book, &(post_nights_fact){.post_id = post_nights_fold_post, .now_utc = 500, .count = 1}, given_up));
    CHECK_EQ_MEM(test, given_up, sizeof given_up, sought, sizeof sought);
    CHECK(test, post_nights_fold_take_as(200u, 500));
    CHECK(test, post_nights_find(&post_nights_fold_book, sought) == NULL && !post_nights_fold_take_as(201u, 500));
}

static void post_nights_fold_use(uint8_t post, uint8_t use) {
    uint8_t post_id[POST_NIGHTS_ID_BYTES];
    post_nights_fold_make_id(post_id, post);
    post_nights_note_use(&post_nights_fold_book, post_id, use);
}

static uint8_t post_nights_fold_given_up(int64_t now_utc) {
    uint8_t given_up[POST_NIGHTS_ID_BYTES] = {0};
    post_nights_fold_make_id(post_nights_fold_post, 200u);
    (void)post_nights_takes_from(&post_nights_fold_book, &(post_nights_fact){.post_id = post_nights_fold_post, .now_utc = now_utc, .count = 1}, given_up);
    return given_up[0];
}

static void post_nights_fold_a_waiting_post_never_gives_its_row(ctest_t *test) {
    post_nights_fold_fill(test);
    for (uint8_t post = 100; post < 100 + POST_NIGHTS_ROWS; post++) post_nights_fold_use(post, POST_NIGHTS_WAITS);
    CHECK_EQ_U64(test, post_nights_fold_given_up(5000), 0);
    CHECK(test, !post_nights_fold_take_as(200u, 5000));
    CHECK(test, post_nights_fold_take_as(107u, 5000));
    CHECK_EQ_U64(test, post_nights_fold_given_up(5000), 0);
    post_nights_fold_use(120u, POST_NIGHTS_DRAFT);
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 0);
    CHECK_EQ_U64(test, post_nights_fold_given_up(5000), 120u);
}

static void post_nights_fold_a_row_that_is_over_goes_before_a_finished_one(ctest_t *test) {
    post_nights_fold_fill(test);
    post_nights_fold_use(101u, POST_NIGHTS_ONLINE);
    post_nights_fold_book.rows[9].end_utc[0] = 400;
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 109u);
    post_nights_fold_use(109u, POST_NIGHTS_WAITS);
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 101u);
}

static void post_nights_fold_a_stopped_post_goes_before_one_online(ctest_t *test) {
    post_nights_fold_fill(test);
    post_nights_fold_use(101u, POST_NIGHTS_ONLINE);
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 101u);
    post_nights_fold_use(120u, POST_NIGHTS_STOPPED);
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 120u);
    post_nights_fold_use(120u, POST_NIGHTS_DRAFT);
    CHECK_EQ_U64(test, post_nights_fold_given_up(500), 101u);
}

static void post_nights_fold_an_unknown_event_notes_nothing(ctest_t *test) {
    uint8_t unknown[POST_NIGHTS_ID_BYTES];
    post_nights_fold_open();
    post_nights_fold_know(1, 1, 1100);
    post_nights_fold_choose(0, 1);
    CHECK(test, post_nights_take(&post_nights_fold_book, &post_nights_fold_times, &(post_nights_fact){
        .post_id = post_nights_fold_post, .event_ids = post_nights_fold_events[0], .now_utc = 500, .count = 1}));
    post_nights_fold_before = post_nights_fold_book;
    post_nights_fold_make_id(unknown, 7);
    post_nights_note_end(&post_nights_fold_book, &post_nights_fold_times, unknown);
    CHECK_EQ_I64(test, memcmp(&post_nights_fold_book, &post_nights_fold_before, sizeof post_nights_fold_before), 0);
}

CTEST_SUITE("post_nights_fold",
            {"the_ends_come_from_the_calendar", post_nights_fold_the_ends_come_from_the_calendar},
            {"a_full_book_takes_the_row_of_a_finished_post", post_nights_fold_a_full_book_takes_the_row_of_a_finished_post},
            {"a_waiting_post_never_gives_its_row", post_nights_fold_a_waiting_post_never_gives_its_row},
            {"a_row_that_is_over_goes_before_a_finished_one", post_nights_fold_a_row_that_is_over_goes_before_a_finished_one},
            {"a_stopped_post_goes_before_one_online", post_nights_fold_a_stopped_post_goes_before_one_online},
            {"an_empty_list_frees_the_row", post_nights_fold_an_empty_list_frees_the_row},
            {"more_than_eight_changes_nothing", post_nights_fold_more_than_eight_changes_nothing},
            {"a_later_end_is_noted_in_every_row", post_nights_fold_a_later_end_is_noted_in_every_row},
            {"an_unknown_event_notes_nothing", post_nights_fold_an_unknown_event_notes_nothing})
