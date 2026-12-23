#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void answer_page(const posting_ask_run *run) {
    posting_request_page page = {0};
    posting_ask_answer_spec spec;
    if (!posting_request_read_page(run->reader, &page)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    spec = (posting_ask_answer_spec){.revision = page.offset, .count = page.limit,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_waiting(const posting_ask_run *run) {
    answer_page(run);
}

void posting_ask_do_show(const posting_ask_run *run) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    posting_ask_answer_spec spec;
    if (!posting_request_read_post(run->reader, post_id)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    entry = posts_find(run->facts.posts, post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    spec = (posting_ask_answer_spec){.post_id = entry->post_id, .event_id = entry->event_id,
                                     .revision = entry->revision, .outcome = POSTING_OUTCOME_OK,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED, .has_blob = 1u};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_where(const posting_ask_run *run) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    size_t found;
    uint16_t shown = 0;
    posting_ask_answer_spec spec;
    if (!posting_request_read_event(run->reader, event_id)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    found = posts_for_event(run->facts.posts, event_id, NULL, 0);
    if (found == 0) { posting_ask_refuse(run, NULL, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_EVENT_NOT_FOUND); return; }
    if (!posting_values_narrow_u16(found > UINT16_MAX ? UINT16_MAX : found, &shown)) return;
    spec = (posting_ask_answer_spec){.event_id = event_id, .count = shown,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_alerts(const posting_ask_run *run) {
    answer_page(run);
}

void posting_ask_do_waiting_all(const posting_ask_run *run) {
    posting_ask_answer_spec spec;
    if (!posting_request_read_nothing(run->reader)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    spec = (posting_ask_answer_spec){.outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}
