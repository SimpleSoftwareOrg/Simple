#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static bool is_known_kind(uint8_t what) {
    return what > RELEASE_NO_YES && what <= RELBOOK_KINDS;
}

void relbook_note_yes(relbook_book *book, uint8_t what, uint64_t number) {
    if (is_known_kind(what) && number > book->newest[what - 1u]) book->newest[what - 1u] = number;
}

static bool is_later(const uint64_t numbers[RELBOOK_KINDS], uint8_t what, uint64_t number) {
    return is_known_kind(what) && number > numbers[what - 1u];
}

static uint32_t bar_place(const relbook_book *book, const uint8_t *digest) {
    uint32_t place = 0;
    while (place < book->bar_count && memcmp(book->bars[place].digest, digest, RELEASE_DIGEST_BYTES) != 0) place++;
    return place;
}

bool relbook_was_stopped(const relbook_book *book, const uint8_t *digest) {
    return bar_place(book, digest) < book->bar_count;
}

bool relbook_barred(const relbook_book *book, const uint8_t *digest, uint8_t what, uint64_t approval) {
    uint32_t place = bar_place(book, digest);
    if (place < book->bar_count) return !is_later(book->bars[place].numbers, what, approval);
    return book->forgotten != 0u && !is_later(book->forgotten_numbers, what, approval);
}

static void forget_the_oldest(relbook_book *book) {
    for (uint32_t kind = 0; kind < RELBOOK_KINDS; kind++) {
        if (book->bars[0].numbers[kind] > book->forgotten_numbers[kind]) book->forgotten_numbers[kind] = book->bars[0].numbers[kind];
    }
    book->forgotten = 1;
    memmove(&book->bars[0], &book->bars[1], (RELBOOK_BARRED - 1) * sizeof book->bars[0]);
    book->bar_count = RELBOOK_BARRED - 1;
}

void relbook_add_bar(relbook_book *book, const uint8_t *digest) {
    uint32_t place = bar_place(book, digest);
    if (place == RELBOOK_BARRED) {
        forget_the_oldest(book);
        place = book->bar_count;
    }
    if (place == book->bar_count) book->bar_count++;
    memcpy(book->bars[place].digest, digest, RELEASE_DIGEST_BYTES);
    memcpy(book->bars[place].numbers, book->newest, sizeof book->newest);
}
