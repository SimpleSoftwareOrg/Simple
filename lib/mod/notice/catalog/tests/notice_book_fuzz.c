#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/notice/catalog/notice_book.h"

enum { RECORD = 4, WRITES_MOST = 256, NEAR_ROWS = 4 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char text[] = "TitleWords and moreYes\nNo\n";
static notice_book good_book;
static notice_book book;
static size_t written[WRITES_MOST];

static void require(bool holds) {
    if (!holds) abort();
}

static void fill(uint32_t place, uint64_t number, uint8_t how) {
    good_book.rows[place] = (notice_row){
        .kept = {.number = number, .raise = {.kind = 1, .title_bytes = 5, .words_bytes = 14, .choices_bytes = 7, .choices = 2}}, .how = how};
    memcpy(good_book.texts[place], text, sizeof text - 1);
}

static void open_book(void) {
    if (good_book.last_number != 0) return;
    good_book.last_number = 4;
    fill(0, 1, NOTICE_HOW_OVER);
    fill(1, 3, NOTICE_HOW_OLD);
    fill(NOTICE_BOOK_ROWS - 1, 4, 0);
    memcpy(&book, &good_book, sizeof book);
}

static size_t place_of(const uint8_t *record) {
    size_t row = record[0] % NEAR_ROWS;
    size_t offset = (size_t)record[1] | (size_t)(record[2] & 3u) << 8u;
    if (row == NEAR_ROWS - 1) row = NOTICE_BOOK_ROWS - 1;
    if ((record[2] & 128u) != 0) return offsetof(notice_book, texts) + row * NOTICE_TAIL_MOST + offset % NOTICE_TAIL_MOST;
    return offsetof(notice_book, rows) + row * sizeof(notice_row) + offset % sizeof(notice_row);
}

static bool inside(const ev_bytes *part, uint32_t place) {
    const unsigned char *first = book.texts[place];
    if (part->len == 0) return true;
    return part->bytes >= first && part->bytes + part->len <= first + NOTICE_TAIL_MOST;
}

static void expect_texts(uint32_t place) {
    notice_texts texts;
    uint8_t choices = book.rows[place].kept.raise.choices;
    bool good = notice_book_texts(&book, place, &texts);
    require(good == (texts.title.len > 0));
    require(inside(&texts.title, place) && inside(&texts.words, place));
    for (uint8_t index = 0; index < NOTICE_CHOICES_MOST; index++) {
        const ev_bytes *choice = &texts.choices[index];
        require(inside(choice, place) && choice->len <= NOTICE_CHOICE_MOST);
        require((choice->len > 0) == (good && index < choices));
    }
}

static void expect_found(uint32_t place) {
    const notice_row *row = &book.rows[place];
    uint32_t by_number = notice_book_by_number(&book, row->kept.number);
    uint32_t by_cause = notice_book_by_cause(&book, row->kept.raise.kind, row->kept.raise.subject);
    require(by_number <= place && book.rows[by_number].kept.number == row->kept.number);
    require(by_cause < NOTICE_BOOK_ROWS && book.rows[by_cause].kept.raise.kind == row->kept.raise.kind);
    require(memcmp(book.rows[by_cause].kept.raise.subject, row->kept.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    require(book.rows[by_cause].how == 0 || (row->how != 0 && book.rows[by_cause].kept.number >= row->kept.number));
}

static void expect_walk(void) {
    uint32_t used = 0;
    uint32_t met = 0;
    for (uint32_t row = 0; row < NOTICE_BOOK_ROWS; row++) used += book.rows[row].kept.number != 0 ? 1u : 0u;
    for (uint32_t place = 0; notice_book_next(&book, &place); place++) {
        require(place < NOTICE_BOOK_ROWS && ++met <= used);
        expect_found(place);
        expect_texts(place);
    }
    require(met == used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size / RECORD < WRITES_MOST ? size / RECORD : WRITES_MOST;
    const unsigned char *good = (const unsigned char *)&good_book;
    unsigned char *bytes = (unsigned char *)&book;
    open_book();
    for (size_t index = 0; index < count; index++) {
        written[index] = place_of(data + index * RECORD);
        bytes[written[index]] = data[index * RECORD + 3];
    }
    expect_walk();
    for (size_t index = 0; index < count; index++) bytes[written[index]] = good[written[index]];
    return 0;
}
