#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"

bool verbook_is_in(const verbook_row *row, uint32_t states) {
    return (states >> row->state & 1u) != 0;
}

bool verbook_same(const verbook_digest *left, const verbook_digest *right) {
    return memcmp(left, right, sizeof *left) == 0;
}

uint32_t verbook_place(const verbook *book, const verbook_digest *digest, uint32_t states) {
    uint32_t place = 0;
    while (place < book->count) {
        if (verbook_is_in(&book->rows[place], states) && verbook_same(&book->rows[place].digest, digest)) break;
        place++;
    }
    return place;
}

uint32_t verbook_place_of_state(const verbook *book, uint32_t states) {
    uint32_t place = 0;
    while (place < book->count && !verbook_is_in(&book->rows[place], states)) place++;
    return place;
}

uint32_t verbook_count_of(const verbook *book, uint32_t states) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < book->count; place++) count += verbook_is_in(&book->rows[place], states);
    return count;
}

void verbook_remove(verbook *book, uint32_t place) {
    book->count--;
    memmove(&book->rows[place], &book->rows[place + 1u], (book->count - place) * sizeof book->rows[0]);
    memset(&book->rows[book->count], 0, sizeof book->rows[0]);
}

void verbook_forget(verbook *book, const verbook_digest *digest, uint32_t states) {
    uint32_t place = verbook_place(book, digest, states);
    if (place < book->count) verbook_remove(book, place);
}

const verbook_row *verbook_first(const verbook *book, verbook_state state) {
    for (uint32_t place = 0; place < book->count; place++) {
        if (book->rows[place].state == state) return &book->rows[place];
    }
    return NULL;
}

bool verbook_may_delete(const verbook *book, const verbook_digest *digest) {
    return verbook_place(book, digest, VERBOOK_SET_KEPT) == book->count;
}
