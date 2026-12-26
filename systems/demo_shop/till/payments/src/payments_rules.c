#include <stddef.h>
#include <string.h>

#include "systems/demo_shop/till/payments/src/payments_glue.h"

payments_book *payments_begin(const ev_view *view, ev_out *out) {
    uint32_t bytes = 0;
    payments_book *after = ev_scratch(out, &bytes);
    const payments_book *book = payments_read_book(view);
    if (after == NULL || bytes < sizeof *after || book == NULL) return NULL;
    memcpy(after, book, sizeof *after);
    return after;
}

uint32_t payments_place(const payments_book *book, uint32_t payment) {
    if (payment == 0u) return PAYMENTS_NO_PLACE;
    for (uint32_t place = 0; place < PAYMENTS_MAX; place++) {
        if (book->items[place].payment == payment) return place;
    }
    return PAYMENTS_NO_PLACE;
}

static bool is_out(const payments_item *item) {
    return item->phase == PAYMENTS_PHASE_PAYING || item->phase == PAYMENTS_PHASE_ASKING;
}

static bool is_due(const payments_item *item) {
    if (item->phase == PAYMENTS_PHASE_DOUBT) return item->wait_s == 0u;
    return item->phase == PAYMENTS_PHASE_NEW;
}

uint32_t payments_next_due(const payments_book *book) {
    uint32_t found = PAYMENTS_NO_PLACE;
    uint32_t outside = 0;
    for (uint32_t place = 0; place < PAYMENTS_MAX; place++) {
        const payments_item *item = &book->items[place];
        if (is_out(item)) outside++;
        if (!is_due(item)) continue;
        if (found == PAYMENTS_NO_PLACE || item->payment < book->items[found].payment) found = place;
    }
    return outside < PAYMENTS_OUT_MAX ? found : PAYMENTS_NO_PLACE;
}

bool payments_waits_for(const payments_item *item, uint16_t operation) {
    if (operation == TILL_OPERATION_PAY) return item->phase == PAYMENTS_PHASE_PAYING;
    return operation == TILL_OPERATION_ASK && item->phase == PAYMENTS_PHASE_ASKING;
}

clockwake_need payments_need(const payments_book *book) {
    for (uint32_t place = 0; place < PAYMENTS_MAX; place++) {
        if (book->items[place].payment != 0u) return (clockwake_need){.seconds = 1u};
    }
    return (clockwake_need){.seconds = 0u};
}

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const payments_book *book = payments_read_book(view);
    (void)time_us;
    return book == NULL ? (clockwake_need){.seconds = 0u} : payments_need(book);
}

const clockwake_probe payments_clock_probe = {
    .selector = "till.payments", .wake_offset = offsetof(payments_book, wake_s), .need = need_of_view};
