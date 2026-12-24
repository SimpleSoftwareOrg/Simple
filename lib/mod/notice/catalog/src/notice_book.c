#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/notice/catalog/notice_book.h"

bool notice_book_next(const notice_book *book, uint32_t *place) {
    while (*place < NOTICE_BOOK_ROWS && book->rows[*place].kept.number == 0) {
        (*place)++;
    }
    return *place < NOTICE_BOOK_ROWS;
}

uint32_t notice_book_by_number(const notice_book *book, uint64_t number) {
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        if (book->rows[place].kept.number == number) return place;
    }
    return NOTICE_BOOK_NONE;
}

static bool same_cause(const notice_raise *raise, uint16_t kind, const uint8_t *subject) {
    return raise->kind == kind && memcmp(raise->subject, subject, sizeof raise->subject) == 0;
}

uint32_t notice_book_by_cause(const notice_book *book, uint16_t kind, const uint8_t subject[NOTICE_SUBJECT_BYTES]) {
    uint32_t found = NOTICE_BOOK_NONE;
    uint64_t newest = 0;
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        const notice_row *row = &book->rows[place];
        if (!same_cause(&row->kept.raise, kind, subject)) continue;
        if (row->how == 0) return place;
        if (row->kept.number > newest) {
            newest = row->kept.number;
            found = place;
        }
    }
    return found;
}

bool notice_book_texts(const notice_book *book, uint32_t place, notice_texts *texts) {
    const notice_raise *raise;
    ev_bytes tail = {0};
    memset(texts, 0, sizeof *texts);
    if (place >= NOTICE_BOOK_ROWS || book->rows[place].kept.number == 0) return false;
    raise = &book->rows[place].kept.raise;
    tail.bytes = book->texts[place];
    tail.len = (uint32_t)raise->title_bytes + raise->words_bytes + raise->choices_bytes;
    return notice_texts_read(raise, tail, texts);
}
