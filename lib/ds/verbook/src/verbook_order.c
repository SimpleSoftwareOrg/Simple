#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"

enum { SPACE = 0x20, DELETE = 0x7f };

static bool is_known(const verbook_setup *setup, uint64_t sender) {
    for (uint32_t index = 0; index < setup->sender_count; index++) {
        if (setup->senders[index] == sender) return sender != 0;
    }
    return false;
}

bool verbook_is_reason(core_str_t reason) {
    const uint8_t *bytes = (const uint8_t *)reason.ptr;
    if (reason.len == 0 || reason.len >= VERBOOK_REASON || bytes[0] == SPACE) return false;
    for (size_t index = 0; index < reason.len; index++) {
        if (bytes[index] < SPACE || bytes[index] == DELETE) return false;
    }
    return true;
}

static bool is_complete(const verbook_order *order) {
    if (order->in_spite_of_person == 0) return order->in_spite_of_reason.len == 0;
    return verbook_is_reason(order->in_spite_of_reason);
}

static verbook_rc order_fits(const verbook *book, const verbook_setup *setup, const verbook_order *order) {
    if (!is_known(setup, order->sender)) return VERBOOK_UNKNOWN_SENDER;
    if (order->number <= book->last) return VERBOOK_OLD_NUMBER;
    if (!is_complete(order)) return VERBOOK_INCOMPLETE;
    if (order->file == VERBOOK_FILE_MISSING) return VERBOOK_NOT_HERE;
    return order->file == VERBOOK_FILE_WHOLE ? VERBOOK_DONE : VERBOOK_NOT_WHOLE;
}

static bool is_held(const verbook *book, const verbook_order *order) {
    if (book->hold.number == 0) return false;
    return order->ordered_s <= book->hold.time_s || verbook_place(book, &order->digest, VERBOOK_SET_LEFT) < book->count;
}

static verbook_rc digest_fits(const verbook *book, const verbook_order *order) {
    if (verbook_place(book, &order->digest, VERBOOK_SET_BARRED) < book->count) return VERBOOK_IS_BARRED;
    if (verbook_place(book, &order->digest, VERBOOK_SET_CURRENT) < book->count) return VERBOOK_RUNS_ALREADY;
    return is_held(book, order) ? VERBOOK_HELD : VERBOOK_DONE;
}

static void enter(verbook *book, uint32_t place, const verbook_order *order, uint64_t now_s) {
    verbook_row *row = &book->rows[place];
    memset(row, 0, sizeof *row);
    row->digest = order->digest;
    row->number = order->number;
    row->arrived_s = now_s;
    row->in_spite_of_person = order->in_spite_of_person;
    for (size_t index = 0; index < order->in_spite_of_reason.len; index++) {
        row->in_spite_of_reason[index] = order->in_spite_of_reason.ptr[index];
    }
    row->state = VERBOOK_WAITING;
    if (place == book->count) book->count++;
    book->last = order->number;
}

verbook_rc verbook_take_order(verbook *book, const verbook_setup *setup, const verbook_order *order, uint64_t now_s) {
    uint32_t place = verbook_place_of_state(book, VERBOOK_SET_WAITING);
    verbook_rc answer = order_fits(book, setup, order);
    if (answer == VERBOOK_DONE) answer = digest_fits(book, order);
    if (answer == VERBOOK_DONE) answer = verbook_frozen(book, setup, now_s, order->in_spite_of_person != 0);
    if (answer != VERBOOK_DONE) return answer;
    if (place == VERBOOK_ROWS) return VERBOOK_FULL;
    enter(book, place, order, now_s);
    return VERBOOK_DONE;
}

static uint32_t oldest(const verbook *book, uint32_t states) {
    uint32_t found = verbook_place_of_state(book, states);
    for (uint32_t place = found; place < book->count; place++) {
        if (verbook_is_in(&book->rows[place], states) && book->rows[place].number < book->rows[found].number) found = place;
    }
    return found;
}

static void keep_the_last(verbook *book) {
    uint32_t place = oldest(book, VERBOOK_SET_TAKEN_BACK);
    bool taken_back = place < book->count;
    if (verbook_count_of(book, VERBOOK_SET_LAST) <= VERBOOK_LAST) return;
    if (!taken_back) place = oldest(book, VERBOOK_SET_EARLIER);
    if (taken_back && book->hold.number != 0) book->rows[place].state = VERBOOK_REMEMBERED;
    else verbook_remove(book, place);
}

verbook_rc verbook_make_current(verbook *book, const verbook_setup *setup, uint64_t now_s) {
    uint32_t place = verbook_place_of_state(book, VERBOOK_SET_WAITING);
    uint32_t before = verbook_place_of_state(book, VERBOOK_SET_CURRENT);
    verbook_digest digest;
    verbook_rc answer;
    if (place == book->count) return VERBOOK_NOTHING_WAITS;
    if (book->rows[place].number <= book->hold.number) return VERBOOK_HELD;
    answer = verbook_frozen(book, setup, now_s, book->rows[place].in_spite_of_person != 0);
    if (answer != VERBOOK_DONE) return answer;
    digest = book->rows[place].digest;
    if (before < book->count) book->rows[before].state = VERBOOK_EARLIER;
    book->rows[place].state = VERBOOK_CURRENT;
    verbook_forget(book, &digest, VERBOOK_SET_LAST);
    keep_the_last(book);
    return VERBOOK_DONE;
}
