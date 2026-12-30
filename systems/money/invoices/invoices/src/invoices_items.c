#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/invoices/invoices/src/invoices_glue.h"

enum { LINE_BYTES = sizeof(invoices_line), EIK_SHORT = 9, EIK_LONG = 13 };

static uint8_t lines_problem(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    core_str_t eik;
    if (record == NULL) return INVOICES_LINES_UNKNOWN;
    if (money_invoices_state_of(slice, invoice) != INVOICES_READ) return INVOICES_LINES_NOT_READ;
    eik = money_invoices_code(slice, invoice, INVOICES_FIELD_EIK);
    if (eik.len != EIK_SHORT && eik.len != EIK_LONG) return INVOICES_LINES_NO_EIK;
    if (record->issued_day < INVOICES_DAY_MIN || record->issued_day > INVOICES_DAY_MAX) return INVOICES_LINES_NO_ISSUED;
    return INVOICES_VALID;
}

static invoices_lines_set lines_head(const money_invoices_slice *slice, uint32_t invoice, uint16_t count) {
    invoices_lines_set head;
    core_str_t eik = money_invoices_code(slice, invoice, INVOICES_FIELD_EIK);
    uint32_t parts = (count + INVOICES_LINES_PART_MAX - 1u) / INVOICES_LINES_PART_MAX;
    memset(&head, 0, sizeof head);
    head.invoice = invoice;
    head.parts = parts == 0u ? 1u : core_at_most_u8(parts, INVOICES_LINES_PARTS_MAX);
    head.issued = money_invoices_record_of(slice, invoice)->issued_day;
    memcpy(head.eik, eik.ptr, eik.len);
    return head;
}

static bool emit_part(ev_out *out, const invoices_lines_set *head, const unsigned char *lines, uint32_t count) {
    unsigned char *tail = invoices_emit_lines_set(out, head, count * LINE_BYTES);
    if (tail == NULL) return false;
    if (count > 0u) memcpy(tail, lines, (size_t)count * LINE_BYTES);
    ev_commit(out);
    return true;
}

static bool emit_lines(ev_out *out, const money_invoices_slice *slice, const invoices_submit_lines *event,
                       const unsigned char *lines) {
    invoices_lines_set head = lines_head(slice, event->invoice, event->count);
    for (uint32_t part = 0; part < head.parts; part++) {
        uint32_t first = part * INVOICES_LINES_PART_MAX;
        uint32_t left = event->count - first;
        uint32_t count = left < INVOICES_LINES_PART_MAX ? left : INVOICES_LINES_PART_MAX;
        head.part = part & UINT8_MAX;
        head.count = count & UINT8_MAX;
        if (!emit_part(out, &head, count > 0u ? lines + (size_t)first * LINE_BYTES : NULL, count)) return false;
    }
    return true;
}

static bool lines_hold(const invoices_submit_lines *event, uint32_t tail_bytes) {
    if (event->count > INVOICES_LINES_MAX || event->reserved[0] != 0u || event->reserved[1] != 0u) return false;
    return tail_bytes == (uint32_t)event->count * LINE_BYTES;
}

void invoices_on_submit_lines(const ev_view *view, const ev_head *head, const invoices_submit_lines *event, ev_out *out) {
    const money_invoices_slice *slice = invoices_read_invoices(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    invoices_answered_lines answer;
    uint8_t problem;
    (void)head;
    if (slice == NULL || !invoices_call_holds(&event->call) || !lines_hold(event, tail_bytes)) return;
    problem = lines_problem(slice, event->invoice);
    if (problem == INVOICES_VALID && !emit_lines(out, slice, event, tail)) return;
    memset(&answer, 0, sizeof answer);
    answer.call = event->call;
    answer.invoice = event->invoice;
    answer.count = problem == INVOICES_VALID ? event->count : 0u;
    answer.outcome = problem == INVOICES_VALID ? INVOICES_OUTCOME_DONE : INVOICES_OUTCOME_REFUSED;
    answer.result = problem == INVOICES_VALID ? INVOICES_RESULT_DONE : INVOICES_RESULT_NONE;
    answer.refusal = problem;
    invoices_emit_answered_lines(out, &answer);
}
