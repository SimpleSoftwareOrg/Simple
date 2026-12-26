#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static held_words_event event_of(const posting_content_approval *found) {
    if (found->event_why == POSTING_APPROVAL_EVENT_CANCELLED || found->event_why == POSTING_APPROVAL_EVENT_GONE) return HELD_WORDS_EVENT_CLOSED;
    if (found->event_why == POSTING_APPROVAL_EVENT_OVER || found->phase == POSTING_PHASE_OVER) return HELD_WORDS_EVENT_CLOSED;
    if (found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return HELD_WORDS_EVENT_HIDDEN;
    return found->phase == POSTING_PHASE_AHEAD ? HELD_WORDS_EVENT_AHEAD : HELD_WORDS_EVENT_BEGUN;
}

bool held_words_read(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], held_words_case *item) {
    posting_content_approval found;
    *item = (held_words_case){0};
    if (!posting_content_approval_of(content, post_id, &found)) return false;
    item->text = posting_out_text_of(content, post_id);
    item->event = event_of(&found);
    item->is_approved = item->text.state == EDITORIAL_POST_APPROVED_STATE || item->text.state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
    item->stale_why = found.lost_why;
    item->is_asked = found.older_live == POSTING_CONTENT_LIVE_LEAVING || posting_content_unclear_pub(content, post_id, 0) != NULL ? 1u : 0u;
    item->may_go_out = found.send_why == POSTING_APPROVAL_OK ? 1u : 0u;
    return true;
}

held_words_row held_words_of_post(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    held_words_case item;
    return held_words_read(content, post_id, &item) ? held_words_row_of(&item) : HELD_WORDS_NOTHING;
}

bool held_words_refuse(posting_view_buf *buf, const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                       const char *lead) {
    const held_words_row row = held_words_of_post(content, post_id);
    if (row == HELD_WORDS_NOTHING || row == HELD_WORDS_FREE || row == HELD_WORDS_SEND_REFUSED) return false;
    posting_view_buf_cstr(buf, lead);
    held_words_say(buf, row);
    return true;
}
