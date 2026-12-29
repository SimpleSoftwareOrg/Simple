#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/post_nights/post_nights_fold.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    POST_WEEK_NAMES_MONDAY = 1800230400,
    POST_WEEK_NAMES_DAY = 86400,
    POST_WEEK_NAMES_HOUR = 3600,
    POST_WEEK_NAMES_CANCELLED = 3,
    POST_WEEK_NAMES_HIDDEN = 4
};

typedef enum post_week_names_act {
    POST_WEEK_NAMES_LATER = 0,
    POST_WEEK_NAMES_LONGER = 1,
    POST_WEEK_NAMES_RENAMED = 2,
    POST_WEEK_NAMES_OFF = 3,
    POST_WEEK_NAMES_HIDDEN_ACT = 4
} post_week_names_act;

static posting_event_book_event post_week_names_events[POSTING_EVENT_BOOK_ROWS];
static posting_event_times post_week_names_times;
static posting_book_post post_week_names_posts[POSTING_BOOK_POSTS];
static post_nights_book post_week_names_book;

static void post_week_names_make_event_id(uint8_t out[POSTING_EVENT_BOOK_ID_BYTES], uint32_t number) {
    memset(out, 0, POSTING_EVENT_BOOK_ID_BYTES);
    memcpy(out, &number, sizeof number);
}

static void post_week_names_open(void) {
    memset(post_week_names_events, 0, sizeof post_week_names_events);
    memset(&post_week_names_times, 0, sizeof post_week_names_times);
    memset(post_week_names_posts, 0, sizeof post_week_names_posts);
    memset(&post_week_names_book, 0, sizeof post_week_names_book);
    posting_event_times_tick(&post_week_names_times, INT64_C(1000000) * POST_WEEK_NAMES_MONDAY);
    post_week_names_posts[0].used = 1u;
    post_week_names_posts[0].post_id[0] = 1u;
    post_week_names_posts[0].event_start_utc = POST_WEEK_NAMES_MONDAY + 9 * POST_WEEK_NAMES_HOUR;
    posting_approval_mark_no_event(post_week_names_posts[0].event_id);
}

static posting_event_book_event *post_week_names_put(uint32_t slot, int64_t start_utc) {
    posting_event_book_event *event = &post_week_names_events[slot];
    *event = (posting_event_book_event){.start_utc = start_utc, .end_utc = start_utc + 2 * POST_WEEK_NAMES_HOUR,
                                        .used = 1u, .has_core = 1u, .has_name = 1u, .name_len = 4u, .status = 1u,
                                        .brand = 1u, .name = "Jazz"};
    post_week_names_make_event_id(event->event_id, slot + 1u);
    return event;
}

static post_week_source post_week_names_source(void) {
    return (post_week_source){.events = post_week_names_events, .times = &post_week_names_times,
                              .names = &post_week_names_book};
}

static post_week_change post_week_names_before(uint32_t slot) {
    return (post_week_change){.posts = post_week_names_posts, .before = post_week_look(&post_week_names_events[slot]),
                              .now_utc = POST_WEEK_NAMES_MONDAY, .slot = slot};
}

static void post_week_names_agree(const post_week_source *source) {
    post_week_names_posts[0].week_events = post_week_agreed(source, &post_week_names_posts[0]);
    post_week_names_posts[0].setup.marks = 0;
}

static void post_week_names_remember_slots(uint32_t first_slot, uint32_t second_slot, uint32_t count) {
    uint8_t ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES] = {{0}};
    int64_t ends[POST_NIGHTS_MOST] = {0};
    uint32_t slots[2] = {first_slot, second_slot};
    post_nights_list list = {.event_ids = ids, .end_utc = ends, .post_id = post_week_names_posts[0].post_id};
    if (count > POST_NIGHTS_MOST) return;
    for (uint32_t index = 0; index < count; index++) {
        memcpy(ids[index], post_week_names_events[slots[index]].event_id, POST_NIGHTS_ID_BYTES);
        ends[index] = post_week_names_events[slots[index]].end_utc;
    }
    list.count = (uint8_t)count;
    (void)post_nights_set(&post_week_names_book, &list, POST_WEEK_NAMES_MONDAY);
}

static void post_week_names_remember_number(uint32_t number, int64_t end_utc) {
    uint8_t ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES] = {{0}};
    int64_t ends[POST_NIGHTS_MOST] = {0};
    post_nights_list list = {.event_ids = ids, .end_utc = ends, .post_id = post_week_names_posts[0].post_id, .count = 1};
    post_week_names_make_event_id(ids[0], number);
    ends[0] = end_utc;
    (void)post_nights_set(&post_week_names_book, &list, POST_WEEK_NAMES_MONDAY);
}

static void post_week_names_times_take(const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES], uint64_t source_seq,
                                       int64_t end_utc, posting_event_fact_kind kind) {
    const posting_event_fact fact = {.event_id = event_id, .source_seq = source_seq,
                                     .time_us = INT64_C(1000000) * POST_WEEK_NAMES_MONDAY + (int64_t)source_seq,
                                     .end_utc = end_utc, .kind = kind};
    (void)posting_event_times_take(&post_week_names_times, &fact);
}

static void post_week_names_know(uint32_t number, uint64_t source_seq, int64_t end_utc) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES] = {0};
    post_week_names_make_event_id(event_id, number);
    post_week_names_times_take(event_id, source_seq, end_utc, POSTING_EVENT_CORE);
}

static void post_week_names_do(posting_event_book_event *event, uint32_t act) {
    if (act == POST_WEEK_NAMES_LATER) event->start_utc += 60;
    if (act == POST_WEEK_NAMES_LONGER) event->end_utc += 60;
    if (act == POST_WEEK_NAMES_RENAMED) event->name[3] = 'x';
    if (act == POST_WEEK_NAMES_OFF) event->status = POST_WEEK_NAMES_CANCELLED;
    if (act == POST_WEEK_NAMES_HIDDEN_ACT) event->status = POST_WEEK_NAMES_HIDDEN;
}

static uint64_t post_week_names_marks_after(uint32_t act, bool named) {
    post_week_change change;
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    (void)post_week_names_put(7, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    if (named) post_week_names_remember_slots(7, 0, 1);
    post_week_names_agree(&source);
    change = post_week_names_before(7);
    post_week_names_do(&post_week_names_events[7], act);
    post_week_changed(&change, &post_week_names_events[7]);
    return post_week_names_posts[0].setup.marks;
}

static void post_week_names_a_named_night_outside_the_week_is_agreed(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    (void)post_week_names_put(5, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    (void)post_week_names_put(6, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY + POST_WEEK_NAMES_HOUR);
    CHECK_EQ_U64(test, post_week_agreed(&source, &post_week_names_posts[0]), 0);
    post_week_names_remember_slots(5, 0, 1);
    CHECK_EQ_U64(test, post_week_agreed(&source, &post_week_names_posts[0]), 32);
}

static void post_week_names_a_named_night_inside_the_week_counts_once(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    uint64_t without_name;
    uint64_t with_name;
    post_week_names_open();
    (void)post_week_names_put(3, POST_WEEK_NAMES_MONDAY + POST_WEEK_NAMES_DAY);
    without_name = post_week_agreed(&source, &post_week_names_posts[0]);
    post_week_names_remember_slots(3, 0, 1);
    with_name = post_week_agreed(&source, &post_week_names_posts[0]);
    CHECK_EQ_U64(test, without_name, 8);
    CHECK_EQ_U64(test, with_name, 8);
    CHECK_EQ_U64(test, with_name, without_name);
}

static uint64_t post_week_names_over_and_back(uint8_t status) {
    const post_week_source source = post_week_names_source();
    post_week_change change;
    post_week_names_open();
    post_week_names_put(5, POST_WEEK_NAMES_MONDAY - 10 * POST_WEEK_NAMES_DAY)->status = status == POST_WEEK_NAMES_HIDDEN ? status : 1u;
    post_week_names_remember_slots(5, 0, 1);
    post_week_names_agree(&source);
    change = post_week_names_before(5);
    (void)post_week_names_put(5, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_changed(&change, &post_week_names_events[5]);
    return post_week_names_posts[0].setup.marks;
}

/* A date may be typed wrongly into the past: a named night that is over is agreed too, so that its correction holds the post. */
static void post_week_names_a_hidden_named_night_is_not_agreed_and_an_ended_one_is(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    post_week_names_put(4, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY)->status = POST_WEEK_NAMES_HIDDEN;
    (void)post_week_names_put(5, POST_WEEK_NAMES_MONDAY - 10 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(4, 5, 2);
    CHECK_EQ_U64(test, post_week_agreed(&source, &post_week_names_posts[0]), 32);
    CHECK_EQ_U64(test, post_week_names_over_and_back(POST_WEEK_NAMES_LATER), POSTING_ROUTE_WEEK_CHANGED);
    CHECK_EQ_U64(test, post_week_names_over_and_back(POST_WEEK_NAMES_HIDDEN), POSTING_ROUTE_WEEK_CHANGED);
}

static void post_week_names_a_change_of_a_named_night_marks_the_post(ctest_t *test) {
    for (uint32_t act = POST_WEEK_NAMES_LATER; act <= POST_WEEK_NAMES_HIDDEN_ACT; act++) {
        CHECK_EQ_U64(test, post_week_names_marks_after(act, true), POSTING_ROUTE_WEEK_CHANGED);
        CHECK_EQ_U64(test, post_week_names_marks_after(act, false), 0);
    }
}

static void post_week_names_a_named_night_without_a_seat_is_not_followed(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES] = {0};
    post_week_names_open();
    post_week_names_remember_number(77, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_know(77, 1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    CHECK(test, !post_week_is_followed(&source, &post_week_names_posts[0]));
    post_week_names_make_event_id(event_id, 77);
    post_week_names_times_take(event_id, 2, POST_WEEK_NAMES_MONDAY - 1, POSTING_EVENT_CORE);
    post_nights_note_end(&post_week_names_book, &post_week_names_times, event_id);
    CHECK(test, post_week_is_followed(&source, &post_week_names_posts[0]));
}

static void post_week_names_check_why_removed(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_named named;
    post_week_names_open();
    (void)post_week_names_put(1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(1, 0, 1);
    post_week_names_times_take(post_week_names_events[1].event_id, 1, post_week_names_events[1].end_utc, POSTING_EVENT_CORE);
    post_week_names_times_take(post_week_names_events[1].event_id, 2, 0, POSTING_EVENT_REMOVED);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK_EQ_U64(test, named.why, POSTING_APPROVAL_EVENT_GONE);
    CHECK(test, named.event_id != NULL);
    if (named.event_id != NULL) CHECK_EQ_MEM(test, named.event_id, 16, post_week_names_events[1].event_id, 16);
}

static void post_week_names_check_why_hidden(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_named named;
    post_week_names_open();
    post_week_names_put(1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY)->status = POST_WEEK_NAMES_HIDDEN;
    post_week_names_remember_slots(1, 0, 1);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK_EQ_U64(test, named.why, POSTING_APPROVAL_EVENT_NOT_PUBLIC);
    CHECK(test, named.event_id != NULL);
    if (named.event_id != NULL) CHECK_EQ_MEM(test, named.event_id, 16, post_week_names_events[1].event_id, 16);
}

static void post_week_names_check_why_no_room(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_named named;
    post_week_names_open();
    post_week_names_remember_number(77, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_know(77, 1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK_EQ_U64(test, named.why, POSTING_APPROVAL_EVENT_NO_ROOM);
    CHECK(test, named.event_id != NULL);
}

static void post_week_names_check_why_ok_and_over(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_named named;
    post_week_names_open();
    (void)post_week_names_put(1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(1, 0, 1);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK(test, named.event_id == NULL);
    post_week_names_open();
    (void)post_week_names_put(1, POST_WEEK_NAMES_MONDAY - 10 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(1, 0, 1);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK(test, named.event_id == NULL);
}

static void post_week_names_check_why_first_of_two(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_named named;
    post_week_names_open();
    post_week_names_put(1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY)->status = POST_WEEK_NAMES_HIDDEN;
    (void)post_week_names_put(2, POST_WEEK_NAMES_MONDAY + 15 * POST_WEEK_NAMES_DAY);
    post_week_names_times_take(post_week_names_events[2].event_id, 1, post_week_names_events[2].end_utc, POSTING_EVENT_CORE);
    post_week_names_times_take(post_week_names_events[2].event_id, 2, 0, POSTING_EVENT_REMOVED);
    post_week_names_remember_slots(1, 2, 2);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK_EQ_U64(test, named.why, POSTING_APPROVAL_EVENT_NOT_PUBLIC);
    CHECK(test, named.event_id != NULL);
    if (named.event_id != NULL) CHECK_EQ_MEM(test, named.event_id, 16, post_week_names_events[1].event_id, 16);
}

static void post_week_names_why_names_the_first_night_that_is_off(ctest_t *test) {
    post_week_names_check_why_removed(test);
    post_week_names_check_why_hidden(test);
    post_week_names_check_why_no_room(test);
    post_week_names_check_why_ok_and_over(test);
    post_week_names_check_why_first_of_two(test);
}

static void post_week_names_without_a_book_nothing_is_named(ctest_t *test) {
    const post_week_source source = {.events = post_week_names_events, .times = &post_week_names_times, .names = NULL};
    post_week_named named;
    post_week_names_open();
    (void)post_week_names_put(1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_know(77, 1, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    named = post_week_named_why(&source, post_week_names_posts[0].post_id);
    CHECK(test, named.event_id == NULL);
    CHECK_EQ_U64(test, post_week_agreed(&source, &post_week_names_posts[0]), 0);
    CHECK(test, post_week_is_followed(&source, &post_week_names_posts[0]));
}

static void post_week_names_a_post_of_an_event_agrees_to_nothing_here(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    (void)post_week_names_put(2, POST_WEEK_NAMES_MONDAY + POST_WEEK_NAMES_DAY);
    (void)post_week_names_put(3, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(3, 0, 1);
    memset(post_week_names_posts[0].event_id, 0, POSTING_EVENT_BOOK_ID_BYTES);
    post_week_names_posts[0].event_id[0] = 42u;
    CHECK(test, post_nights_find(&post_week_names_book, post_week_names_posts[0].post_id) != NULL);
    CHECK_EQ_U64(test, post_week_agreed(&source, &post_week_names_posts[0]), 0);
}

static void post_week_names_a_removed_night_holds_even_when_it_was_over(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    for (uint32_t named = 0; named < 2u; named++) {
        post_week_change change;
        post_week_names_open();
        (void)post_week_names_put(7, POST_WEEK_NAMES_MONDAY - 14 * POST_WEEK_NAMES_DAY);
        post_week_names_remember_slots(7, 0, 1);
        post_week_names_agree(&source);
        CHECK_EQ_U64(test, post_week_names_posts[0].week_events, UINT64_C(1) << 7);
        change = post_week_names_before(7);
        change.names = named != 0 ? &post_week_names_book : NULL;
        change.event_id = post_week_names_events[7].event_id;
        post_week_gone(&change);
        CHECK_EQ_U64(test, (post_week_names_posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED) != 0, named);
        CHECK_EQ_U64(test, post_week_names_posts[0].week_events, 0);
    }
}

static bool post_week_names_wakes(int64_t old_end_utc, int64_t new_end_utc, uint32_t number, bool approved) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    post_week_names_open();
    post_week_names_posts[0].has_approval = approved ? 1u : 0u;
    post_week_names_remember_number(9u, old_end_utc);
    post_week_names_know(number, 5u, new_end_utc);
    post_week_names_make_event_id(event_id, number);
    post_week_woken(post_week_names_posts, &post_week_names_book, &post_week_names_times, event_id);
    return (post_week_names_posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
}

static void post_week_names_a_night_out_of_the_past_holds_without_a_seat(ctest_t *test) {
    const int64_t past = POST_WEEK_NAMES_MONDAY - POST_WEEK_NAMES_DAY;
    const int64_t later = POST_WEEK_NAMES_MONDAY + 20 * POST_WEEK_NAMES_DAY;
    CHECK(test, post_week_names_wakes(past, later, 9u, true));
    CHECK(test, !post_week_names_wakes(0, later, 9u, true));
    CHECK(test, !post_week_names_wakes(past, later, 9u, false));
    CHECK(test, !post_week_names_wakes(past, later, 8u, true));
    CHECK(test, !post_week_names_wakes(past, past + POST_WEEK_NAMES_HOUR, 9u, true));
}

CTEST_SUITE("post_week_names",
            {"a_named_night_outside_the_week_is_agreed", post_week_names_a_named_night_outside_the_week_is_agreed},
            {"a_named_night_inside_the_week_counts_once", post_week_names_a_named_night_inside_the_week_counts_once},
            {"a_hidden_named_night_is_not_agreed_and_an_ended_one_is",
             post_week_names_a_hidden_named_night_is_not_agreed_and_an_ended_one_is},
            {"a_change_of_a_named_night_marks_the_post", post_week_names_a_change_of_a_named_night_marks_the_post},
            {"a_named_night_without_a_seat_is_not_followed", post_week_names_a_named_night_without_a_seat_is_not_followed},
            {"why_names_the_first_night_that_is_off", post_week_names_why_names_the_first_night_that_is_off},
            {"without_a_book_nothing_is_named", post_week_names_without_a_book_nothing_is_named},
            {"a_post_of_an_event_agrees_to_nothing_here", post_week_names_a_post_of_an_event_agrees_to_nothing_here},
            {"a_removed_night_holds_even_when_it_was_over", post_week_names_a_removed_night_holds_even_when_it_was_over},
            {"a_night_out_of_the_past_holds_without_a_seat", post_week_names_a_night_out_of_the_past_holds_without_a_seat})
