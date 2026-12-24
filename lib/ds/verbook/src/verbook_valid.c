#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"

static bool has_right_counts(const verbook *book) {
    uint32_t current = verbook_count_of(book, VERBOOK_SET_CURRENT);
    uint32_t left = verbook_count_of(book, VERBOOK_SET_LAST | VERBOOK_SET_REMEMBERED);
    if (current > 1 || verbook_count_of(book, VERBOOK_SET_WAITING) > 1) return false;
    if (current == 0 && (left > 0 || book->hold.number != 0)) return false;
    return verbook_count_of(book, VERBOOK_SET_LAST) <= VERBOOK_LAST;
}

static bool has_one_that_was_left(const verbook *book) {
    uint64_t runs = book->rows[verbook_place_of_state(book, VERBOOK_SET_CURRENT)].number;
    uint64_t above = runs <= book->hold.number ? runs : 0;
    for (uint32_t place = 0; place < book->count; place++) {
        const verbook_row *row = &book->rows[place];
        if (!verbook_is_in(row, VERBOOK_SET_LEFT | VERBOOK_SET_BARRED)) continue;
        if (row->number > above && row->number <= book->hold.number) return true;
    }
    return false;
}

static bool has_right_hold(const verbook *book) {
    if (book->hold.number == 0) return book->hold.time_s == 0 && verbook_count_of(book, VERBOOK_SET_REMEMBERED) == 0;
    if (book->hold.number > book->last) return false;
    if (book->hold.time_s != UINT64_MAX && !verbook_has_a_time(book->hold.time_s)) return false;
    return has_one_that_was_left(book);
}

static bool is_after_the_hold(const verbook *book, const verbook_row *row) {
    return book->hold.number != 0 && row->number > book->hold.number;
}

static bool has_right_number(const verbook *book, const verbook_row *row) {
    uint32_t current = verbook_place_of_state(book, VERBOOK_SET_CURRENT);
    if (row->number == 0) return row->state == VERBOOK_BARRED && row->in_spite_of_person == 0;
    if (row->state == VERBOOK_WAITING) return row->number == book->last;
    if (verbook_is_in(row, VERBOOK_SET_LEFT) && is_after_the_hold(book, row)) return false;
    if (row->state == VERBOOK_EARLIER && row->number >= book->rows[current].number) return false;
    return row->number <= book->last;
}

static bool may_come_again(const verbook *book, const verbook_row *waiting, const verbook_row *row) {
    if (waiting->state != VERBOOK_WAITING) return false;
    return row->state == VERBOOK_EARLIER || (row->state == VERBOOK_TAKEN_BACK && !is_after_the_hold(book, waiting));
}

static bool go_together(const verbook *book, const verbook_row *left, const verbook_row *right) {
    if (left->number == right->number && left->number != 0) return false;
    if (!verbook_same(&left->digest, &right->digest)) return true;
    return may_come_again(book, left, right) || may_come_again(book, right, left);
}

bool verbook_is_valid(const verbook *book) {
    if (!has_right_counts(book) || !has_right_hold(book)) return false;
    for (uint32_t place = 0; place < book->count; place++) {
        if (!has_right_number(book, &book->rows[place])) return false;
        for (uint32_t before = 0; before < place; before++) {
            if (!go_together(book, &book->rows[before], &book->rows[place])) return false;
        }
    }
    return true;
}
