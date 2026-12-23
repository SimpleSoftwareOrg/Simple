#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

void posting_ask_do_clear(const posting_ask_run *run) {
    editorial_desk_cleared event = {0};
    posting_request_clear asked = {0};
    posting_ask_answer_spec spec;
    if (!posting_request_read_clear(run->reader, &asked)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    event.person = run->call->ticket.person;
    event.site_id = asked.site_id;
    event.reason = asked.reason;
    if (!posting_ask_emit_desk_cleared(run->out, &event)) return;
    spec = (posting_ask_answer_spec){.revision = asked.site_id, .count = asked.reason, .outcome = POSTING_OUTCOME_OK,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}
