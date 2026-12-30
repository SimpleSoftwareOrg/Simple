#include "systems/posting/editorial/approval_words/approval_words.h"

static const char *quiet_state_words(uint8_t state, uint8_t reason) {
    if (state == EDITORIAL_POST_DRAFT) {
        return "Not planned: this post is not approved yet. Call show, then approve with its content_hash; every day left"
               " before the event is a quiet day.";
    }
    if (state == EDITORIAL_POST_STALE_STATE) {
        return "Not planned: the event or the channel changed after this post was written. Call edit, then approve; every"
               " day left before the event is a quiet day.";
    }
    if (state == EDITORIAL_POST_REJECTED_STATE) {
        return "Not planned: this post was rejected. To use it again, call edit, then approve; every day left before the"
               " event is a quiet day.";
    }
    if (state != EDITORIAL_POST_WITHDRAWN_STATE || reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED ||
        reason == EDITORIAL_WITHDRAW_EVENT_REMOVED) {
        return NULL;
    }
    return "Not planned: this post was withdrawn. To use it again, call edit, then approve; every day left before the event"
           " is a quiet day.";
}

void approval_words_say_state(posting_view_buf *buf, uint8_t state, uint8_t reason, bool all_quiet) {
    const char *words = all_quiet ? quiet_state_words(state, reason) : NULL;
    if (words != NULL) posting_view_buf_cstr(buf, words);
    else posting_when_say_state(buf, state, reason);
}

bool approval_words_stays_withdrawn(const approval_words_post *post) {
    return post->state == EDITORIAL_POST_WITHDRAWN_STATE && !approval_words_event_hidden(post) &&
           !approval_words_is_closed_event(post) && posting_content_unclear_pub(post->content, post->post_id, 0u) == NULL;
}

void approval_words_say_schedule_state(posting_view_buf *buf, const approval_words_post *post,
                                       posting_content_approval *found, bool all_quiet) {
    if (post->state == EDITORIAL_POST_DRAFT || approval_words_event_hidden(post)) {
        const approval_words_case said = {.lead = "Not planned: ", .all_quiet = 1u};
        const bool refused = all_quiet ? approval_words_refuse_sending(buf, post, &said, found)
                                       : approval_words_refuse(buf, post, said.lead, found);
        if (refused) return;
    }
    approval_words_say_state(buf, post->state, post->reason, all_quiet);
}
