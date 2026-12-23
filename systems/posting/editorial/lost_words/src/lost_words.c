#include "systems/posting/editorial/lost_words/lost_words.h"

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char *const STALE_WORDS[EDITORIAL_STALE_MAX + 1] = {
    "the approval no longer counts.",
    "the event, a picture or a setting changed after the approval.",
    "the event is no longer in the calendar.",
    "the event was cancelled.",
    "a rule of the plan changed after the approval.",
    "the channel was taken out of use.",
    "a person writes a new text.",
    "its event was no longer published in the calendar after a person had approved it, so Simple stopped this post."
};

static const char HIDDEN_WORDS[] = "its event was hidden in the calendar after a person had approved it, so Simple stopped this post.";
static const char COMPLETED_WORDS[] = "its event was set to completed in the calendar after a person had approved it, so Simple stopped this post.";

static const char *stopped_words(uint8_t why) {
    if (why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return HIDDEN_WORDS;
    return why == POSTING_APPROVAL_EVENT_OVER ? COMPLETED_WORDS : NULL;
}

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
        if (stopped_words(item.why) != NULL) posting_view_buf_cstr(buf, stopped_words(item.why));
        else approval_words_put_why(buf, &item);
        return;
    }
    posting_view_buf_cstr(buf, STALE_WORDS[plan->stale_reason <= EDITORIAL_STALE_MAX ? plan->stale_reason : 0]);
}

static lost_words_step number_step(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_without_number(content, post_id)};
    if (step.pub_id == NULL) return step;
    step.action = "resolve";
    step.todo = "the old post is online, but Simple does not know its number: call resolve, it says how to give the number or how to"
                " send the new text as a new post";
    return step;
}

static lost_words_step match_step(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    return (lost_words_step){.action = "resolve", .pub_id = pub_id,
                             .todo = "a look found a message that may be this post, and Simple does not know whether it is its own: call resolve, it"
                                     " says how to check and what to answer; after that, call show for the next step"};
}

lost_words_step lost_words_settle(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_step step = {.pub_id = posting_content_unclear_pub(content, post_id, 0u)};
    const uint8_t *match = step.pub_id == NULL ? posting_content_open_match(content, post_id) : NULL;
    if (match != NULL) return match_step(match);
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

static const lost_words_step STEPS[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = {.action = "edit", .todo = "look at it with show, then call edit, approve it and schedule it again; or withdraw it"},
    [POST_MOVES_APPROVE] = {.action = "approve", .todo = "look at it with show, then approve it and schedule it again; or withdraw it"},
    [POST_MOVES_SCHEDULE] = {.action = "schedule", .todo = "schedule it again with at=now or a new time; or withdraw it"},
    [POST_MOVES_WRITE_AGAIN] = {.action = "withdraw",
                                .todo = "look at it with show, then withdraw it, call edit, approve it and schedule it again"},
    [POST_MOVES_COMPOSE] = {.action = "withdraw", .todo = "withdraw it; to post it all the same, write it with compose"},
    [POST_MOVES_PUBLISH_EVENT] = {.action = "show",
                                  .todo = "publish the event in the calendar first, then call show again; or withdraw it"},
    [POST_MOVES_WITHDRAW] = {.action = "withdraw", .todo = "nothing can go out for this event any more; call withdraw to close this post"},
    [POST_MOVES_REJECT] = {.action = "reject", .todo = "reject it"},
    [POST_MOVES_REPLACE] = {.action = "withdraw", .todo = "withdraw it, then edit, approve and schedule it"},
    [POST_MOVES_LEAVE] = {.action = "show", .todo = "nothing can go out for this event any more"}
};

static const char REPLACE[] = "this channel cannot change the post that is online; if its text is wrong, call withdraw (if an alert then says that the old"
                              " post is still online, do what it says first), then edit, approve and schedule it: it goes out as a new post";

static const char *const TODO_ONLINE[POST_MOVES_STEPS] = {
    [POST_MOVES_EDIT] = "look at it with show, then call edit, approve it and schedule it again; withdraw would take back the post that is online",
    [POST_MOVES_APPROVE] = "look at it with show, then approve it and schedule it again; or reject it, then the post that is online stays as it is",
    [POST_MOVES_SCHEDULE] = "schedule it again with at=now or a new time; withdraw would take back the post that is online",
    [POST_MOVES_WRITE_AGAIN] = "look at it with show, then withdraw it, which takes back the post that is online, call edit, approve it and schedule it again",
    [POST_MOVES_COMPOSE] = "withdraw it, which takes back the post that is online; to post it all the same, write it with compose",
    [POST_MOVES_PUBLISH_EVENT] = "publish the event in the calendar first, then call show again; withdraw would take back the post that is online",
    [POST_MOVES_WITHDRAW] = "nothing can go out for this event any more; call withdraw to close this post, it also takes back the post that is online",
    [POST_MOVES_REJECT] = "the new text can not go out any more; call reject to close it, then the post that is online stays as it is",
    [POST_MOVES_REPLACE] = REPLACE,
    [POST_MOVES_LEAVE] = "the new text can not go out any more; the post that is online stays as it is, withdraw would take it back"
};

static const char REPLACE_DRAFT[] = "this channel cannot change the post that is online; if its text is right, reject the new one; if it is wrong,"
                                    " call withdraw (if an alert then says that the old post is still online, do what it says first), then edit,"
                                    " approve and schedule it: it goes out as a new post";

lost_words_step lost_words_next(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    const lost_words_step settle = lost_words_settle(content, post_id);
    posting_content_approval found = {0};
    lost_words_step step;
    post_moves_step named;
    if (settle.pub_id != NULL) return settle;
    (void)posting_content_approval_of(content, post_id, &found);
    named = post_moves_named(&found, post_state);
    step = STEPS[named];
    if (!post_moves_is_online(&found)) return step;
    step.todo = named == POST_MOVES_REPLACE && post_state == EDITORIAL_POST_DRAFT ? REPLACE_DRAFT : TODO_ONLINE[named];
    return step;
}
