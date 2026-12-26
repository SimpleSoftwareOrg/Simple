#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"

static uint32_t one_before(const verbook *book) {
    uint32_t found = verbook_place_of_state(book, VERBOOK_SET_EARLIER);
    for (uint32_t place = found; place < book->count; place++) {
        const verbook_row *row = &book->rows[place];
        if (row->state == VERBOOK_EARLIER && row->number > book->rows[found].number) found = place;
    }
    return found;
}

static verbook_rc may_go_to(const verbook *book, uint32_t place) {
    if (place == book->count) return VERBOOK_NOT_KEPT;
    if (book->rows[place].state == VERBOOK_CURRENT) return VERBOOK_RUNS_ALREADY;
    if (book->rows[place].state == VERBOOK_BARRED) return VERBOOK_IS_BARRED;
    return book->rows[place].state == VERBOOK_EARLIER ? VERBOOK_DONE : VERBOOK_WAS_TAKEN_BACK;
}

static uint64_t held_until(const verbook *book, uint64_t now_s) {
    if (!verbook_has_a_time(now_s)) return UINT64_MAX;
    return now_s > book->hold.time_s ? now_s : book->hold.time_s;
}

static void go_to(verbook *book, uint32_t target, uint64_t now_s) {
    verbook_digest digest = book->rows[target].digest;
    for (uint32_t place = 0; place < book->count; place++) {
        verbook_row *row = &book->rows[place];
        if (!verbook_is_in(row, VERBOOK_SET_CURRENT | VERBOOK_SET_EARLIER)) continue;
        if (row->number > book->rows[target].number) row->state = VERBOOK_TAKEN_BACK;
    }
    book->rows[target].state = VERBOOK_CURRENT;
    book->hold.number = book->last;
    book->hold.time_s = held_until(book, now_s);
    verbook_forget(book, &digest, VERBOOK_SET_WAITING);
}

verbook_rc verbook_go_back(verbook *book, const verbook_digest *to, uint64_t now_s) {
    uint32_t place = to == NULL ? one_before(book) : verbook_place(book, to, VERBOOK_SET_NOT_WAITING);
    if (to == NULL && place == book->count) return VERBOOK_NOTHING_BEFORE;
    if (may_go_to(book, place) != VERBOOK_DONE) return may_go_to(book, place);
    go_to(book, place, now_s);
    return VERBOOK_DONE;
}

verbook_rc verbook_lift_hold(verbook *book, uint64_t person) {
    if (person == 0) return VERBOOK_NO_PERSON;
    if (book->hold.number == 0) return VERBOOK_IS_SO_ALREADY;
    memset(&book->hold, 0, sizeof book->hold);
    while (verbook_count_of(book, VERBOOK_SET_REMEMBERED) > 0) {
        verbook_remove(book, verbook_place_of_state(book, VERBOOK_SET_REMEMBERED));
    }
    return VERBOOK_DONE;
}

static uint32_t place_to_bar(const verbook *book, const verbook_digest *digest) {
    uint32_t place = verbook_place(book, digest, VERBOOK_SET_NOT_WAITING);
    return place < book->count ? place : verbook_place(book, digest, VERBOOK_SET_WAITING);
}

verbook_rc verbook_bar(verbook *book, const verbook_digest *digest, uint64_t now_s) {
    verbook_digest barred = *digest;
    uint32_t place = place_to_bar(book, &barred);
    if (place == VERBOOK_ROWS) return VERBOOK_FULL;
    if (book->rows[place].state == VERBOOK_BARRED) return VERBOOK_IS_SO_ALREADY;
    if (book->rows[place].state == VERBOOK_CURRENT) {
        verbook_rc answer = verbook_go_back(book, NULL, now_s);
        if (answer != VERBOOK_DONE) return answer;
        place = place_to_bar(book, &barred);
    }
    if (place == book->count) {
        book->rows[place].digest = barred;
        book->rows[place].arrived_s = now_s;
        book->count++;
    }
    book->rows[place].state = VERBOOK_BARRED;
    verbook_forget(book, &barred, VERBOOK_SET_WAITING);
    return VERBOOK_DONE;
}
