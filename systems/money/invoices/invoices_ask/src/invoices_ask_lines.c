#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { LINE_BYTES = sizeof(invoices_line), SUBMIT_KEYS = 2 };

static const char *const submit_names[SUBMIT_KEYS] = {"invoice_id", "lines"};
static const char *const get_names[1] = {"invoice_id"};
static const char invoice_required[] = "invoice_id: required.";

static invoices_line *read_lines(const invoices_ask_run *run, uint16_t *count) {
    const json_value_t *list = args_value(run->reader, "lines");
    invoices_line *lines = NULL;
    if (args_failing(run->reader)) return NULL;
    if (list == NULL) {
        args_fail(run->reader, "lines: required.");
    } else if (json_type(list) != JSON_ARRAY || json_len(list) > INVOICES_LINES_MAX) {
        args_fail(run->reader, "lines: give a list of at most 256 lines.");
    } else {
        lines = core_arena_alloc(run->arena, (size_t)INVOICES_LINES_MAX * LINE_BYTES, _Alignof(invoices_line));
    }
    for (uint32_t index = 0; lines != NULL && index < json_len(list) && !args_failing(run->reader); index++) {
        invoices_ask_read_line(run, json_at(list, index), index, &lines[index]);
        (*count)++;
    }
    return lines;
}

static void send_lines(const invoices_ask_run *run, uint32_t invoice, const invoices_line *lines, uint16_t count) {
    invoices_submit_lines request;
    unsigned char *tail = NULL;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    request.invoice = invoice;
    request.count = count;
    tail = invoices_ask_emit_lines_submit(run->out, &request, (uint32_t)count * LINE_BYTES);
    if (tail == NULL) return;
    if (count > 0u) memcpy(tail, lines, (size_t)count * LINE_BYTES);
    ev_commit(run->out);
}

void invoices_ask_submit_lines(const invoices_ask_run *run) {
    uint32_t invoice = 0;
    uint16_t count = 0;
    const invoices_line *lines = NULL;
    if (invoices_ask_keys(run, submit_names, SUBMIT_KEYS)) {
        invoices_ask_invoice(run, invoice_required, &invoice);
        lines = read_lines(run, &count);
        if (lines == NULL && !args_failing(run->reader)) args_fail(run->reader, "");
    }
    if (invoices_ask_settled(run)) return;
    send_lines(run, invoice, lines, count);
}

void invoices_ask_get_lines(const invoices_ask_run *run) {
    invoices_answered_lines answered;
    uint32_t invoice = 0;
    if (invoices_ask_keys(run, get_names, 1)) invoices_ask_invoice(run, invoice_required, &invoice);
    if (invoices_ask_settled(run)) return;
    memset(&answered, 0, sizeof answered);
    answered.call = *run->call;
    answered.invoice = invoice;
    answered.outcome = INVOICES_OUTCOME_READ;
    invoices_ask_commit(run->out, invoices_ask_emit_lines_answer(run->out, &answered, 0), NULL, 0);
}
