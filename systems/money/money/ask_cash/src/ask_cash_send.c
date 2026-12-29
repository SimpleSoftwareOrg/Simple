#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static void ask_cash_copy(unsigned char *tail, core_str_t text) {
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
}

static void ask_cash_too_long(const ask_cash_run *run) {
    core_buf_truncate(run->text, 0);
    ask_cash_put(run->text, "a text is too long. Nothing changed.");
    ask_cash_refuse(run);
}

void ask_cash_send_add(const ask_cash_run *run, const ask_cash_draft *draft) {
    money_ledger_add request = draft->request;
    unsigned char *tail = NULL;
    request.call = *run->call;
    if (!core_narrow_u16(draft->counterparty.len, &request.counterparty_bytes) ||
        !core_narrow_u16(draft->note.len, &request.note_bytes)) {
        ask_cash_too_long(run);
        return;
    }
    request.flags = draft->before_count ? LEDGER_SHARED_FLAG_BEFORE_COUNT : 0u;
    tail = ask_cash_emit_money_ledger_add(run->out, &request, (uint32_t)request.counterparty_bytes + request.note_bytes);
    if (tail == NULL) return;
    ask_cash_copy(tail, draft->counterparty);
    ask_cash_copy(tail + request.counterparty_bytes, draft->note);
    ev_commit(run->out);
}

void ask_cash_send_void(const ask_cash_run *run, const money_ledger_void *request, core_str_t reason) {
    money_ledger_void fixed = *request;
    unsigned char *tail = NULL;
    fixed.call = *run->call;
    if (reason.len > MONEY_REASON_MAX) {
        ask_cash_too_long(run);
        return;
    }
    fixed.reason_bytes = reason.len & UINT8_MAX;
    tail = ask_cash_emit_money_ledger_void(run->out, &fixed, fixed.reason_bytes);
    if (tail == NULL) return;
    ask_cash_copy(tail, reason);
    ev_commit(run->out);
}

void ask_cash_send_count(const ask_cash_run *run, const money_ledger_count *request, core_str_t note) {
    money_ledger_count fixed = *request;
    unsigned char *tail = NULL;
    fixed.call = *run->call;
    if (!core_narrow_u16(note.len, &fixed.note_bytes)) {
        ask_cash_too_long(run);
        return;
    }
    tail = ask_cash_emit_money_ledger_count(run->out, &fixed, fixed.note_bytes);
    if (tail == NULL) return;
    ask_cash_copy(tail, note);
    ev_commit(run->out);
}
