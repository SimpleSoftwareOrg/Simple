#include "systems/posting/editorial/yes_rows/yes_rows.h"

#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char YES_ROWS_CHANGED[] = "changed";
static const char YES_ROWS_EARLIER[] = "earlier_online";
static const char YES_ROWS_REJECTED[] = "rejected";
static const char YES_ROWS_WITHDRAWN[] = "taken_back";

static const char *const YES_ROWS_STALE_WORDS[EDITORIAL_STALE_PERSON_EDITS + 1] = {
    [EDITORIAL_STALE_EVENT_CHANGED] = "event_changed",
    [EDITORIAL_STALE_EVENT_REMOVED] = "event_removed",
    [EDITORIAL_STALE_EVENT_CANCELLED] = "event_cancelled",
    [EDITORIAL_STALE_RULE_CHANGED] = "rule_changed",
    [EDITORIAL_STALE_CHANNEL_DISABLED] = "channel_disabled",
    [EDITORIAL_STALE_PERSON_EDITS] = "edited"
};

static const char *const YES_ROWS_APPROVAL_WORDS[POSTING_APPROVAL_OLD_CAME + 1] = {
    [POSTING_APPROVAL_NOT_APPROVED] = "not_covered",
    [POSTING_APPROVAL_OLD_FORM] = "old_form",
    [POSTING_APPROVAL_EVENT_GONE] = "event_removed",
    [POSTING_APPROVAL_EVENT_CANCELLED] = "event_cancelled",
    [POSTING_APPROVAL_EVENT_NOT_PUBLIC] = "event_hidden",
    [POSTING_APPROVAL_EVENT_OVER] = "event_over",
    [POSTING_APPROVAL_EVENT_MOVED] = "event_moved",
    [POSTING_APPROVAL_BUTTON_CHANGED] = "button_changed",
    [POSTING_APPROVAL_BUTTON_UNUSABLE] = "button_unusable",
    [POSTING_APPROVAL_CONTENT_CHANGED] = "content_changed",
    [POSTING_APPROVAL_EDIT_ONLY] = "only_a_change",
    [POSTING_APPROVAL_PICTURE_UNUSABLE] = "picture_unusable",
    [POSTING_APPROVAL_PICTURES_OVER] = "too_many_pictures",
    [POSTING_APPROVAL_NO_ROUTE] = "no_route",
    [POSTING_APPROVAL_SETUP_CHANGED] = "setting_changed",
    [POSTING_APPROVAL_OTHER_BRANDS] = "no_brand",
    [POSTING_APPROVAL_EVENT_NO_ROOM] = "no_event_room",
    [POSTING_APPROVAL_EVENT_UNKNOWN] = "event_unknown",
    [POSTING_APPROVAL_UNCLEAR] = "unclear",
    [POSTING_APPROVAL_EVENT_BEGUN] = "event_begun",
    [POSTING_APPROVAL_NO_NUMBER] = "no_number",
    [POSTING_APPROVAL_NO_TEXT] = "no_text",
    [POSTING_APPROVAL_OLD_ONLINE] = "old_online",
    [POSTING_APPROVAL_OLD_CAME] = "old_came"
};

static const char *yes_rows_stale_word(uint8_t reason) {
    if (reason > EDITORIAL_STALE_PERSON_EDITS || YES_ROWS_STALE_WORDS[reason] == NULL) return YES_ROWS_CHANGED;
    return YES_ROWS_STALE_WORDS[reason];
}

static const char *yes_rows_approval_word(uint8_t reason) {
    if (reason > POSTING_APPROVAL_OLD_CAME || YES_ROWS_APPROVAL_WORDS[reason] == NULL) return YES_ROWS_CHANGED;
    return YES_ROWS_APPROVAL_WORDS[reason];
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
    if (facts->approve_again != 0u) return yes_rows_ended_decision(yes_rows_approval_word(facts->approval_why));
    return yes_rows_counts_decision();
}

yes_rows_decision yes_rows_decide(const yes_rows_facts *facts) {
    if (facts == NULL || facts->yes_person == 0u) return yes_rows_none_decision(facts);
    if (facts->state == EDITORIAL_POST_STALE_STATE) return yes_rows_ended_decision(yes_rows_stale_word(facts->reason));
    if (facts->state == EDITORIAL_POST_REJECTED_STATE) return yes_rows_ended_decision(YES_ROWS_REJECTED);
    if (facts->state == EDITORIAL_POST_WITHDRAWN_STATE) return yes_rows_ended_decision(YES_ROWS_WITHDRAWN);
    if (facts->state == EDITORIAL_POST_APPROVED_STATE || facts->state == EDITORIAL_POST_SCHEDULED_STATE) return yes_rows_active(facts);
    return yes_rows_none_decision(facts);
}
