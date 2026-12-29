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

static const char ANSWER_CUT[] = "(cut here: the words have no more room; look at the post with show)\n";

_Static_assert(EDITORIAL_POSTING_TAIL_MAX <= UINT16_MAX, "the length of the words of an answer fits its field");

void posting_ask_take_words(posting_ask_answer_spec *spec, const posting_view_buf *words) {
    posting_view_buf said = *words;
    if (said.whole > 0u) posting_view_buf_end_cut(&said, (core_str_t){ANSWER_CUT, sizeof ANSWER_CUT - 1u});
    spec->tail = said.data;
    if (said.overflow || !posting_values_narrow_u16(said.used, &spec->tail_bytes)) spec->tail_bytes = 0u;
}

void posting_ask_refuse(const posting_ask_run *run, const uint8_t *post_id, uint8_t outcome, uint8_t reason) {
    uint8_t audit_outcome = outcome == POSTING_OUTCOME_NOT_FOUND ? POSTING_AUDIT_NOT_FOUND
                            : outcome == POSTING_OUTCOME_INVALID ? POSTING_AUDIT_INVALID : POSTING_AUDIT_REFUSED;
    posting_ask_answer_spec spec = {.post_id = post_id, .outcome = outcome,
                                    .audit_outcome = audit_outcome, .reason = reason};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_refuse_saying(const posting_ask_run *run, const uint8_t *post_id, uint8_t reason,
                               const posting_view_buf *words) {
    posting_ask_answer_spec spec = {.post_id = post_id, .outcome = POSTING_OUTCOME_REFUSED,
                                    .audit_outcome = POSTING_AUDIT_REFUSED, .reason = reason};
    posting_ask_take_words(&spec, words);
    posting_ask_emit_reply(run, &spec);
}
