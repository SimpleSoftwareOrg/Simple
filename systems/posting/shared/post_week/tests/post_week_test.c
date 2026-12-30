#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { WEEK_MONDAY = 1800230400, WEEK_DAY = 86400, WEEK_HOUR = 3600, WEEK_CANCELLED = 3 };

static posting_event_book_event week_events[POSTING_EVENT_BOOK_ROWS];
static posting_event_book_event week_kept;
static posting_event_times week_times;
static posting_book_post week_posts[POSTING_BOOK_POSTS];

static post_week_source week_source(void) {
    return (post_week_source){.events = week_events, .times = &week_times};
}

static void week_open(void) {
    memset(week_events, 0, sizeof week_events);
    memset(&week_times, 0, sizeof week_times);
    memset(week_posts, 0, sizeof week_posts);
    posting_event_times_tick(&week_times, INT64_C(1000000) * WEEK_MONDAY);
    week_posts[0].used = 1u;
    week_posts[0].event_start_utc = WEEK_MONDAY + 9 * WEEK_HOUR;
    posting_approval_mark_no_event(week_posts[0].event_id);
}

static posting_event_book_event *week_put(uint32_t slot, int64_t start_utc) {
    posting_event_book_event *event = &week_events[slot];
    *event = (posting_event_book_event){.start_utc = start_utc, .end_utc = start_utc + 2 * WEEK_HOUR, .used = 1u, .has_core = 1u,
                                        .has_name = 1u, .name_len = 4u, .status = 1u, .brand = 1u, .name = "Jazz"};
    memcpy(event->event_id, &(uint32_t){slot + 1u}, sizeof slot);
    return event;
}

static post_week_change week_before(uint32_t slot) {
    return (post_week_change){.posts = week_posts, .before = post_week_look(&week_events[slot]), .now_utc = WEEK_MONDAY, .slot = slot};
}

static void week_agree(void) {
    const post_week_source source = week_source();
    week_posts[0].week_events = post_week_agreed(&source, &week_posts[0]);
    week_posts[0].setup.marks = 0;
}

static bool week_seats_are(posting_book_seats seats, uint64_t first, uint64_t last) {
    for (uint32_t word = 1; word + 1u < POSTING_BOOK_SEAT_WORDS; word++) {
        if (seats.words[word] != 0) return false;
    }
    return seats.words[0] == first && seats.words[POSTING_BOOK_SEAT_WORDS - 1] == last;
}

static void t_a_yes_covers_the_public_events_of_seven_days(ctest_t *test) {
    const post_week_source source = week_source();
    week_open();
    (void)week_put(0, WEEK_MONDAY + 1);
    (void)week_put(5, WEEK_MONDAY + 7 * WEEK_DAY - 1);
    (void)week_put(6, WEEK_MONDAY + 7 * WEEK_DAY);
    (void)week_put(7, WEEK_MONDAY - 1);
    (void)week_put(8, WEEK_MONDAY - 3 * WEEK_HOUR);
    week_put(9, WEEK_MONDAY + WEEK_DAY)->status = 4u;
    week_put(POSTING_EVENT_BOOK_ROWS - 1, WEEK_MONDAY + WEEK_DAY)->status = WEEK_CANCELLED;
    CHECK(test, week_seats_are(post_week_agreed(&source, &week_posts[0]), 33, UINT64_C(1) << 63));
    memset(week_posts[0].event_id, 7, sizeof week_posts[0].event_id);
    CHECK(test, week_seats_are(post_week_agreed(&source, &week_posts[0]), 0, 0));
    CHECK(test, post_week_is_followed(&source, &week_posts[0]));
}

typedef enum week_act { WEEK_LATER = 0, WEEK_LONGER, WEEK_NAMED, WEEK_OFF, WEEK_HIDDEN, WEEK_SAME, WEEK_DONE } week_act;

static void week_do(posting_event_book_event *event, week_act act) {
    if (act == WEEK_LATER) event->start_utc += 60;
    if (act == WEEK_LONGER) event->end_utc += 60;
    if (act == WEEK_NAMED) event->name[3] = 'x';
    if (act == WEEK_OFF) event->status = WEEK_CANCELLED;
    if (act == WEEK_HIDDEN) event->status = 4u;
    if (act == WEEK_DONE) event->status = 2u;
}

static void t_a_change_of_an_agreed_event_marks_the_post_for_good(ctest_t *test) {
    static const uint8_t HELD[] = {POSTING_ROUTE_WEEK_CHANGED, POSTING_ROUTE_WEEK_CHANGED, POSTING_ROUTE_WEEK_CHANGED,
                                   POSTING_ROUTE_WEEK_CHANGED, POSTING_ROUTE_WEEK_CHANGED, 0u, 0u};
    for (uint32_t act = WEEK_LATER; act <= WEEK_DONE; act++) {
        post_week_change change;
        week_open();
        week_kept = *week_put(3, WEEK_MONDAY + WEEK_DAY);
        week_agree();
        change = week_before(3);
        week_do(&week_events[3], (week_act)act);
        post_week_changed(&change, &week_events[3]);
        CHECK_EQ_U64(test, week_posts[0].setup.marks, HELD[act]);
        change = week_before(3);
        week_events[3] = week_kept;
        post_week_changed(&change, &week_events[3]);
        CHECK_EQ_U64(test, week_posts[0].setup.marks, HELD[act]);
    }
}

static void t_an_event_that_came_after_the_yes_holds_nothing(ctest_t *test) {
    post_week_change change;
    week_open();
    week_agree();
    (void)week_put(3, WEEK_MONDAY + WEEK_DAY);
    change = week_before(3);
    week_do(&week_events[3], WEEK_LATER);
    post_week_changed(&change, &week_events[3]);
    post_week_gone(&change);
    CHECK_EQ_U64(test, week_posts[0].setup.marks, 0);
}

static void t_a_removed_event_holds_and_its_seat_is_free_again(ctest_t *test) {
    post_week_change change;
    week_open();
    (void)week_put(3, WEEK_MONDAY + WEEK_DAY);
    week_agree();
    change = week_before(3);
    post_week_gone(&change);
    CHECK_EQ_U64(test, week_posts[0].setup.marks, POSTING_ROUTE_WEEK_CHANGED);
    CHECK(test, week_seats_are(week_posts[0].week_events, 0, 0));
}

static void t_an_event_that_is_over_holds_nothing_any_more(ctest_t *test) {
    post_week_change change;
    week_open();
    (void)week_put(3, WEEK_MONDAY + WEEK_DAY);
    week_agree();
    change = week_before(3);
    change.now_utc = WEEK_MONDAY + 2 * WEEK_DAY;
    week_do(&week_events[3], WEEK_NAMED);
    post_week_changed(&change, &week_events[3]);
    CHECK_EQ_U64(test, week_posts[0].setup.marks, 0);
    post_week_gone(&change);
    CHECK_EQ_U64(test, week_posts[0].setup.marks, 0);
    CHECK(test, week_seats_are(week_posts[0].week_events, 0, 0));
}

static void week_know(uint32_t number, int64_t end_utc) {
    uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES] = {0};
    const posting_event_fact fact = {.event_id = event_id, .source_seq = number, .time_us = INT64_C(1000000) * WEEK_MONDAY,
                                     .end_utc = end_utc, .kind = POSTING_EVENT_CORE};
    memcpy(event_id, &number, sizeof number);
    (void)posting_event_times_take(&week_times, &fact);
}

static void t_a_week_with_an_event_without_a_seat_is_not_followed(ctest_t *test) {
    const post_week_source source = week_source();
    week_open();
    week_know(1, WEEK_MONDAY + WEEK_DAY);
    CHECK(test, !post_week_is_followed(&source, &week_posts[0]));
    week_put(0, 0)->has_core = 0;
    CHECK(test, !post_week_is_followed(&source, &week_posts[0]));
    (void)week_put(0, WEEK_MONDAY + WEEK_DAY);
    CHECK(test, post_week_is_followed(&source, &week_posts[0]));
    week_know(2, WEEK_MONDAY + 14 * WEEK_DAY);
    CHECK(test, post_week_is_followed(&source, &week_posts[0]));
    week_know(3, WEEK_MONDAY + 14 * WEEK_DAY - 1);
    CHECK(test, !post_week_is_followed(&source, &week_posts[0]));
    week_posts[0].event_start_utc += 14 * WEEK_DAY;
    CHECK(test, !post_week_is_followed(&source, &week_posts[0]));
    week_posts[0].event_start_utc += WEEK_DAY;
    CHECK(test, post_week_is_followed(&source, &week_posts[0]));
    week_times.refused = 1u;
    CHECK(test, !post_week_is_followed(&source, &week_posts[0]));
}

CTEST_SUITE("post_week",
            {"a_yes_covers_the_public_events_of_seven_days", t_a_yes_covers_the_public_events_of_seven_days},
            {"a_change_of_an_agreed_event_marks_the_post_for_good", t_a_change_of_an_agreed_event_marks_the_post_for_good},
            {"an_event_that_came_after_the_yes_holds_nothing", t_an_event_that_came_after_the_yes_holds_nothing},
            {"a_removed_event_holds_and_its_seat_is_free_again", t_a_removed_event_holds_and_its_seat_is_free_again},
            {"an_event_that_is_over_holds_nothing_any_more", t_an_event_that_is_over_holds_nothing_any_more},
            {"a_week_with_an_event_without_a_seat_is_not_followed", t_a_week_with_an_event_without_a_seat_is_not_followed})
