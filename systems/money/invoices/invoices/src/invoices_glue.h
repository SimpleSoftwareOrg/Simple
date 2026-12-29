#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_SRC_INVOICES_GLUE_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_SRC_INVOICES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/invoices/invoices/invoices.h"

enum {
    INVOICES_VALID = 0,
    INVOICES_UNCHANGED = 0xFF,
    INVOICES_US_PER_SECOND = 1000000,
    INVOICES_TEXT_PARTS = 4,
    INVOICES_FILE_TEXTS = 2,
    INVOICES_PART_SUPPLIER = 0,
    INVOICES_PART_NUMBER = 1,
    INVOICES_PART_VAT_NO = 2,
    INVOICES_FIXED_FILE_ADDED = 40,
    INVOICES_FIXED_READING_SET = 128,
    INVOICES_FIXED_CORRECTED = 112,
    INVOICES_FIXED_TEXT_SET = 8,
    INVOICES_FIXED_MARKED = 16,
    INVOICES_FIXED_PAYMENT_SET = 16,
    INVOICES_FIXED_ANSWERED_FILES = 56,
    INVOICES_FIXED_LINES_SET = 32
};

_Static_assert(sizeof(invoices_file_added) == INVOICES_FIXED_FILE_ADDED, "the fixed part of file_added");
_Static_assert(sizeof(invoices_reading_set) == INVOICES_FIXED_READING_SET, "the fixed part of reading_set");
_Static_assert(sizeof(invoices_corrected) == INVOICES_FIXED_CORRECTED, "the fixed part of corrected");
_Static_assert(sizeof(invoices_text_set) == INVOICES_FIXED_TEXT_SET, "the fixed part of text_set");
_Static_assert(sizeof(invoices_marked) == INVOICES_FIXED_MARKED, "the fixed part of marked");
_Static_assert(sizeof(invoices_payment_set) == INVOICES_FIXED_PAYMENT_SET, "the fixed part of payment_set");
_Static_assert(sizeof(invoices_answered_files) == INVOICES_FIXED_ANSWERED_FILES, "the fixed part of answered_files");
_Static_assert(sizeof(invoices_lines_set) == INVOICES_FIXED_LINES_SET, "the fixed part of lines_set");

typedef struct invoices_sources {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
} invoices_sources;

typedef struct invoices_texts {
    ev_bytes part[INVOICES_TEXT_PARTS];
    uint32_t count;
} invoices_texts;

typedef struct invoices_request {
    uint32_t invoice;
    uint32_t reference;
    uint16_t command;
} invoices_request;

typedef struct invoices_payment {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint16_t note_len;
    uint8_t paid_by;
    ev_bytes note;
} invoices_payment;

__attribute__((warn_unused_result)) const money_invoices_slice *invoices_read_invoices(const ev_view *view);
__attribute__((warn_unused_result)) const money_ledger_shared_ledger *invoices_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) const money_bank_bank *invoices_read_bank(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *invoices_emit_file_added(ev_out *out, const invoices_file_added *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_reading_set(ev_out *out, const invoices_reading_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_corrected(ev_out *out, const invoices_corrected *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_text_set(ev_out *out, const invoices_text_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_marked(ev_out *out, const invoices_marked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_payment_set(ev_out *out, const invoices_payment_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_answered_files(ev_out *out, const invoices_answered_files *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool invoices_emit_rejected(ev_out *out, const invoices_rejected *event);
__attribute__((warn_unused_result)) bool invoices_emit_answered_list(ev_out *out, const invoices_answered_list *event);
__attribute__((warn_unused_result)) unsigned char *invoices_emit_lines_set(ev_out *out, const invoices_lines_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool invoices_emit_answered_lines(ev_out *out, const invoices_answered_lines *event);
void invoices_on_submit_lines(const ev_view *view, const ev_head *head, const invoices_submit_lines *event, ev_out *out);

void invoices_on_submit_file(const ev_view *view, const ev_head *head, const invoices_submit_file *event, ev_out *out);
void invoices_on_submit_reading(const ev_view *view, const ev_head *head, const invoices_submit_reading *event, ev_out *out);
void invoices_on_correct(const ev_view *view, const ev_head *head, const invoices_correct *event, ev_out *out);
void invoices_on_link_payment(const ev_view *view, const ev_head *head, const invoices_link_payment *event, ev_out *out);
void invoices_on_unlink_payment(const ev_view *view, const ev_head *head, const invoices_unlink_payment *event,
                                ev_out *out);
void invoices_on_mark_not_invoice(const ev_view *view, const ev_head *head, const invoices_mark_not_invoice *event,
                                  ev_out *out);
void invoices_on_set_payment(const ev_view *view, const ev_head *head, const invoices_set_payment *event, ev_out *out);

__attribute__((warn_unused_result)) bool invoices_sources_of(const ev_view *view, invoices_sources *reads);
__attribute__((warn_unused_result)) bool invoices_call_holds(const call_request *call);
__attribute__((warn_unused_result)) int64_t invoices_seconds(const ev_head *head);
__attribute__((warn_unused_result)) bool invoices_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool invoices_day_ok(int32_t day);
__attribute__((warn_unused_result)) bool invoices_amount_ok(int32_t cents);
__attribute__((warn_unused_result)) bool invoices_split(const ev_view *view, const uint16_t *lengths, uint32_t count, invoices_texts *texts);

__attribute__((warn_unused_result)) bool invoices_text_ok(ev_bytes text);
__attribute__((warn_unused_result)) bool invoices_drive_id_ok(ev_bytes text);
__attribute__((warn_unused_result)) bool invoices_vat_no_ok(ev_bytes text);
__attribute__((warn_unused_result)) bool invoices_code_ok(uint8_t field, const char *text, uint8_t length);

__attribute__((warn_unused_result)) uint32_t invoices_need(const money_invoices_slice *slice, uint32_t invoice, uint8_t field, uint32_t length);
__attribute__((warn_unused_result)) uint32_t invoices_text_free(const money_invoices_slice *slice);
__attribute__((warn_unused_result)) bool invoices_iban_lost(const money_invoices_slice *slice, const char *iban, uint8_t length);
__attribute__((warn_unused_result)) uint8_t invoices_request_status(const money_bank_bank *bank, uint32_t request);
__attribute__((warn_unused_result)) money_invoices_link invoices_link_of(const invoices_sources *reads, uint32_t invoice);
__attribute__((warn_unused_result)) bool invoices_request_active(const invoices_sources *reads, const money_invoices_record *record);
__attribute__((warn_unused_result)) uint32_t invoices_shown(uint32_t value, uint32_t most);

__attribute__((warn_unused_result)) bool invoices_reject(ev_out *out, const invoices_request *request, uint8_t reason);
__attribute__((warn_unused_result)) bool invoices_refused(ev_out *out, const invoices_request *request, uint8_t problem);
__attribute__((warn_unused_result)) invoices_answered_list invoices_list_answer(const call_request *call, uint32_t invoice, uint8_t problem);
__attribute__((warn_unused_result)) bool invoices_commit_tail(ev_out *out, unsigned char *tail, const invoices_texts *texts);
void invoices_answer_list(ev_out *out, const invoices_answered_list *answer);
void invoices_answer_files(ev_out *out, const invoices_answered_files *answer, const invoices_texts *texts);
__attribute__((warn_unused_result)) uint8_t invoices_payment_problem(const invoices_sources *reads, const invoices_payment *payment, int64_t seconds);
__attribute__((warn_unused_result)) bool invoices_emit_payment(ev_out *out, const invoices_payment *payment);

#endif
