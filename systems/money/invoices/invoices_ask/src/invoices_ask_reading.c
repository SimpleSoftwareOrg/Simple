#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_READING_KEYS = 22, INVOICES_ASK_OUTCOMES = 4, INVOICES_ASK_EXTRACTORS = 2, INVOICES_ASK_TEXTS = 4 };

enum {
    INVOICES_ASK_PART_SUPPLIER = 0,
    INVOICES_ASK_PART_NUMBER = 1,
    INVOICES_ASK_PART_VAT_NO = 2,
    INVOICES_ASK_PART_REASON = 3
};

typedef struct invoices_ask_reading_query {
    uint32_t invoice;
    uint8_t outcome;
    uint8_t reserved[3];
    core_str_t reason;
    invoices_ask_values values;
} invoices_ask_reading_query;

static const char *const invoices_ask_reading_names[INVOICES_ASK_READING_KEYS] = {
    "invoice_id",     "outcome",        "reason",       "supplier_name", "supplier_eik",   "supplier_vat_number",
    "iban",           "bic",            "invoice_number", "issue_date",  "tax_event_date", "due_date",
    "net",            "vat",            "gross",        "currency",      "payment_method", "document_kind",
    "paid_on_document", "confidence",   "needs_review", "extractors"};

static const char *const invoices_ask_outcome_words[INVOICES_ASK_OUTCOMES] = {"read", "unreadable", "not_an_invoice",
                                                                              "skipped"};
static const uint8_t invoices_ask_outcome_values[INVOICES_ASK_OUTCOMES] = {INVOICES_READ, INVOICES_UNREADABLE, INVOICES_NOT_INVOICE,
                                                                           INVOICES_SKIPPED};
static const char *const invoices_ask_extractor_words[INVOICES_ASK_EXTRACTORS] = {"local", "local_and_claude"};
static const args_keys invoices_ask_outcomes = {.names = invoices_ask_outcome_words, .count = INVOICES_ASK_OUTCOMES};
static const args_keys invoices_ask_extractors = {.names = invoices_ask_extractor_words,
                                                  .count = INVOICES_ASK_EXTRACTORS};
static const args_keys invoices_ask_confidence_keys = {.names = invoices_ask_field_names, .count = INVOICES_FIELDS,
                                                       .echo = ARGS_ECHO_QUESTION, .before = "confidence: ",
                                                       .after = " is not a reading field."};
static const args_keys invoices_ask_review_words = {.names = invoices_ask_field_names, .count = INVOICES_FIELDS,
                                                    .echo = ARGS_ECHO_QUESTION, .before = "needs_review: ",
                                                    .after = " is not a reading field."};

static const args_field invoices_ask_outcome_field = {
    .name = "outcome", .missing = "outcome: required.",
    .wrong = "outcome: give read, unreadable, not_an_invoice or skipped."};
static const args_field invoices_ask_reason_field = {.name = "reason",
                                                     .wrong = "reason: give 1 to 160 bytes of text without line breaks.",
                                                     .low = 1, .high = INVOICES_NOTE_MAX};
static const args_field invoices_ask_confidence_field = {
    .name = "confidence",
    .wrong = "confidence: give an object from reading field names to whole numbers from 0 to 100.", .low = 0,
    .high = INVOICES_CONFIDENCE_MAX};
static const args_field invoices_ask_review_field = {.name = "needs_review",
                                                     .wrong = "needs_review: give an array of reading field names."};
static const args_field invoices_ask_extractors_field = {.name = "extractors",
                                                         .wrong = "extractors: give local or local_and_claude."};

static void invoices_ask_outcome(const invoices_ask_run *run, invoices_ask_reading_query *query) {
    argpick_choice choice = {.words = &invoices_ask_outcomes};
    args_rc given = argpick_exact_word(run->reader, &invoices_ask_outcome_field, &choice);
    if (given == ARGS_GIVEN && choice.choice < INVOICES_ASK_OUTCOMES) query->outcome = invoices_ask_outcome_values[choice.choice];
}

static void invoices_ask_reason(const invoices_ask_run *run, invoices_ask_reading_query *query) {
    args_rc given = argtext_printable(run->reader, &invoices_ask_reason_field, &query->reason);
    if (given == ARGS_ABSENT && query->outcome != INVOICES_READ) {
        args_fail(run->reader, "reason: required unless outcome is read.");
    }
}

static bool invoices_ask_read_only(const invoices_ask_run *run, const char *name, bool read_outcome) {
    if (args_failing(run->reader) || args_value(run->reader, name) == NULL) return false;
    if (read_outcome) return true;
    args_fail_named(run->reader, name, ": give reading fields only with outcome read.");
    return false;
}

static bool invoices_ask_percent(int64_t amount, uint8_t *percent) {
    return amount >= 0 && core_narrow_u8((uint64_t)amount, percent);
}

static void invoices_ask_confidence(const invoices_ask_run *run, bool read_outcome, invoices_ask_values *values) {
    argpick_map map = {.keys = &invoices_ask_confidence_keys};
    if (!invoices_ask_read_only(run, invoices_ask_confidence_field.name, read_outcome)) return;
    if (argpick_confidence(run->reader, &invoices_ask_confidence_field, &map) != ARGS_GIVEN) return;
    for (uint32_t index = 0; index < map.used; index++) {
        const argpick_pair *pair = &map.pairs[index];
        if (pair->index >= INVOICES_FIELDS) continue;
        if (!invoices_ask_percent(pair->amount, &values->confidence[pair->index])) {
            args_fail(run->reader, invoices_ask_confidence_field.wrong);
        }
    }
}

static void invoices_ask_review(const invoices_ask_run *run, bool read_outcome, invoices_ask_values *values) {
    argpick_list list = {.words = &invoices_ask_review_words, .most = UINT32_MAX};
    if (!invoices_ask_read_only(run, invoices_ask_review_field.name, read_outcome)) return;
    if (argpick_names(run->reader, &invoices_ask_review_field, &list) != ARGS_GIVEN) return;
    for (uint32_t index = 0; index < list.used; index++) {
        if (list.chosen[index] < INVOICES_FIELDS) values->review |= 1u << list.chosen[index];
    }
}

static void invoices_ask_extractors_of(const invoices_ask_run *run, invoices_ask_values *values) {
    argpick_choice choice = {.words = &invoices_ask_extractors};
    if (argpick_exact_word(run->reader, &invoices_ask_extractors_field, &choice) != ARGS_GIVEN) return;
    if (choice.choice == 1u) values->flags |= INVOICES_FLAG_CLAUDE;
}

static void invoices_ask_reading_values(const invoices_ask_run *run, const invoices_ask_values *values, invoices_submit_reading *request) {
    request->issued_day = values->days[INVOICES_ASK_DAY_ISSUED];
    request->tax_day = values->days[INVOICES_ASK_DAY_TAX];
    request->due_day = values->days[INVOICES_ASK_DAY_DUE];
    request->net_cents = values->cents[INVOICES_ASK_CENTS_NET];
    request->vat_cents = values->cents[INVOICES_ASK_CENTS_VAT];
    request->gross_cents = values->cents[INVOICES_ASK_CENTS_GROSS];
    request->currency = values->currency;
    request->review = invoices_ask_u16(run, values->review);
    request->method = values->method;
    request->flags = values->flags;
    memcpy(request->confidence, values->confidence, sizeof request->confidence);
    if (!invoices_ask_copy_code(request->eik, &request->eik_len, values->words[INVOICES_FIELD_EIK - 1], INVOICES_EIK_MAX) ||
        !invoices_ask_copy_code(request->bic, &request->bic_len, values->words[INVOICES_FIELD_BIC - 1], INVOICES_BIC_MAX) ||
        !invoices_ask_copy_code(request->iban, &request->iban_len, values->words[INVOICES_FIELD_IBAN - 1], INVOICES_IBAN_MAX)) {
        args_fail(run->reader, "");
    }
}

static void invoices_ask_send_reading(const invoices_ask_run *run, const invoices_ask_reading_query *query) {
    const invoices_ask_values *values = &query->values;
    core_str_t parts[INVOICES_ASK_TEXTS] = {values->words[INVOICES_FIELD_SUPPLIER - 1], values->words[INVOICES_FIELD_NUMBER - 1],
                                            values->words[INVOICES_FIELD_VAT_NO - 1], query->reason};
    invoices_submit_reading request = {.call = *run->call, .invoice = query->invoice, .outcome = query->outcome,
                                       .kind = values->kind, 
                                       .supplier_len = invoices_ask_u16(run, parts[INVOICES_ASK_PART_SUPPLIER].len),
                                       .number_len = invoices_ask_u16(run, parts[INVOICES_ASK_PART_NUMBER].len),
                                       .vat_no_len = invoices_ask_u16(run, parts[INVOICES_ASK_PART_VAT_NO].len),
                                       .note_len = invoices_ask_u16(run, parts[INVOICES_ASK_PART_REASON].len)};
    uint32_t tail_bytes = (uint32_t)request.supplier_len + request.number_len + request.vat_no_len + request.note_len;
    invoices_ask_reading_values(run, values, &request);
    if (invoices_ask_settled(run)) return;
    if (query->outcome == INVOICES_READ && request.kind == 0u) request.kind = INVOICES_KIND_INVOICE;
    invoices_ask_commit(run->out, invoices_ask_emit_submit_reading(run->out, &request, tail_bytes), parts,
                        INVOICES_ASK_TEXTS);
}

void invoices_ask_submit_reading(const invoices_ask_run *run) {
    invoices_ask_reading_query query;
    memset(&query, 0, sizeof query);
    if (invoices_ask_keys(run, invoices_ask_reading_names, INVOICES_ASK_READING_KEYS)) {
        invoices_ask_invoice(run, "invoice_id: required.", &query.invoice);
        invoices_ask_outcome(run, &query);
        invoices_ask_reason(run, &query);
        invoices_ask_values_read(run, query.outcome == INVOICES_READ, &query.values);
        invoices_ask_confidence(run, query.outcome == INVOICES_READ, &query.values);
        invoices_ask_review(run, query.outcome == INVOICES_READ, &query.values);
        invoices_ask_extractors_of(run, &query.values);
    }
    invoices_ask_send_reading(run, &query);
}
