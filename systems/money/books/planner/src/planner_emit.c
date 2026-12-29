#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_put_tail(ev_out *out, unsigned char *tail, const char *text, uint32_t bytes) {
    if (tail == NULL) return false;
    if (bytes > 0u) memcpy(tail, text, bytes);
    ev_commit(out);
    return true;
}

static uint32_t planner_tail_bytes(core_str_t text, uint32_t stored) {
    return text.ptr == NULL ? 0u : stored;
}

bool planner_put_member_added(ev_out *out, const books_recon_member_added *event, core_str_t note) {
    uint32_t bytes = planner_tail_bytes(note, event->note_len);
    return planner_put_tail(out, planner_emit_member_added(out, event, bytes), note.ptr, bytes);
}

bool planner_put_dissolved(ev_out *out, const books_recon_dissolved *event, core_str_t reason) {
    uint32_t bytes = planner_tail_bytes(reason, event->reason_len);
    return planner_put_tail(out, planner_emit_dissolved(out, event, bytes), reason.ptr, bytes);
}

bool planner_put_set_payment(ev_out *out, const invoices_set_payment *event, core_str_t note) {
    uint32_t bytes = planner_tail_bytes(note, event->note_len);
    return planner_put_tail(out, planner_emit_set_payment(out, event, bytes), note.ptr, bytes);
}

bool planner_put_answered_match(ev_out *out, const books_answered *event, core_str_t text) {
    uint32_t bytes = planner_tail_bytes(text, event->text_bytes);
    return planner_put_tail(out, planner_emit_answered_match(out, event, bytes), text.ptr, bytes);
}
