#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_book.h"

enum { KIND = 7, OTHER_KIND = 8, LAST = NOTICE_BOOK_ROWS - 1, ROUNDS = 200, WRITES = 4096 };

static notice_book book;

static const uint8_t subject[NOTICE_SUBJECT_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint8_t other_subject[NOTICE_SUBJECT_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17};

static void open_book(void) {
    memset(&book, 0, sizeof book);
}

static notice_row *fill(uint32_t place, uint64_t number, uint8_t how) {
    static const char text[] = "TitleWords and moreYes\nNo\n";
    notice_row *row = &book.rows[place];
    *row = (notice_row){.kept = {.number = number, .raise = {.kind = KIND, .title_bytes = 5, .words_bytes = 14, .choices_bytes = 7, .choices = 2}},
                        .how = how};
    memcpy(row->kept.raise.subject, subject, sizeof subject);
    memcpy(book.texts[place], text, sizeof text - 1);
    return row;
}

static uint32_t walk(uint32_t place) {
    uint32_t steps = 0;
    for (; notice_book_next(&book, &place) && steps <= NOTICE_BOOK_ROWS; place++) {
        steps++;
    }
    return steps;
}

static void t_the_book_has_1024_rows_of_one_size(ctest_t *test) {
    CHECK_EQ_U64(test, NOTICE_BOOK_ROWS, 1024);
    CHECK_EQ_U64(test, sizeof book.rows / sizeof book.rows[0], 1024);
    CHECK_EQ_U64(test, sizeof book.texts / sizeof book.texts[0], 1024);
    CHECK_EQ_U64(test, sizeof book.texts[0], 1104);
    CHECK_EQ_U64(test, sizeof(notice_row), 200);
    CHECK_EQ_U64(test, sizeof(notice_book), 1335304);
}

static void t_an_empty_book_has_no_entry(ctest_t *test) {
    notice_texts texts;
    open_book();
    CHECK_EQ_U64(test, walk(0), 0);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 0), NOTICE_BOOK_NONE);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 1), NOTICE_BOOK_NONE);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, 0, book.rows[0].kept.raise.subject), NOTICE_BOOK_NONE);
    CHECK(test, !notice_book_texts(&book, 0, &texts));
}

static void t_an_entry_is_found_by_its_number(ctest_t *test) {
    open_book();
    fill(0, 11, 0);
    fill(500, 12, 0);
    fill(LAST, 13, NOTICE_HOW_OLD);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 11), 0);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 12), 500);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 13), LAST);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 14), NOTICE_BOOK_NONE);
    CHECK_EQ_U64(test, notice_book_by_number(&book, 0), NOTICE_BOOK_NONE);
}

static void t_a_walk_meets_each_entry_once_in_the_order_of_places(ctest_t *test) {
    static const uint32_t places[] = {0, 1, 63, 700, LAST};
    uint32_t place = 0;
    open_book();
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        fill(places[index], 100 - index, 0);
    }
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        CHECK(test, notice_book_next(&book, &place));
        CHECK_EQ_U64(test, place, places[index]);
        place++;
    }
    CHECK(test, !notice_book_next(&book, &place));
}

static void t_kind_and_subject_together_are_the_cause(ctest_t *test) {
    open_book();
    fill(3, 20, 0)->kept.raise.kind = OTHER_KIND;
    memcpy(fill(4, 21, 0)->kept.raise.subject, other_subject, sizeof other_subject);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, subject), NOTICE_BOOK_NONE);
    fill(5, 22, 0);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, subject), 5);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, OTHER_KIND, subject), 3);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, other_subject), 4);
}

static void t_the_open_entry_of_a_cause_comes_first_then_the_newest_closed(ctest_t *test) {
    open_book();
    fill(1, 30, NOTICE_HOW_OVER);
    fill(2, 40, NOTICE_HOW_ANSWERED);
    fill(3, 35, NOTICE_HOW_OLD);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, subject), 2);
    fill(9, 10, 0);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, subject), 9);
}

static void expect_text(ctest_t *test, const ev_bytes *part, const char *want) {
    CHECK_EQ_U64(test, part->len, strlen(want));
    if (part->len == strlen(want)) CHECK(test, memcmp(part->bytes, want, part->len) == 0);
}

static void t_an_entry_has_its_texts(ctest_t *test) {
    notice_texts texts;
    open_book();
    fill(LAST, 50, 0);
    CHECK(test, notice_book_texts(&book, LAST, &texts));
    expect_text(test, &texts.title, "Title");
    expect_text(test, &texts.words, "Words and more");
    expect_text(test, &texts.choices[0], "Yes");
    expect_text(test, &texts.choices[1], "No");
    CHECK_EQ_U64(test, texts.choices[2].len, 0);
    CHECK(test, !notice_book_texts(&book, LAST - 1, &texts));
    CHECK(test, !notice_book_texts(&book, NOTICE_BOOK_ROWS, &texts));
    CHECK(test, !notice_book_texts(&book, UINT32_MAX, &texts));
    CHECK(test, texts.title.bytes == NULL);
}

static void t_damaged_lengths_give_no_texts(ctest_t *test) {
    notice_texts texts;
    notice_raise *raise;
    open_book();
    raise = &fill(LAST, 60, 0)->kept.raise;
    raise->choices_bytes = UINT16_MAX;
    CHECK(test, !notice_book_texts(&book, LAST, &texts));
    raise->choices_bytes = 6;
    CHECK(test, !notice_book_texts(&book, LAST, &texts));
    raise->choices_bytes = 7;
    CHECK(test, notice_book_texts(&book, LAST, &texts));
    raise->title_bytes = NOTICE_TITLE_MOST + 1;
    CHECK(test, !notice_book_texts(&book, LAST, &texts));
}

static void t_a_length_beyond_the_end_of_the_book_is_not_followed(ctest_t *test) {
    notice_texts texts;
    notice_raise *raise;
    open_book();
    raise = &fill(LAST, 61, 0)->kept.raise;
    memset(book.texts[LAST] + raise->title_bytes, 0, NOTICE_TAIL_MOST - raise->title_bytes);
    raise->words_bytes = 0;
    raise->choices = 1;
    raise->choices_bytes = UINT16_MAX;
    CHECK(test, !notice_book_texts(&book, LAST, &texts));
    CHECK(test, texts.title.bytes == NULL);
}

static void t_a_freed_place_gives_no_old_texts(ctest_t *test) {
    notice_texts texts;
    notice_row *row;
    open_book();
    row = fill(9, 51, NOTICE_HOW_OVER);
    CHECK(test, notice_book_texts(&book, 9, &texts));
    row->kept.number = 0;
    CHECK(test, !notice_book_texts(&book, 9, &texts));
    CHECK(test, texts.title.bytes == NULL);
}

static uint32_t next_random(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

static void t_walking_a_damaged_book_ends(ctest_t *test) {
    uint32_t state = 1;
    notice_texts texts;
    open_book();
    for (uint32_t round = 0; round < ROUNDS; round++) {
        unsigned char *bytes = (unsigned char *)&book;
        for (uint32_t write = 0; write < WRITES; write++) {
            size_t offset = (size_t)next_random(&state) % sizeof book.rows + offsetof(notice_book, rows);
            bytes[offset] = (unsigned char)next_random(&state);
        }
        CHECK(test, walk(0) <= NOTICE_BOOK_ROWS);
        CHECK_EQ_U64(test, walk(NOTICE_BOOK_ROWS), 0);
        CHECK_EQ_U64(test, walk(UINT32_MAX), 0);
    }
    memset(&book, UINT8_MAX, sizeof book);
    CHECK_EQ_U64(test, walk(0), NOTICE_BOOK_ROWS);
    CHECK_EQ_U64(test, notice_book_by_number(&book, UINT64_MAX), 0);
    CHECK_EQ_U64(test, notice_book_by_cause(&book, KIND, subject), NOTICE_BOOK_NONE);
    CHECK(test, !notice_book_texts(&book, LAST, &texts));
}

CTEST_SUITE("notice_book",
            {"the_book_has_1024_rows_of_one_size", t_the_book_has_1024_rows_of_one_size},
            {"an_empty_book_has_no_entry", t_an_empty_book_has_no_entry},
            {"an_entry_is_found_by_its_number", t_an_entry_is_found_by_its_number},
            {"a_walk_meets_each_entry_once_in_the_order_of_places", t_a_walk_meets_each_entry_once_in_the_order_of_places},
            {"kind_and_subject_together_are_the_cause", t_kind_and_subject_together_are_the_cause},
            {"the_open_entry_of_a_cause_comes_first_then_the_newest_closed",
             t_the_open_entry_of_a_cause_comes_first_then_the_newest_closed},
            {"an_entry_has_its_texts", t_an_entry_has_its_texts},
            {"damaged_lengths_give_no_texts", t_damaged_lengths_give_no_texts},
            {"a_length_beyond_the_end_of_the_book_is_not_followed", t_a_length_beyond_the_end_of_the_book_is_not_followed},
            {"a_freed_place_gives_no_old_texts", t_a_freed_place_gives_no_old_texts},
            {"walking_a_damaged_book_ends", t_walking_a_damaged_book_ends})
