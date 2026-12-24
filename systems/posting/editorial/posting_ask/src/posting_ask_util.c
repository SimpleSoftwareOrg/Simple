#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

void posting_ask_emit_reply(const posting_ask_run *run, const posting_ask_answer_spec *spec) {
    const answer_fact_call asked = {.call = run->call, .action = run->action};
    const editorial_posting_answered answered = answer_fact_answered(&asked, spec);
    const editorial_posting_audited audited = answer_fact_audited(&asked, spec);
    unsigned char *tail;
    tail = posting_ask_emit_posting_answered(run->out, &answered, spec->tail_bytes);
    if (tail == NULL) return;
    if (spec->tail_bytes > 0 && spec->tail != NULL) memcpy(tail, spec->tail, spec->tail_bytes);
    ev_commit(run->out);
    (void)posting_ask_emit_posting_audited(run->out, &audited);
}

void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason) {
    uint8_t audit_outcome = POSTING_AUDIT_REFUSED;
    posting_ask_answer_spec spec;
    if (outcome == POSTING_OUTCOME_NOT_FOUND) audit_outcome = POSTING_AUDIT_NOT_FOUND;
    if (outcome == POSTING_OUTCOME_INVALID) audit_outcome = POSTING_AUDIT_INVALID;
    spec = (posting_ask_answer_spec){.post_id = post_id, .outcome = outcome,
                                     .audit_outcome = audit_outcome, .reason = reason};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_refuse_saying(const posting_ask_run *run, const uint8_t *post_id, uint8_t reason,
                               const posting_view_buf *words) {
    posting_ask_answer_spec spec = {.post_id = post_id, .outcome = POSTING_OUTCOME_REFUSED,
                                    .audit_outcome = POSTING_AUDIT_REFUSED, .reason = reason, .tail = words->data};
    if (words->overflow || !posting_values_narrow_u16(words->used, &spec.tail_bytes)) {
        spec.tail_bytes = 0u;
    }
    posting_ask_emit_reply(run, &spec);
}
