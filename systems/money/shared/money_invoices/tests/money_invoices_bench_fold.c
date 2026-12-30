#include "systems/money/shared/money_invoices/tests/money_invoices_bench_fold.h"

#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_glue.h"

static void invoices_fold_tail_more(money_invoices_slice *state, const ev_head *head, const unsigned char *bytes) {
    uint32_t fixed = 0;
    if (head->kind == INVOICES_TEXT_SET && head->len >= sizeof(invoices_text_set)) {
        invoices_text_set event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_text_set(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == INVOICES_MARKED && head->len >= sizeof(invoices_marked)) {
        invoices_marked event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_marked(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == INVOICES_PAYMENT_SET && head->len >= sizeof(invoices_payment_set)) {
        invoices_payment_set event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_payment_set(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    }
}

static void invoices_fold_rejected(money_invoices_slice *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == INVOICES_REJECTED && head->len >= sizeof(invoices_rejected)) {
        invoices_rejected event;
        memcpy(&event, bytes, sizeof event);
        money_invoices_slice_on_rejected(state, head, &event);
    } else {
        invoices_fold_tail_more(state, head, bytes);
    }
}

static void invoices_fold_corrected(money_invoices_slice *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == INVOICES_CORRECTED && head->len >= sizeof(invoices_corrected)) {
        invoices_corrected event;
        uint32_t fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_corrected(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else {
        invoices_fold_rejected(state, head, bytes);
    }
}

void money_invoices_bench_fold_direct(money_invoices_slice *state, const ev_head *head, const unsigned char *bytes) {
    uint32_t fixed = 0;
    if (head->kind == INVOICES_FILE_ADDED && head->len >= sizeof(invoices_file_added)) {
        invoices_file_added event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_file_added(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else if (head->kind == INVOICES_READING_SET && head->len >= sizeof(invoices_reading_set)) {
        invoices_reading_set event;
        fixed = sizeof event;
        memcpy(&event, bytes, fixed);
        money_invoices_slice_on_reading_set(state, head, &event, (ev_bytes){bytes + fixed, head->len - fixed, 0});
    } else {
        invoices_fold_corrected(state, head, bytes);
    }
}
