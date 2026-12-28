#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

bool posting_ask_names_refused(const posting_ask_run *run, const posts_entry *entry, const posting_request_edit *input) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const named_nights_ask ask = {.content = run->facts.content, .week = &run->facts.alerts->week, .post_id = entry->post_id,
                                  .event_id = entry->event_id, .now_utc = run->now_us / 1000000};
    if (!named_nights_unread(&words, input->events, input->given_inline, &run->scratch->names) &&
        !named_nights_refused(&words, &ask, &run->scratch->names)) return false;
    posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_ARGS, &words);
    return true;
}
