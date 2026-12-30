#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_inner.h"

bank_answered_requests payreq_answer_of(const call_request *call, uint8_t outcome) {
    bank_answered_requests answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *call;
    answered.outcome = outcome;
    return answered;
}

void payreq_answer(ev_out *out, bank_answered_requests *answered, const unsigned char *text, uint32_t text_bytes) {
    unsigned char *tail;
    answered->text_bytes = 0;
    if (text != NULL && text_bytes <= BANK_ANSWERED_TEXT_MAX) answered->text_bytes = text_bytes & UINT16_MAX;
    tail = payreq_emit_answered(out, answered, answered->text_bytes);
    if (tail == NULL) return;
    if (answered->text_bytes > 0) memcpy(tail, text, answered->text_bytes);
    ev_commit(out);
}

void payreq_refuse(ev_out *out, bank_answered_requests *answered, payreq_refusal refusal) {
    bank_payreq_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.request = refusal.request;
    rejected.command = refusal.command;
    rejected.reason = refusal.reason;
    if (!payreq_emit_rejected(out, &rejected)) return;
    answered->outcome = BANK_OUTCOME_REFUSED;
    answered->module_reason = refusal.reason;
    payreq_answer(out, answered, NULL, 0);
}

void payreq_refuse_call(ev_out *out, const call_request *call, payreq_refusal refusal) {
    bank_answered_requests answered = payreq_answer_of(call, BANK_OUTCOME_REFUSED);
    payreq_refuse(out, &answered, refusal);
}

void payreq_broken(ev_out *out, const call_request *call) {
    bank_answered_requests answered = payreq_answer_of(call, BANK_OUTCOME_BROKEN);
    answered.refusal = BANK_REFUSAL_NOT_RECORDED;
    payreq_answer(out, &answered, NULL, 0);
}
