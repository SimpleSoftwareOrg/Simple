#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

enum { START = KEEP_BENCH_T0, MACHINE = KEEP_BENCH_MACHINE, NEWS = KEEP_BENCH_NEWS, ROWS = NOTICE_BOOK_ROWS };

static notice_book book;

static void write_row(uint32_t place, uint16_t kind, uint32_t changed_s, uint32_t closed_s) {
    notice_row *row = &book.rows[place];
    memset(row, 0, sizeof *row);
    row->kept = (notice_kept){.number = place + 1u, .since_s = START, .change = 1, .step = NOTICE_STEP_LEAD,
                              .level = kind == NEWS ? NOTICE_NEWS : NOTICE_FOR_YOU,
                              .raise = {.kind = kind, .source = 1, .source_system = 1, .title_bytes = 1}};
    memcpy(row->kept.raise.subject, &place, sizeof place);
    row->changed_s = changed_s;
    row->closed_s = closed_s;
    row->how = closed_s == 0 ? 0 : NOTICE_HOW_ANSWERED;
    book.texts[place][0] = 'x';
    book.last_number = ROWS;
}

static void fill_book(uint16_t kind, uint32_t waiting, uint32_t changed_s) {
    memset(&book, 0, sizeof book);
    for (uint32_t place = 0; place < ROWS; place++) write_row(place, place < waiting ? MACHINE : kind, changed_s, 0);
}

static bool set_book(void) {
    return keep_bench_open(false) && evtest_kit_preset(keep_bench_kit(), "notice.book", &book, sizeof book) == EVTEST_OK;
}

static uint32_t closed_rows_at(uint32_t at_s) {
    if (!keep_bench_open(true) || !keep_bench_raise(MACHINE, 1, 1, START) || !keep_bench_over(MACHINE, 1, 2, START)) return UINT32_MAX;
    if (!keep_bench_raise(MACHINE, 2, 3, at_s)) return UINT32_MAX;
    return keep_bench_rows() - keep_bench_open_rows();
}

static void t_a_closed_entry_leaves_after_exactly_two_days(ctest_t *test) {
    CHECK_EQ_U64(test, closed_rows_at(START + NOTICE_KEEP_CLOSED_S - 1), 1);
    CHECK_EQ_U64(test, closed_rows_at(START + NOTICE_KEEP_CLOSED_S), 0);
    CHECK_EQ_U64(test, closed_rows_at(START - KEEP_BENCH_DAY), 1);
}

static void t_an_entry_that_leaves_takes_its_texts_along(ctest_t *test) {
    static const notice_row empty_row;
    static const unsigned char empty_text[NOTICE_TAIL_MOST];
    const notice_book *left = &keep_bench_state()->book;
    notice_keep_say say = keep_bench_says(MACHINE, 2, 4);
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(MACHINE, 1, 1, START));
    CHECK(test, keep_bench_raise(MACHINE, 2, 2, START));
    CHECK(test, keep_bench_over(MACHINE, 1, 3, START));
    say.words = "Short.";
    CHECK(test, keep_bench_send(&say, START + NOTICE_KEEP_CLOSED_S));
    CHECK(test, memcmp(&left->rows[0], &empty_row, sizeof empty_row) == 0);
    CHECK(test, memcmp(left->texts[0], empty_text, sizeof empty_text) == 0);
    CHECK(test, memcmp(left->texts[1] + strlen(say.title) + strlen(say.words), empty_text, 64) == 0);
}

static void t_the_oldest_closed_entry_leaves_first_when_room_is_needed(ctest_t *test) {
    notice_closed closed;
    fill_book(NEWS, 1000, START);
    write_row(300, MACHINE, START, START + 50);
    write_row(20, MACHINE, START, START + 60);
    write_row(700, MACHINE, START, START + 50);
    CHECK(test, set_book());
    CHECK(test, keep_bench_raise(KEEP_BENCH_ACT, 5000, 9, START + 100));
    CHECK(test, !keep_bench_heard(KEEP_BENCH_CLOSED, 0, &closed, sizeof closed));
    CHECK_EQ_U64(test, keep_bench_state()->book.rows[300].kept.number, ROWS + 1);
    CHECK_EQ_U64(test, keep_bench_state()->book.rows[20].kept.number, 21);
    CHECK_EQ_U64(test, keep_bench_state()->book.rows[700].kept.number, 701);
    CHECK_EQ_U64(test, keep_bench_rows(), ROWS);
}

static bool list_of_news(uint32_t at_s) {
    fill_book(NEWS, 1000, START + 1);
    write_row(1005, NEWS, START, 0);
    write_row(1010, NEWS, START - 5, 0);
    return set_book() && keep_bench_raise(KEEP_BENCH_ACT, 5000, 9, at_s) && keep_bench_replays();
}

static void t_news_of_seven_days_leave_when_nothing_closed_is_left(ctest_t *test) {
    notice_closed closed;
    CHECK(test, list_of_news(START + NOTICE_KEEP_NEWS_S - 1));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK(test, list_of_news(START + NOTICE_KEEP_NEWS_S));
    CHECK_EQ_U64(test, keep_bench_refused(), 0);
    CHECK(test, keep_bench_is_open(KEEP_BENCH_ACT, 5000));
    CHECK(test, keep_bench_heard(KEEP_BENCH_CLOSED, 0, &closed, sizeof closed));
    CHECK_EQ_U64(test, closed.number, 1011);
    CHECK_EQ_U64(test, closed.how, NOTICE_HOW_OLD);
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
}

static void t_old_news_stay_while_there_is_room(ctest_t *test) {
    CHECK(test, keep_bench_open(true));
    CHECK(test, keep_bench_raise(NEWS, 1, 1, START));
    CHECK(test, keep_bench_raise(MACHINE, 1, 2, START + 30 * KEEP_BENCH_DAY));
    CHECK_EQ_U64(test, keep_bench_open_rows(), 2);
}

static void t_old_news_count_as_free_places(ctest_t *test) {
    fill_book(NEWS, 1007, START);
    CHECK(test, set_book());
    CHECK(test, keep_bench_raise(MACHINE, 5000, 9, START + NOTICE_KEEP_NEWS_S));
    CHECK_EQ_U64(test, keep_bench_refused(), 0);
    CHECK(test, keep_bench_raise(MACHINE, 5001, 10, START + NOTICE_KEEP_NEWS_S));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK_EQ_U64(test, keep_bench_count(KEEP_BENCH_CLOSED), 1);
    CHECK(test, keep_bench_is_open(KEEP_BENCH_FULL, 0));
}

static void t_old_news_that_begin_to_wait_need_room(ctest_t *test) {
    notice_keep_say say = keep_bench_says(NEWS, 1020, 9);
    fill_book(NEWS, 1023, START);
    write_row(1020, NEWS, START, 0);
    write_row(1023, MACHINE, START, 0);
    CHECK(test, set_book());
    say.raise.choices = 1;
    say.choices = "good\n";
    CHECK(test, keep_bench_send(&say, START + NOTICE_KEEP_NEWS_S));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK(test, keep_bench_is_open(KEEP_BENCH_FULL, 0));
}

static void t_when_no_number_is_left_nothing_new_enters(ctest_t *test) {
    memset(&book, 0, sizeof book);
    write_row(0, MACHINE, START, 0);
    book.last_number = UINT32_MAX - 1u;
    CHECK(test, set_book());
    CHECK(test, keep_bench_raise(MACHINE, 5, 9, START));
    CHECK_EQ_U64(test, keep_bench_row(MACHINE, 5)->kept.number, UINT32_MAX);
    CHECK(test, keep_bench_raise(MACHINE, 6, 10, START));
    CHECK_EQ_U64(test, keep_bench_refused(), NOTICE_REASON_FULL);
    CHECK_EQ_U64(test, keep_bench_open_rows(), 2);
}

CTEST_SUITE("notice_keep_places", {"a_closed_entry_leaves_after_exactly_two_days", t_a_closed_entry_leaves_after_exactly_two_days},
            {"an_entry_that_leaves_takes_its_texts_along", t_an_entry_that_leaves_takes_its_texts_along},
            {"the_oldest_closed_entry_leaves_first_when_room_is_needed", t_the_oldest_closed_entry_leaves_first_when_room_is_needed},
            {"news_of_seven_days_leave_when_nothing_closed_is_left", t_news_of_seven_days_leave_when_nothing_closed_is_left},
            {"old_news_stay_while_there_is_room", t_old_news_stay_while_there_is_room},
            {"old_news_count_as_free_places", t_old_news_count_as_free_places},
            {"old_news_that_begin_to_wait_need_room", t_old_news_that_begin_to_wait_need_room},
            {"when_no_number_is_left_nothing_new_enters", t_when_no_number_is_left_nothing_new_enters})
