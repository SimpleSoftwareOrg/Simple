#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static bool posting_ask_can_draft_person(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_REJECTED_STATE || state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static void emit_edit_request(const posting_ask_run *run, const posting_request_edit *input) {
    if (input->given_inline) {
        posting_ask_finish_edit(run, &input->event, input->text.len > 0 ? input->text.ptr : "");
        return;
    }
    (void)posting_ask_emit_edit_blob(run->out, &input->event);
}

static bool edit_has_to_wait(const posting_ask_run *run, const posts_entry *entry) {
    if (posting_ask_refuse_unclear(run, entry->post_id)) return true;
    if (posting_ask_can_draft_person(entry->state)) return posting_ask_refuse_lost_deletion(run, entry->post_id);
    if (posting_ask_refuse_lost_change(run, entry->post_id)) return true;
    posting_ask_refuse(run, entry->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    return true;
}

static void submit_edit_target(const posting_ask_run *run, posting_request_edit *input) {
    editorial_posting_edit_blob *event = &input->event;
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (edit_has_to_wait(run, entry)) return;
    if (entry->revision == UINT32_MAX) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
        return;
    }
    event->revision = entry->revision + 1u;
    emit_edit_request(run, input);
}

void posting_ask_do_edit(const posting_ask_run *run) {
    posting_request_edit input;
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    uint8_t outcome;
    memset(&input, 0, sizeof input);
    input.event.call = *run->call;
    if (!posting_request_read_edit(run->reader, &input, &reason)) {
        outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_OUTCOME_INVALID : POSTING_OUTCOME_REFUSED;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    submit_edit_target(run, &input);
}
