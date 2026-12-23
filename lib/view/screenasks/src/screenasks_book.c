#include "lib/view/screenasks/src/screenasks_internal.h"

static bool book_same(const screenasks_number *left, const screenasks_number *right) {
    uint32_t other = 0;
    for (uint32_t index = 0; index < SCREENASKS_NUMBER_BYTES; index++) other |= (uint32_t)left->bytes[index] ^ (uint32_t)right->bytes[index];
    return other == 0;
}

uint32_t screenasks_place(const screenasks_book *book, const screenasks_number *number, uint64_t person) {
    uint32_t place = SCREENASKS_NOWHERE;
    for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
        const screenasks_entry *entry = &book->entries[index];
        bool same = book_same(&entry->number, number);
        if (same && person != 0 && entry->question.person == person) place = index;
    }
    return place;
}

bool screenasks_usable(const screenasks_book *book, const screenasks_number *number) {
    bool usable = !book_same(number, &(screenasks_number){0});
    for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
        if (book_same(&book->entries[index].number, number)) usable = false;
    }
    return usable;
}

bool screenasks_alive(const screenasks_entry *entry, uint64_t now) {
    return now >= entry->since && now - entry->made <= SCREENASKS_LIFE_MS;
}

void screenasks_begin(screenasks_book *book, screenasks_entry *entry, const screenasks_number *number, uint64_t now) {
    book->order++;
    entry->number = *number;
    entry->made = now;
    entry->since = now;
    entry->order = book->order;
}
