#include "systems/posting/editorial/lost_words/lost_words.h"

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char *const STALE_WORDS[EDITORIAL_STALE_PERSON_EDITS + 1] = {
    "the approval no longer counts.",
    "the event, a picture or a setting changed after the approval.",
    "the event is no longer in the calendar.",
    "the event was cancelled.",
    "a rule of the plan changed after the approval.",
    "the channel was taken out of use.",
    "a person writes a new text."
};

static bool words_known(const lost_words_plan *plan, posting_content_approval *found) {
    if (!posting_content_approval_of(plan->content, plan->post_id, found)) return false;
    if (found->earlier_why == POSTING_APPROVAL_OK || found->earlier_why >= APPROVAL_WORDS_NOT_HELD) return false;
    if (plan->approved_start_utc != found->event_start_utc) found->written_start_utc = plan->approved_start_utc;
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
    posting_view_buf_cstr(buf, STALE_WORDS[plan->stale_reason <= EDITORIAL_STALE_PERSON_EDITS ? plan->stale_reason : 0]);
}

static lost_words_step number_step(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_without_number(content, post_id)};
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "the old post is online, but Simple does not know its number: call resolve, it says how to give the number or how to"
                " send the new text as a new post";
    return step;
}

lost_words_step lost_words_settle(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_unclear_pub(content, post_id, 0u)};
    if (step.pub_id == NULL) return number_step(content, post_id);
    step.action = "resolve";
    step.todo = "look whether this post is online and call resolve; after that, call edit for the new text and approve it, and schedule it"
                " only if it is not online";
    return step;
}

void lost_words_put_action(posting_view_buf *buf, const lost_words_step *step, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, step->action);
    if (step->pub_id != NULL) posting_view_buf_id(buf, " pub_id=", step->pub_id);
    else posting_view_buf_id(buf, " post_id=", post_id);
}

lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    static const lost_words_step edit = {.action = "edit", .todo = "look at it with show, then call edit, approve it and schedule it again; or withdraw it"};
    static const lost_words_step approve = {.action = "approve", .todo = "look at it with show, then approve it and schedule it again; or withdraw it"};
    static const lost_words_step schedule = {.action = "schedule", .todo = "schedule it again with at=now or a new time; or withdraw it"};
    static const lost_words_step moved = {.action = "withdraw", .todo = "look at it with show, then withdraw it, call edit, approve it and schedule it again"};
    static const lost_words_step withdraw = {.action = "withdraw", .todo = "withdraw it; to post it all the same, write it with compose"};
    const lost_words_step settle = lost_words_settle(content, post_id);
    posting_content_approval found;
    const bool is_known = posting_content_approval_of(content, post_id, &found);
    const bool is_behind = is_known && found.event_why == POSTING_APPROVAL_EVENT_MOVED;
    if (settle.pub_id != NULL) return settle;
    if (post_state == EDITORIAL_POST_DRAFT) return is_behind ? edit : approve;
    if (post_state == EDITORIAL_POST_APPROVED_STATE) return is_behind ? moved : schedule;
    if (!is_known || found.approve_again == 0) return edit;
    return found.route_why == POSTING_APPROVAL_NO_ROUTE ? withdraw : approve;
}
