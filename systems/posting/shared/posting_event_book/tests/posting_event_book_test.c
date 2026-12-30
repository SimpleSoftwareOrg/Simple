#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_event_book/posting_event_book.h"

enum {
    EVENTS_NOW_S = 1800000000,
    EVENTS_HOUR_S = 3600,
    EVENTS_NEXT = POSTING_EVENT_BOOK_ROWS,
    EVENTS_AFTER = EVENTS_NEXT + 1,
    EVENTS_UNKNOWN = EVENTS_NEXT + 2
};

static posting_event_book_event events_rows[POSTING_EVENT_BOOK_ROWS];
static posting_event_times events_times;
static posting_book_post events_posts[POSTING_BOOK_POSTS];
static posting_book_post events_post;
static uint32_t events_dropped;
static uint8_t events_id[POSTING_EVENT_BOOK_ID_BYTES];

static const uint8_t *events_id_of(uint32_t number) {
    memset(events_id, 0, sizeof events_id);
    memcpy(events_id, &number, sizeof number);
    events_id[15] = 1;
    return events_id;
}

static void events_clear(void) {
    memset(events_rows, 0, sizeof events_rows);
    memset(&events_times, 0, sizeof events_times);
    memset(events_posts, 0, sizeof events_posts);
    events_dropped = 0;
    posting_event_times_tick(&events_times, INT64_C(1000000) * EVENTS_NOW_S);
}

static uint32_t events_put(uint32_t number, posting_event_fact_kind kind, int64_t end_utc) {
    posting_event_book_seats seats = {.events = events_rows, .times = &events_times, .posts = events_posts, .dropped = &events_dropped};
    posting_event_fact fact = {.event_id = events_id_of(number), .source_seq = number + 1u, .time_us = INT64_C(1000000) * EVENTS_NOW_S,
                               .end_utc = end_utc, .kind = kind};
    uint32_t slot = posting_event_times_take(&events_times, &fact) ? posting_event_book_place(&seats, &fact) : UINT32_MAX;
    if (slot >= POSTING_EVENT_BOOK_ROWS) return slot;
    posting_event_book_open(&events_rows[slot], fact.event_id, number + 1u);
    if (kind == POSTING_EVENT_CORE) events_rows[slot].has_core = 1;
    if (kind == POSTING_EVENT_CORE) events_rows[slot].end_utc = end_utc;
    return slot;
}

static void t_events_a_known_event_keeps_its_row(ctest_t *test) {
    events_clear();
    CHECK_EQ_U64(test, events_put(1, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 0);
    CHECK_EQ_U64(test, events_put(2, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 1);
    CHECK_EQ_U64(test, events_put(1, POSTING_EVENT_NAME, 0), 0);
    CHECK_EQ_U64(test, events_rows[0].has_core, 1);
    CHECK_EQ_U64(test, posting_event_book_count(events_rows), 2);
    CHECK_EQ_U64(test, posting_event_book_find(events_rows, events_id_of(2)), 1);
    CHECK(test, posting_event_book_find(events_rows, events_id_of(3)) >= POSTING_EVENT_BOOK_ROWS);
}

static void t_events_a_full_table_gives_up_the_ended_one_and_counts_a_refusal(ctest_t *test) {
    events_clear();
    for (uint32_t number = 0; number < POSTING_EVENT_BOOK_ROWS; number++) {
        int64_t end_utc = number == 7u ? EVENTS_NOW_S - EVENTS_HOUR_S : EVENTS_NOW_S + EVENTS_HOUR_S;
        CHECK_EQ_U64(test, events_put(number, POSTING_EVENT_CORE, end_utc), number);
        memcpy(events_posts[number].event_id, events_id_of(number), POSTING_EVENT_BOOK_ID_BYTES);
        events_posts[number].used = number != 7u ? 1u : 0u;
    }
    CHECK_EQ_U64(test, events_put(EVENTS_NEXT, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 7);
    CHECK_EQ_U64(test, events_dropped, 0);
    CHECK_EQ_U64(test, posting_event_book_count(events_rows), POSTING_EVENT_BOOK_ROWS);
    memcpy(events_posts[7].event_id, events_id_of(EVENTS_NEXT), POSTING_EVENT_BOOK_ID_BYTES);
    events_posts[7].used = 1;
    CHECK(test, events_put(EVENTS_AFTER, POSTING_EVENT_NAME, 0) >= POSTING_EVENT_BOOK_ROWS);
    CHECK_EQ_U64(test, events_dropped, 1);
}

static void t_events_a_row_of_another_event_is_cleared(ctest_t *test) {
    events_clear();
    events_rows[0].name_len = 3;
    posting_event_book_open(&events_rows[0], events_id_of(4), 9);
    CHECK_EQ_U64(test, events_rows[0].name_len, 0);
    CHECK(test, events_rows[0].used == 1 && events_rows[0].order == 9);
    events_rows[0].name_len = 3;
    posting_event_book_open(&events_rows[0], events_id_of(4), 10);
    CHECK(test, events_rows[0].name_len == 3 && events_rows[0].order == 10);
    posting_event_book_open(&events_rows[0], events_id_of(5), 11);
    CHECK_EQ_U64(test, events_rows[0].name_len, 0);
    events_rows[0].name_len = 3;
    events_rows[0].used = 0;
    posting_event_book_open(&events_rows[0], events_id_of(5), 12);
    CHECK_EQ_U64(test, events_rows[0].name_len, 0);
}

static void events_fill_row(posting_event_book_event *event) {
    static const posting_event_ticket ticket = {.price = 1500, .en_len = 4, .name_en = "Door"};
    static const posting_pictures_image image = {.order = 1, .var_len = 6, .variant = "poster"};
    posting_event_book_rows tickets = {.rows = &ticket, .count = 1, .cut = 1};
    posting_event_book_rows images = {.rows = &image, .count = 1, .cut = 1};
    posting_event_texts_head head = {.bytes = {1, 1, 1, 1, 1, 1, 1}, .cut_fields = 2};
    posting_event_book_put_texts(event, &head, (const unsigned char *)"abcdefg");
    event->has_content = 1;
    posting_event_book_put_tickets(event, &tickets);
    posting_event_book_put_images(event, &images);
}

static void t_events_each_fact_has_its_place(ctest_t *test) {
    posting_event_texts_head head = {.event_id = {1}, .bytes = {POSTING_EVENT_BOOK_DJS_MAX}};
    posting_event_book_event *event = &events_rows[0];
    events_clear();
    events_fill_row(event);
    CHECK_EQ_U64(test, event->djs[0], 'a');
    CHECK_EQ_U64(test, event->description_en[0], 'b');
    CHECK_EQ_U64(test, event->description_bg[0], 'c');
    CHECK_EQ_U64(test, event->short_description_en[0], 'd');
    CHECK_EQ_U64(test, event->short_description_bg[0], 'e');
    CHECK_EQ_U64(test, event->dress_code[0], 'f');
    CHECK_EQ_U64(test, event->dress_code_bg[0], 'g');
    CHECK_EQ_U64(test, event->cut_fields, 2);
    CHECK_EQ_I64(test, event->tickets[0].price, 1500);
    CHECK_EQ_U64(test, event->tickets_count, 1);
    CHECK_EQ_U64(test, event->tickets_cut, 1);
    CHECK_EQ_U64(test, event->has_tickets, 1);
    CHECK_EQ_U64(test, event->images[0].var_len, 6);
    CHECK_EQ_U64(test, event->images_count, 1);
    CHECK_EQ_U64(test, event->images_cut, 1);
    CHECK_EQ_U64(test, event->has_images, 1);
    CHECK(test, posting_event_book_texts_fit(event, &head, POSTING_EVENT_BOOK_DJS_MAX));
    head.bytes[0] = POSTING_EVENT_BOOK_DJS_MAX + 1;
    CHECK(test, !posting_event_book_texts_fit(event, &head, POSTING_EVENT_BOOK_DJS_MAX + 1));
}

static void t_events_a_removal_keeps_only_what_is_newer(ctest_t *test) {
    posting_event_fact removed = {.event_id = events_id_of(1), .source_seq = 50, .time_us = INT64_C(1000000) * EVENTS_NOW_S,
                                  .kind = POSTING_EVENT_REMOVED};
    posting_event_fact newer = {.event_id = events_id, .source_seq = 60, .time_us = INT64_C(1000000) * EVENTS_NOW_S,
                                .kind = POSTING_EVENT_TICKETS};
    events_clear();
    CHECK_EQ_U64(test, events_put(1, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 0);
    events_fill_row(&events_rows[0]);
    posting_event_book_forget(&events_rows[0], &events_times);
    CHECK_EQ_U64(test, events_rows[0].has_core, 1);
    CHECK_EQ_U64(test, events_rows[0].has_content, 0);
    events_fill_row(&events_rows[0]);
    CHECK(test, posting_event_times_take(&events_times, &newer));
    CHECK(test, posting_event_times_take(&events_times, &removed));
    posting_event_book_forget(&events_rows[0], &events_times);
    CHECK_EQ_U64(test, events_rows[0].used, 1);
    CHECK_EQ_U64(test, events_rows[0].has_core, 0);
    CHECK_EQ_U64(test, events_rows[0].has_tickets, 1);
    CHECK_EQ_U64(test, events_rows[0].has_content, 0);
    CHECK_EQ_U64(test, events_rows[0].djs[0], 0);
    CHECK_EQ_U64(test, events_rows[0].has_images, 0);
    removed.source_seq = 70;
    CHECK(test, posting_event_times_take(&events_times, &removed));
    posting_event_book_forget(&events_rows[0], &events_times);
    CHECK_EQ_U64(test, events_rows[0].used, 0);
}

static void t_events_an_ended_event_takes_no_free_row_for_a_late_word(ctest_t *test) {
    posting_event_book_seats seats = {.events = events_rows, .times = &events_times, .posts = events_posts, .dropped = &events_dropped};
    posting_event_fact late = {.event_id = events_id, .time_us = INT64_C(1000000) * (EVENTS_NOW_S - 60), .kind = POSTING_EVENT_NAME};
    events_clear();
    CHECK_EQ_U64(test, events_put(1, POSTING_EVENT_CORE, EVENTS_NOW_S - EVENTS_HOUR_S), 0);
    memset(events_rows, 0, sizeof events_rows);
    CHECK(test, posting_event_book_place(&seats, &late) >= POSTING_EVENT_BOOK_ROWS);
    CHECK_EQ_U64(test, events_dropped, 0);
    late.time_us = INT64_C(1000000) * EVENTS_NOW_S;
    CHECK(test, posting_event_book_place(&seats, &late) >= POSTING_EVENT_BOOK_ROWS);
    CHECK_EQ_U64(test, events_dropped, 1);
}

static void t_events_an_ended_event_with_a_post_goes_after_one_without(ctest_t *test) {
    events_clear();
    for (uint32_t number = 0; number < POSTING_EVENT_BOOK_ROWS; number++) {
        int64_t age_s = number == 3u ? 2 * EVENTS_HOUR_S : EVENTS_HOUR_S;
        CHECK_EQ_U64(test, events_put(number, POSTING_EVENT_CORE, number == 3u || number == 7u ? EVENTS_NOW_S - age_s : EVENTS_NOW_S + age_s), number);
    }
    memcpy(events_posts[0].event_id, events_id_of(3), POSTING_EVENT_BOOK_ID_BYTES);
    events_posts[0].used = 1;
    CHECK_EQ_U64(test, events_put(EVENTS_NEXT, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 7);
    CHECK_EQ_U64(test, events_put(EVENTS_AFTER, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S), 3);
}

static uint32_t events_given_up_with_a_post(uint32_t named, uint8_t used) {
    events_clear();
    for (uint32_t number = 0; number < POSTING_EVENT_BOOK_ROWS; number++) {
        int64_t age_s = number == 3u ? 2 * EVENTS_HOUR_S : EVENTS_HOUR_S;
        events_put(number, POSTING_EVENT_CORE, number == 3u || number == 7u ? EVENTS_NOW_S - age_s : EVENTS_NOW_S + age_s);
    }
    memcpy(events_posts[POSTING_BOOK_POSTS - 1].event_id, events_id_of(named), POSTING_EVENT_BOOK_ID_BYTES);
    events_posts[POSTING_BOOK_POSTS - 1].used = used;
    return events_put(EVENTS_NEXT, POSTING_EVENT_CORE, EVENTS_NOW_S + EVENTS_HOUR_S);
}

static void t_events_only_a_post_in_the_table_holds_its_event(ctest_t *test) {
    CHECK_EQ_U64(test, events_given_up_with_a_post(3, 1), 7);
    CHECK_EQ_U64(test, events_given_up_with_a_post(3, 0), 3);
    CHECK_EQ_U64(test, events_given_up_with_a_post(EVENTS_UNKNOWN, 1), 3);
}

static void t_events_a_post_without_an_event_needs_no_route(ctest_t *test) {
    posting_route_subject subject;
    events_clear();
    events_post = (posting_book_post){.channel = 2, .brand = 1, .kind = 3, .lang = {'b', 'g'}};
    posting_approval_mark_no_event(events_post.event_id);
    subject = posting_event_book_subject(events_rows, &events_post);
    CHECK_EQ_U64(test, subject.needs_route, 0);
    CHECK_EQ_U64(test, subject.brand, 1);
    CHECK_EQ_U64(test, subject.kind, 3);
    CHECK_EQ_U64(test, subject.is_named, 1);
    CHECK(test, posting_event_book_has_event_of(events_rows, &events_post));
}

static void t_events_a_route_is_chosen_by_the_event_as_it_is_now(ctest_t *test) {
    posting_route_subject subject;
    events_clear();
    events_post = (posting_book_post){.channel = 2, .brand = 1, .kind = 3, .lang = {'b', 'g'}};
    CHECK_EQ_U64(test, events_put(1, POSTING_EVENT_NAME, 0), 0);
    memcpy(events_post.event_id, events_id_of(1), sizeof events_post.event_id);
    CHECK(test, !posting_event_book_has_event_of(events_rows, &events_post));
    subject = posting_event_book_subject(events_rows, &events_post);
    CHECK_EQ_U64(test, subject.needs_route, 1);
    CHECK_EQ_U64(test, subject.brand, 1);
    CHECK_EQ_U64(test, subject.is_named, 1);
    events_rows[0].has_core = 1;
    events_rows[0].brand = 2;
    events_rows[0].extra_brands = 4;
    events_rows[0].kind = 5;
    subject = posting_event_book_subject(events_rows, &events_post);
    CHECK(test, posting_event_book_has_event_of(events_rows, &events_post));
    CHECK_EQ_U64(test, subject.brand, 2);
    CHECK_EQ_U64(test, subject.extra_brands, 4);
    CHECK_EQ_U64(test, subject.kind, 5);
    CHECK_EQ_U64(test, subject.is_named, 0);
    CHECK_EQ_U64(test, subject.channel, 2);
    CHECK_EQ_U64(test, subject.lang[0], 'b');
    CHECK_EQ_U64(test, subject.lang[1], 'g');
}

CTEST_SUITE("posting_event_book",
            {"a_known_event_keeps_its_row", t_events_a_known_event_keeps_its_row},
            {"an_ended_event_takes_no_free_row_for_a_late_word", t_events_an_ended_event_takes_no_free_row_for_a_late_word},
            {"an_ended_event_with_a_post_goes_after_one_without", t_events_an_ended_event_with_a_post_goes_after_one_without},
            {"only_a_post_in_the_table_holds_its_event", t_events_only_a_post_in_the_table_holds_its_event},
            {"a_full_table_gives_up_the_ended_one_and_counts_a_refusal", t_events_a_full_table_gives_up_the_ended_one_and_counts_a_refusal},
            {"a_row_of_another_event_is_cleared", t_events_a_row_of_another_event_is_cleared},
            {"each_fact_has_its_place", t_events_each_fact_has_its_place},
            {"a_removal_keeps_only_what_is_newer", t_events_a_removal_keeps_only_what_is_newer},
            {"a_post_without_an_event_needs_no_route", t_events_a_post_without_an_event_needs_no_route},
            {"a_route_is_chosen_by_the_event_as_it_is_now", t_events_a_route_is_chosen_by_the_event_as_it_is_now})
