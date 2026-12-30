#include "systems/posting/shared/posting_book/posting_book.h"

enum { SEAT_WORD_BITS = 64 };

bool posting_book_seats_have(const posting_book_seats *seats, uint32_t seat) {
    return seat < POSTING_BOOK_SEATS && ((seats->words[seat / SEAT_WORD_BITS] >> (seat % SEAT_WORD_BITS)) & 1u) != 0;
}

void posting_book_seats_put(posting_book_seats *seats, uint32_t seat, bool is_in) {
    const uint64_t bit = UINT64_C(1) << (seat % SEAT_WORD_BITS);
    if (seat >= POSTING_BOOK_SEATS) return;
    if (is_in) seats->words[seat / SEAT_WORD_BITS] |= bit;
    else seats->words[seat / SEAT_WORD_BITS] &= ~bit;
}
