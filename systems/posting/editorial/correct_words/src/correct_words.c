#include <stddef.h>

#include "systems/posting/editorial/correct_words/correct_words.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static const char LIVE_OVER[] = "Not changed: the event is over, so the text online stays as it is.";
static const char LIVE_BEGUN[] = "Not changed: this post is live, and Simple cannot change it on this channel. Correct it there by hand. The event has"
                                 " begun, so no new post goes out.";
static const char GONE_AHEAD[] = "Not changed: a later look did not find this post on the channel. Open the channel and look. If the post is really gone,"
                                 " call withdraw, then edit, approve and schedule: it goes out as a new post.";
static const char GONE_BEGUN[] = "Not changed: a later look did not find this post on the channel, and the event has begun, so no new post goes out."
                                 " If the post is still there, correct it there by hand.";

bool correct_words_is_draftable(uint8_t post_state) {
    return post_state == EDITORIAL_POST_DRAFT || post_state == EDITORIAL_POST_STALE_STATE ||
           post_state == EDITORIAL_POST_REJECTED_STATE || post_state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static uint8_t phase_of(const correct_words_case *item) {
    posting_content_approval found;
    if (item->post.content == NULL || !posting_content_approval_of(item->post.content, item->post.post_id, &found)) return POSTING_PHASE_AHEAD;
    return found.phase;
}

static bool is_typed(const correct_words_case *item) { return item->typed.len > 0u; }

static bool is_left_online(const correct_words_case *item) {
    return item->post.state == EDITORIAL_POST_WITHDRAWN_STATE && is_typed(item);
}

bool correct_words_edit_is_open(const correct_words_case *item) {
    const uint8_t phase = phase_of(item);
    if (is_left_online(item)) return false;
    if (item->message == CORRECT_WORDS_NO_MESSAGE) return correct_words_is_draftable(item->post.state);
    if (phase == POSTING_PHASE_OVER || (item->message == CORRECT_WORDS_GONE && !is_typed(item))) return false;
    if (item->message == CORRECT_WORDS_CHANGEABLE && !is_typed(item)) return true;
    return phase == POSTING_PHASE_AHEAD && correct_words_is_draftable(item->post.state);
}

static void put_typed(posting_view_buf *buf, const correct_words_case *item, uint8_t phase) {
    if (is_left_online(item)) resolve_words_typed_number_left(buf, item->typed);
    else if (phase == POSTING_PHASE_AHEAD) resolve_words_typed_number_edit(buf, item->typed);
    else resolve_words_typed_number_begun(buf, item->typed);
}

void correct_words_why_not(posting_view_buf *buf, const correct_words_case *item) {
    const uint8_t phase = phase_of(item);
    const bool is_online = item->message != CORRECT_WORDS_NO_MESSAGE;
    if (is_online && phase == POSTING_PHASE_OVER) posting_view_buf_cstr(buf, LIVE_OVER);
    else if (is_typed(item)) put_typed(buf, item, phase);
    else if (item->message == CORRECT_WORDS_GONE) posting_view_buf_cstr(buf, phase == POSTING_PHASE_AHEAD ? GONE_AHEAD : GONE_BEGUN);
    else if (is_online && phase != POSTING_PHASE_AHEAD) posting_view_buf_cstr(buf, LIVE_BEGUN);
    else (void)approval_words_closed_for_edit(buf, &item->post);
}
