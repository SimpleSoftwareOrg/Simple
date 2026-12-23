#include "systems/posting/editorial/lost_words/lost_words.h"

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char *const STALE_WORDS[EDITORIAL_STALE_CHANNEL_DISABLED + 1] = {
    "the approval no longer counts.",
    "the event, a picture or a setting changed after the approval.",
    "the event is no longer in the calendar.",
    "the event was cancelled.",
    "a rule of the plan changed after the approval.",
    "the channel was taken out of use."
};

static bool words_known(const lost_words_plan *plan, posting_content_approval *found) {
    if (!posting_content_approval_of(plan->content, plan->post_id, found)) return false;
    if (found->earlier_why == POSTING_APPROVAL_OK || found->earlier_why >= APPROVAL_WORDS_NOT_HELD) return false;
    found->written_start_utc = plan->approved_start_utc;
    return found->earlier_why != POSTING_APPROVAL_EVENT_MOVED || found->event_start_utc != 0;
}

void lost_words_why(posting_view_buf *buf, const lost_words_plan *plan) {
    posting_content_approval found;
    approval_words_case item = {.content = plan->content, .found = &found};
    if (words_known(plan, &found)) {
        item.why = found.earlier_why;
        approval_words_put_why(buf, &item);
        return;
    }
    posting_view_buf_cstr(buf, STALE_WORDS[plan->stale_reason <= EDITORIAL_STALE_CHANNEL_DISABLED ? plan->stale_reason : 0]);
}

lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    static const lost_words_step edit = {"edit", "look at it with show, then call edit, approve it and schedule it again; or withdraw it"};
    static const lost_words_step approve = {"approve", "look at it with show, then approve it and schedule it again; or withdraw it"};
    static const lost_words_step schedule = {"schedule", "schedule it again with at=now or a new time; or withdraw it"};
    static const lost_words_step withdraw = {"withdraw", "withdraw it; to post it all the same, write it with compose"};
    posting_content_approval found;
    if (post_state == EDITORIAL_POST_DRAFT) return approve;
    if (post_state == EDITORIAL_POST_APPROVED_STATE) return schedule;
    if (!posting_content_approval_of(content, post_id, &found) || found.approve_again == 0) return edit;
    return found.route_why == POSTING_APPROVAL_NO_ROUTE ? withdraw : approve;
}
