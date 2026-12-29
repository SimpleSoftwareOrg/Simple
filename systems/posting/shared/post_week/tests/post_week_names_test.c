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

static bool post_week_names_seats_are(posting_book_seats seats, uint64_t first, uint64_t last) {
    for (uint32_t word = 1; word + 1u < POSTING_BOOK_SEAT_WORDS; word++) {
        if (seats.words[word] != 0) return false;
    }
    return seats.words[0] == first && seats.words[POSTING_BOOK_SEAT_WORDS - 1] == last;
}

static void post_week_names_a_named_night_outside_the_week_is_agreed(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    (void)post_week_names_put(5, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY);
    (void)post_week_names_put(6, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY + POST_WEEK_NAMES_HOUR);
    CHECK(test, post_week_names_seats_are(post_week_agreed(&source, &post_week_names_posts[0]), 0, 0));
    post_week_names_remember_slots(5, 0, 1);
    CHECK(test, post_week_names_seats_are(post_week_agreed(&source, &post_week_names_posts[0]), 32, 0));
}

static void post_week_names_a_named_night_inside_the_week_counts_once(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    posting_book_seats without_name;
    posting_book_seats with_name;
    post_week_names_open();
    (void)post_week_names_put(3, POST_WEEK_NAMES_MONDAY + POST_WEEK_NAMES_DAY);
    without_name = post_week_agreed(&source, &post_week_names_posts[0]);
    post_week_names_remember_slots(3, 0, 1);
    with_name = post_week_agreed(&source, &post_week_names_posts[0]);
    CHECK(test, post_week_names_seats_are(without_name, 8, 0));
    CHECK(test, post_week_names_seats_are(with_name, 8, 0));
}

static void post_week_names_neither_a_hidden_named_night_nor_an_ended_one_is_agreed(ctest_t *test) {
    const post_week_source source = post_week_names_source();
    post_week_names_open();
    post_week_names_put(4, POST_WEEK_NAMES_MONDAY + 14 * POST_WEEK_NAMES_DAY)->status = POST_WEEK_NAMES_HIDDEN;
    (void)post_week_names_put(5, POST_WEEK_NAMES_MONDAY - 10 * POST_WEEK_NAMES_DAY);
    post_week_names_remember_slots(4, 5, 2);
    CHECK(test, post_week_names_seats_are(post_week_agreed(&source, &post_week_names_posts[0]), 0, 0));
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
    CHECK(test, post_week_names_seats_are(post_week_agreed(&source, &post_week_names_posts[0]), 0, 0));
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
    CHECK(test, post_week_names_seats_are(post_week_agreed(&source, &post_week_names_posts[0]), 0, 0));
}

static post_week_seen post_week_names_sight(int64_t end_utc, uint8_t status) {
    return post_week_told(end_utc - POST_WEEK_NAMES_HOUR, end_utc, status);
}

static bool post_week_names_is_marked(void) {
    return (post_week_names_posts[0].setup.marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
}

static post_week_night post_week_names_night(uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES], uint32_t number, int64_t old_end_utc) {
    post_week_names_open();
    post_week_names_posts[0].has_approval = 1u;
    post_week_names_remember_number(9u, old_end_utc);
    post_week_names_make_event_id(event_id, number);
    return (post_week_night){.posts = post_week_names_posts, .names = &post_week_names_book, .events = post_week_names_events,
                             .event_id = event_id, .now_utc = POST_WEEK_NAMES_MONDAY,
                             .was_over = old_end_utc < POST_WEEK_NAMES_MONDAY ? 1u : 0u};
}

static bool post_week_names_holds(int64_t old_end_utc, int64_t new_end_utc, uint8_t was, uint8_t now) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    const post_week_night night = post_week_names_night(event_id, 9u, old_end_utc);
    const post_week_seen after = post_week_names_sight(new_end_utc, now);
    if (was != 0) post_week_names_put(8u, old_end_utc - 2 * POST_WEEK_NAMES_HOUR)->status = was;
    post_week_note_night(&night, now != 0 ? &after : NULL);
    return post_week_names_is_marked();
}

enum {
    POST_WEEK_NAMES_PAST = POST_WEEK_NAMES_MONDAY - POST_WEEK_NAMES_DAY,
    POST_WEEK_NAMES_AHEAD = POST_WEEK_NAMES_MONDAY + 20 * POST_WEEK_NAMES_DAY,
    POST_WEEK_NAMES_NO_SEAT = 0,
    POST_WEEK_NAMES_GONE = 0,
    POST_WEEK_NAMES_SHOWN = 1,
    POST_WEEK_NAMES_COMPLETED = 2
};

static void post_week_names_a_named_night_holds_with_and_without_a_seat(ctest_t *test) {
    static const uint8_t seats[] = {POST_WEEK_NAMES_NO_SEAT, POST_WEEK_NAMES_SHOWN};
    static const int64_t ends[] = {POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_AHEAD};
    for (uint32_t seat = 0; seat < 2u; seat++) {
        for (uint32_t when = 0; when < 2u; when++) {
            CHECK(test, post_week_names_holds(ends[when], ends[when], seats[seat], POST_WEEK_NAMES_GONE));
            CHECK(test, post_week_names_holds(ends[when], ends[when], seats[seat], POST_WEEK_NAMES_HIDDEN));
            CHECK(test, post_week_names_holds(ends[when], ends[when], seats[seat], POST_WEEK_NAMES_CANCELLED));
            CHECK(test, post_week_names_holds(ends[when], POST_WEEK_NAMES_AHEAD + 1, seats[seat], POST_WEEK_NAMES_SHOWN));
            CHECK(test, !post_week_names_holds(ends[when], ends[when], seats[seat], POST_WEEK_NAMES_COMPLETED));
        }
        CHECK(test, !post_week_names_holds(POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_PAST - 1, seats[seat], POST_WEEK_NAMES_SHOWN));
        CHECK(test, post_week_names_holds(POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_PAST, seats[seat], POST_WEEK_NAMES_SHOWN));
    }
}

static void post_week_names_what_was_off_already_holds_nothing(ctest_t *test) {
    CHECK(test, !post_week_names_holds(POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_HIDDEN, POST_WEEK_NAMES_HIDDEN));
    CHECK(test, !post_week_names_holds(POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_CANCELLED, POST_WEEK_NAMES_CANCELLED));
    CHECK(test, !post_week_names_holds(POST_NIGHTS_END_UNKNOWN, POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_NO_SEAT, POST_WEEK_NAMES_SHOWN));
}

static bool post_week_names_removed(uint32_t number, uint8_t has_approval, uint8_t is_live) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    const post_week_night night = post_week_names_night(event_id, number, POST_WEEK_NAMES_PAST);
    post_week_names_posts[0].has_approval = has_approval;
    post_week_names_posts[0].is_live = is_live;
    post_week_note_night(&night, NULL);
    return post_week_names_is_marked();
}

static void post_week_names_only_a_post_that_waits_and_names_it_is_held(ctest_t *test) {
    CHECK(test, post_week_names_removed(9u, 1u, 0));
    CHECK(test, !post_week_names_removed(8u, 1u, 0));
    CHECK(test, !post_week_names_removed(9u, 0, 0));
    CHECK(test, !post_week_names_removed(9u, 1u, 1u));
}

static uint8_t post_week_names_lost_after(uint8_t lost, int64_t old_end_utc, int64_t new_end_utc, uint8_t now) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    const post_week_night night = post_week_names_night(event_id, 77u, old_end_utc);
    const post_week_seen after = post_week_names_sight(new_end_utc, now);
    post_week_names_posts[0].names_lost = lost;
    post_week_note_night(&night, now != 0 ? &after : NULL);
    return post_week_names_posts[0].names_lost;
}

static void post_week_names_a_list_given_up_is_asked_for_after_a_change_of_the_past(ctest_t *test) {
    const uint8_t over = POSTING_BOOK_NAMES_OVER;
    const uint8_t unknown = POSTING_BOOK_NAMES_UNKNOWN;
    CHECK_EQ_U64(test, post_week_names_lost_after(over, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_SHOWN), unknown);
    CHECK(test, post_week_names_is_marked());
    CHECK_EQ_U64(test, post_week_names_lost_after(over, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_GONE), unknown);
    CHECK(test, post_week_names_is_marked());
    CHECK_EQ_U64(test, post_week_names_lost_after(over, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_SHOWN), over);
    CHECK_EQ_U64(test, post_week_names_lost_after(over, POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_GONE), over);
    CHECK(test, !post_week_names_is_marked());
    CHECK_EQ_U64(test, post_week_names_lost_after(POSTING_BOOK_NAMES_KEPT, POST_WEEK_NAMES_PAST, POST_WEEK_NAMES_AHEAD, POST_WEEK_NAMES_SHOWN),
                 POSTING_BOOK_NAMES_KEPT);
    CHECK(test, !post_week_names_is_marked());
}

static void post_week_names_was_over_knows_the_past_and_the_removed(ctest_t *test) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    post_week_names_open();
    post_week_names_make_event_id(event_id, 9u);
    CHECK(test, !post_week_was_over(&post_week_names_times, event_id));
    post_week_names_know(9u, 1u, POST_WEEK_NAMES_AHEAD);
    CHECK(test, !post_week_was_over(&post_week_names_times, event_id));
    post_week_names_know(9u, 2u, POST_WEEK_NAMES_PAST);
    CHECK(test, post_week_was_over(&post_week_names_times, event_id));
    post_week_names_times_take(event_id, 3u, 0, POSTING_EVENT_REMOVED);
    CHECK(test, post_week_was_over(&post_week_names_times, event_id));
}

static void post_week_names_a_night_whose_row_was_given_away_was_over(ctest_t *test) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES];
    post_week_names_open();
    post_week_names_make_event_id(event_id, 9u);
    memcpy(post_week_names_times.gone[0].event_id, event_id, sizeof event_id);
    post_week_names_times.gone_count = 1u;
    CHECK(test, post_week_was_over(&post_week_names_times, event_id));
    post_week_names_make_event_id(event_id, 10u);
    CHECK(test, !post_week_was_over(&post_week_names_times, event_id));
}

static void post_week_names_the_use_follows_the_post(ctest_t *test) {
    static const struct { uint8_t state; uint8_t is_live; uint8_t use; } rows[] = {
        {POSTING_BOOK_POST_DRAFT, 0, POST_NIGHTS_DRAFT},       {POSTING_BOOK_POST_REJECTED, 0, POST_NIGHTS_STOPPED},
        {POSTING_BOOK_POST_REJECTED, 1u, POST_NIGHTS_ONLINE},  {POSTING_BOOK_POST_WITHDRAWN, 0, POST_NIGHTS_STOPPED},
        {POSTING_BOOK_POST_WITHDRAWN, 1u, POST_NIGHTS_STOPPED}, {POSTING_BOOK_POST_DRAFT, 1u, POST_NIGHTS_ONLINE}};
    post_week_names_open();
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        post_week_names_posts[0].state = rows[index].state;
        post_week_names_posts[0].is_live = rows[index].is_live;
        CHECK_EQ_U64(test, post_week_use_of(&post_week_names_posts[0]), rows[index].use);
    }
}

CTEST_SUITE("post_week_names",
            {"a_night_whose_row_was_given_away_was_over", post_week_names_a_night_whose_row_was_given_away_was_over},
            {"the_use_follows_the_post", post_week_names_the_use_follows_the_post},
            {"a_named_night_outside_the_week_is_agreed", post_week_names_a_named_night_outside_the_week_is_agreed},
            {"a_named_night_inside_the_week_counts_once", post_week_names_a_named_night_inside_the_week_counts_once},
            {"neither_a_hidden_named_night_nor_an_ended_one_is_agreed",
             post_week_names_neither_a_hidden_named_night_nor_an_ended_one_is_agreed},
            {"a_change_of_a_named_night_marks_the_post", post_week_names_a_change_of_a_named_night_marks_the_post},
            {"a_named_night_without_a_seat_is_not_followed", post_week_names_a_named_night_without_a_seat_is_not_followed},
            {"why_names_the_first_night_that_is_off", post_week_names_why_names_the_first_night_that_is_off},
            {"without_a_book_nothing_is_named", post_week_names_without_a_book_nothing_is_named},
            {"a_post_of_an_event_agrees_to_nothing_here", post_week_names_a_post_of_an_event_agrees_to_nothing_here},
            {"a_named_night_holds_with_and_without_a_seat", post_week_names_a_named_night_holds_with_and_without_a_seat},
            {"what_was_off_already_holds_nothing", post_week_names_what_was_off_already_holds_nothing},
            {"only_a_post_that_waits_and_names_it_is_held", post_week_names_only_a_post_that_waits_and_names_it_is_held},
            {"a_list_given_up_is_asked_for_after_a_change_of_the_past",
             post_week_names_a_list_given_up_is_asked_for_after_a_change_of_the_past},
            {"was_over_knows_the_past_and_the_removed", post_week_names_was_over_knows_the_past_and_the_removed})
