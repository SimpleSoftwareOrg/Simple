#include "systems/posting/editorial/yes_rows/yes_rows.h"

#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char YES_ROWS_CHANGED[] = "something about it changed after it";
static const char YES_ROWS_EARLIER[] = "an earlier text of it may be online";
static const char YES_ROWS_REJECTED[] = "the post was rejected after it";
static const char YES_ROWS_WITHDRAWN[] = "the post was taken back after it";

static const char *const YES_ROWS_STALE_CLAUSES[EDITORIAL_STALE_PERSON_EDITS + 1] = {
    [EDITORIAL_STALE_EVENT_CHANGED] = "the event changed after it",
    [EDITORIAL_STALE_EVENT_REMOVED] = "the event was removed after it",
    [EDITORIAL_STALE_EVENT_CANCELLED] = "the event was cancelled after it",
    [EDITORIAL_STALE_RULE_CHANGED] = "a rule for it changed after it",
    [EDITORIAL_STALE_CHANNEL_DISABLED] = "its channel was disabled after it",
    [EDITORIAL_STALE_PERSON_EDITS] = "a person edited it after it"
};

static const char *const YES_ROWS_APPROVAL_CLAUSES[POSTING_APPROVAL_OLD_CAME + 1] = {
    [POSTING_APPROVAL_NOT_APPROVED] = "the approval did not cover it",
    [POSTING_APPROVAL_OLD_FORM] = "the approval was in an old form",
    [POSTING_APPROVAL_EVENT_GONE] = "the event was removed after it",
    [POSTING_APPROVAL_EVENT_CANCELLED] = "the event was cancelled after it",
    [POSTING_APPROVAL_EVENT_NOT_PUBLIC] = "the event was hidden after it",
    [POSTING_APPROVAL_EVENT_OVER] = "the event ended after it",
    [POSTING_APPROVAL_EVENT_MOVED] = "the event moved after it",
    [POSTING_APPROVAL_BUTTON_CHANGED] = "the button's address changed after it",
    [POSTING_APPROVAL_BUTTON_UNUSABLE] = "the button has no usable address",
    [POSTING_APPROVAL_CONTENT_CHANGED] = "the text or a picture changed after it",
    [POSTING_APPROVAL_EDIT_ONLY] = "the approval was only for a change",
    [POSTING_APPROVAL_PICTURE_UNUSABLE] = "a picture has no usable address",
    [POSTING_APPROVAL_PICTURES_OVER] = "there are more pictures than the channel takes",
    [POSTING_APPROVAL_NO_ROUTE] = "no rule sends the post there now",
    [POSTING_APPROVAL_SETUP_CHANGED] = "a setting of the post or its week changed after it",
    [POSTING_APPROVAL_OTHER_BRANDS] = "the channel has no place for its brand now",
    [POSTING_APPROVAL_EVENT_NO_ROOM] = "posting has no room for its event now",
    [POSTING_APPROVAL_EVENT_UNKNOWN] = "posting does not hold its event now",
    [POSTING_APPROVAL_UNCLEAR] = "it is not known whether the post is online",
    [POSTING_APPROVAL_EVENT_BEGUN] = "the event has begun after it",
    [POSTING_APPROVAL_NO_NUMBER] = "the number of its message is not known",
    [POSTING_APPROVAL_NO_TEXT] = "the post has no text",
    [POSTING_APPROVAL_OLD_ONLINE] = "an older message of the post is online",
    [POSTING_APPROVAL_OLD_CAME] = "an older message of the post came online after it"
};

static const char *yes_rows_stale_clause(uint8_t reason) {
    if (reason > EDITORIAL_STALE_PERSON_EDITS || YES_ROWS_STALE_CLAUSES[reason] == NULL) return YES_ROWS_CHANGED;
    return YES_ROWS_STALE_CLAUSES[reason];
}

static const char *yes_rows_approval_clause(uint8_t reason) {
    if (reason > POSTING_APPROVAL_OLD_CAME || YES_ROWS_APPROVAL_CLAUSES[reason] == NULL) return YES_ROWS_CHANGED;
    return YES_ROWS_APPROVAL_CLAUSES[reason];
}

static yes_rows_decision yes_rows_none_decision(const yes_rows_facts *facts) {
    return (yes_rows_decision){.why = facts != NULL && facts->earlier_out != 0u ? YES_ROWS_EARLIER : NULL, .yes = YES_ROWS_NONE};
}

static yes_rows_decision yes_rows_counts_decision(void) {
    return (yes_rows_decision){.why = NULL, .yes = YES_ROWS_COUNTS};
}

static yes_rows_decision yes_rows_ended_decision(const char *why) {
    return (yes_rows_decision){.why = why, .yes = YES_ROWS_ENDED};
}

static yes_rows_decision yes_rows_active(const yes_rows_facts *facts) {
    if (facts->online_approved != 0u) return yes_rows_counts_decision();
    if (facts->approve_again != 0u) return yes_rows_ended_decision(yes_rows_approval_clause(facts->approval_why));
    return yes_rows_counts_decision();
}

yes_rows_decision yes_rows_decide(const yes_rows_facts *facts) {
    if (facts == NULL || facts->yes_person == 0u) return yes_rows_none_decision(facts);
    if (facts->state == EDITORIAL_POST_STALE_STATE) return yes_rows_ended_decision(yes_rows_stale_clause(facts->reason));
    if (facts->state == EDITORIAL_POST_REJECTED_STATE) return yes_rows_ended_decision(YES_ROWS_REJECTED);
    if (facts->state == EDITORIAL_POST_WITHDRAWN_STATE) return yes_rows_ended_decision(YES_ROWS_WITHDRAWN);
    if (facts->state == EDITORIAL_POST_APPROVED_STATE || facts->state == EDITORIAL_POST_SCHEDULED_STATE) return yes_rows_active(facts);
    return yes_rows_none_decision(facts);
}
