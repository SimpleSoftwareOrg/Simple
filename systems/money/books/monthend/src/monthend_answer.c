#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/books/monthend/src/monthend_glue.h"

static unsigned char *reserve_answer(ev_out *out, const monthend_asked *asked, const books_answered *answered) {
    if (asked->answer_kind == BOOKS_ANSWERED_PNL) return monthend_emit_books_answered_pnl(out, answered, answered->text_bytes);
    return monthend_emit_books_answered_status(out, answered, answered->text_bytes);
}

bool monthend_answer(ev_out *out, const monthend_asked *asked, const books_answered *answered) {
    books_answered complete = *answered;
    unsigned char *tail;
    complete.call = *asked->call;
    complete.month_day = asked->month_day >= 0 && asked->month_day <= BOOKS_DAY_MAX ? asked->month_day : 0;
    if (!core_narrow_u16(asked->text.len, &complete.text_bytes)) return false;
    tail = reserve_answer(out, asked, &complete);
    if (tail == NULL) return false;
    if (complete.text_bytes > 0u) memcpy(tail, asked->text.bytes, complete.text_bytes);
    ev_commit(out);
    return true;
}

bool monthend_refuse(ev_out *out, const monthend_asked *asked, books_answered *answered, uint8_t reason) {
    books_monthend_rejected rejected = monthend_rejected_of(asked->request, asked->month_day, reason, asked->item);
    if (!monthend_emit_books_monthend_rejected(out, &rejected)) return false;
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->reason = reason;
    return monthend_answer(out, asked, answered);
}
