#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

static bool invoices_link_shape(const invoices_link_payment *link) {
    if (!invoices_zero(link->reserved, sizeof link->reserved) || link->note_len > INVOICES_NOTE_MAX) return false;
    return link->paid_by == INVOICES_PAID_BY_LEDGER || link->paid_by == INVOICES_PAID_ELSEWHERE;
}

static void invoices_settle_payment(ev_out *out, const invoices_payment *payment, uint8_t problem,
                                    const invoices_answered_list *answer) {
    invoices_request request = {.invoice = payment->invoice, .reference = payment->reference, .command = INVOICES_COMMAND_SET_PAYMENT};
    bool written = problem == INVOICES_VALID ? invoices_emit_payment(out, payment) : invoices_refused(out, &request, problem);
    if (written && answer != NULL) invoices_emit_answered_list(out, answer);
}

void invoices_on_link_payment(const ev_view *view, const ev_head *head, const invoices_link_payment *event, ev_out *out) {
    invoices_sources reads;
    uint16_t lengths[1] = {event->note_len};
    invoices_texts texts = {.count = 0};
    invoices_payment payment = {.invoice = event->invoice, .reference = event->entry, .person = event->call.ticket.person,
                                .note_len = event->note_len, .paid_by = event->paid_by};
    invoices_answered_list answer;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    if (!invoices_sources_of(view, &reads) || !invoices_call_holds(&event->call)) return;
    if (invoices_link_shape(event) && invoices_split(view, lengths, 1, &texts)) {
        payment.note = texts.part[0];
        problem = invoices_payment_problem(&reads, &payment, invoices_seconds(head));
    }
    answer = invoices_list_answer(&event->call, event->invoice, problem);
    if (event->paid_by == INVOICES_PAID_BY_LEDGER) answer.entry = invoices_shown(event->entry, INVOICES_HANDLED_ENTRY_MAX);
    invoices_settle_payment(out, &payment, problem, &answer);
}

static uint8_t invoices_pay_before(const invoices_sources *reads, uint32_t invoice) {
    money_invoices_link link = invoices_link_of(reads, invoice);
    return money_invoices_pay_state(reads->invoices, invoice, &link);
}

static uint32_t invoices_old_entry(const invoices_sources *reads, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    if (record == NULL || record->paid_by != INVOICES_PAID_BY_LEDGER) return 0;
    return invoices_shown(record->paid_ref, INVOICES_HANDLED_ENTRY_MAX);
}

static uint32_t invoices_old_request(const invoices_sources *reads, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    if (record == NULL || record->paid_by != INVOICES_PAID_BY_REQUEST) return 0;
    return record->paid_ref;
}

static void invoices_answer_unlink(invoices_answered_list *answer, const invoices_sources *reads, uint32_t invoice) {
    answer->pay_before = invoices_pay_before(reads, invoice);
    answer->entry = invoices_old_entry(reads, invoice);
    answer->request = invoices_old_request(reads, invoice);
}

void invoices_on_unlink_payment(const ev_view *view, const ev_head *head, const invoices_unlink_payment *event,
                                ev_out *out) {
    invoices_sources reads;
    invoices_texts texts = {.count = 0};
    invoices_payment payment = {.invoice = event->invoice, .person = event->call.ticket.person,
                                .paid_by = INVOICES_PAID_BY_NONE};
    invoices_answered_list answer;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    if (!invoices_sources_of(view, &reads) || !invoices_call_holds(&event->call)) return;
    if (event->reserved == 0u && invoices_split(view, NULL, 0, &texts)) {
        problem = invoices_payment_problem(&reads, &payment, invoices_seconds(head));
    }
    answer = invoices_list_answer(&event->call, event->invoice, problem);
    if (problem == INVOICES_VALID) invoices_answer_unlink(&answer, &reads, event->invoice);
    invoices_settle_payment(out, &payment, problem, &answer);
}

void invoices_on_set_payment(const ev_view *view, const ev_head *head, const invoices_set_payment *event, ev_out *out) {
    invoices_sources reads;
    invoices_texts texts = {.count = 0};
    uint16_t lengths[1] = {event->note_len};
    invoices_payment payment = {.invoice = event->invoice, .reference = event->reference, .person = event->person,
                                .note_len = event->note_len, .paid_by = event->paid_by};
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    if (!invoices_sources_of(view, &reads)) return;
    if (event->reserved == 0u && event->note_len <= INVOICES_NOTE_MAX && invoices_split(view, lengths, 1, &texts)) {
        payment.note = texts.part[0];
        problem = invoices_payment_problem(&reads, &payment, invoices_seconds(head));
    }
    invoices_settle_payment(out, &payment, problem, NULL);
}
