#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_refusals/posting_refusals.h"

enum { APPROVE = 1u << POSTING_REFUSALS_APPROVE, PLAN = 1u << POSTING_REFUSALS_PLAN, BOTH = APPROVE | PLAN, WHOLE = 0, LED = 1 };

typedef struct refusal_row {
    const char *start;
    const char *part;
    uint8_t tools;
    uint8_t led;
} refusal_row;

static const char *const LEADS[POSTING_REFUSALS_TOOLS] = {"Not approved: ", "Not planned: "};

static const refusal_row ROWS[POSTING_REFUSALS] = {
    [POSTING_REFUSAL_NOBODY_HAS_APPROVED] = {"nobody has approved", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_POST_WAS_APPROVED] = {"this post was approved before", NULL, BOTH, LED},
    [POSTING_REFUSAL_A_PICTURE_THE_EVENT] = {"a picture, the event's title", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_APPROVAL_WAS_GIVEN] = {"this approval was given to change", NULL, BOTH, LED},
    [POSTING_REFUSAL_NEW_POST_OLDER_MESSAGE] = {"this text was approved as a new post, and an older message", NULL, PLAN, LED},
    [POSTING_REFUSAL_APPROVED_AS_NEW_POST] = {"this text was approved as a new post", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_POST_IS_NOT] = {"this post is not approved yet", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_TEXT_OR_THE] = {"the text or the pictures are not the ones", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_OR_THE] = {"the event or the channel changed after this post was written", NULL, BOTH, LED},
    [POSTING_REFUSAL_AFTER_THIS_POST_WAS] = {"after this post was approved, ", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_IS_NO] = {"the event is no longer in the calendar", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_WAS_CANCELLED] = {"the event was cancelled", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_IS_NOT] = {"the event is not published", NULL, BOTH, LED},
    [POSTING_REFUSAL_HIDDEN_AND_SHOWN_AGAIN] = {"the event was hidden in the calendar after the approval, and", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_WAS_HIDDEN] = {"the event was hidden", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_IS_OVER] = {"the event is over", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_HAS_BEGUN] = {"the event has begun", NULL, BOTH, LED},
    [POSTING_REFUSAL_NOT_SENT_THE_EVENT] = {"not sent: the event has begun", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_WAS_MOVED] = {"the event was moved", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_EVENT_IS_IN] = {"an event of this post is in the calendar, but", NULL, BOTH, LED},
    [POSTING_REFUSAL_POSTING_DOES_NOT_HOLD] = {"posting does not hold this event", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_BUTTON_ADDRESS_CHANGED] = {"the button's address changed", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_BUTTON] = {"the button", NULL, BOTH, LED},
    [POSTING_REFUSAL_NO_RULE_SENDS_THIS] = {"no rule sends this event", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_CHANNEL_HAS_PLACES] = {"this channel has places for", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_CHANNEL_TAKES_ONLY] = {"this channel takes only", NULL, BOTH, LED},
    [POSTING_REFUSAL_TELEGRAM_DOES_NOT_TAKE] = {"Telegram does not take", NULL, BOTH, LED},
    [POSTING_REFUSAL_GOOGLE_DOES_NOT_TAKE] = {"Google does not take", NULL, BOTH, LED},
    [POSTING_REFUSAL_FACEBOOK_DOES_NOT_TAKE] = {"Facebook does not take", NULL, BOTH, LED},
    [POSTING_REFUSAL_INSTAGRAM_DOES_NOT_TAKE] = {"Instagram does not take", NULL, BOTH, LED},
    [POSTING_REFUSAL_A_PICTURE_HAS_NO] = {"a picture has no address", NULL, BOTH, LED},
    [POSTING_REFUSAL_WITH_THIS_CHANNEL_PICTURE] = {"with this channel's picture prefix", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_POST_HAS] = {"the post has ", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_POST_NAMES] = {"the post names ", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_POST_NAMES_NIGHTS_BUT] = {"the post names nights, but ", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_POST_MAY_ALREADY] = {"this post may already be online", NULL, BOTH, LED},
    [POSTING_REFUSAL_SIMPLE_CANNOT_CHANGE_THE] = {"Simple cannot change the post that is online, because its number", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_TEXT_OF_THIS] = {"the text of this post is empty", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_POST_WAS_WITHDRAWN] = {"this post was withdrawn", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_POST_WAS_REJECTED] = {"this post was rejected", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_SERVER_LIST_OF] = {"the server's list of posts is full", NULL, BOTH, LED},
    [POSTING_REFUSAL_CANNOT_CHANGE_THE_POST] = {"this channel cannot change the post that is online", NULL, BOTH, LED},
    [POSTING_REFUSAL_CANNOT_CHANGE_A_POST] = {"this channel cannot change a post that is online", NULL, BOTH, LED},
    [POSTING_REFUSAL_THIS_CHANNEL_CAN_NEITHER] = {"this channel can neither change nor delete", NULL, BOTH, LED},
    [POSTING_REFUSAL_OLD_POST_STILL_ONLINE] = {"the old post was withdrawn and is still online", NULL, BOTH, LED},
    [POSTING_REFUSAL_OLD_POST_NOT_CERTAIN] = {"the old post was withdrawn, and it is not certain", NULL, BOTH, LED},
    [POSTING_REFUSAL_IT_IS_BEING_SENT] = {"it is being sent right now", NULL, BOTH, LED},
    [POSTING_REFUSAL_NOTHING_WAS_SENT_SIMPLE] = {"nothing was sent: Simple has no room", NULL, BOTH, LED},
    [POSTING_REFUSAL_SIMPLE_CHANGES_NOTHING_ONLINE] = {"Simple changes nothing online", NULL, BOTH, LED},
    [POSTING_REFUSAL_A_PERSON_POSTED_THIS] = {"a person posted this by hand", NULL, BOTH, LED},
    [POSTING_REFUSAL_SIMPLE_IS_STILL_LOOKING] = {"Simple is still looking", NULL, PLAN, LED},
    [POSTING_REFUSAL_AN_OLDER_TEXT_WAITS] = {"an older text of this post still waits in its pack", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_NEW_TEXT_CAN] = {"the new text can not go out any more, because the event has begun", NULL, PLAN, LED},
    [POSTING_REFUSAL_THIS_CHANNEL_HAS_ANOTHER] = {"this channel has another destination", NULL, PLAN, LED},
    [POSTING_REFUSAL_THE_CHANGE_DID_NOT] = {"the change did not arrive", NULL, PLAN, LED},
    [POSTING_REFUSAL_AN_OLDER_MESSAGE_OF] = {"an older message of this post is online", NULL, PLAN, LED},
    [POSTING_REFUSAL_NEW_TEXT_EVENT_CHANGED] = {"the new text does not go out any more, because the event changed", NULL, PLAN, LED},
    [POSTING_REFUSAL_NEW_TEXT_EVENT_HIDDEN] = {"the new text does not go out any more, because the event is hidden", NULL, PLAN, LED},
    [POSTING_REFUSAL_NEW_TEXT_EVENT_BEGUN] = {"the new text does not go out any more, because the event has begun", NULL, PLAN, LED},
    [POSTING_REFUSAL_THIS_POST_IS_ONLINE] = {"this post is online with this text", NULL, PLAN, LED},
    [POSTING_REFUSAL_THE_SCHEDULE_DOES_NOT] = {"the schedule does not take this post", NULL, BOTH, LED},
    [POSTING_REFUSAL_THE_SERVER_DOES_NOT] = {"the server does not know the time", NULL, PLAN, LED},
    [POSTING_REFUSAL_THE_VENUE_TIME_ZONE] = {"the venue's time zone is not set", NULL, PLAN, LED},
    [POSTING_REFUSAL_THIS_HOUR_DOES_NOT] = {"this hour does not exist", NULL, PLAN, LED},
    [POSTING_REFUSAL_THIS_HOUR_COMES_TWICE] = {"this hour comes twice", NULL, PLAN, LED},
    [POSTING_REFUSAL_WHAT_THIS_POST_IS] = {"what this post is about ", NULL, PLAN, LED},
    [POSTING_REFUSAL_THE_RHYTHM_OF] = {"the rhythm of ", NULL, PLAN, LED},
    [POSTING_REFUSAL_PASSED_MORE_THAN] = {"", " passed more than ", PLAN, LED},
    [POSTING_REFUSAL_IS_ALREADY_OVER] = {"", " is already over.", PLAN, LED},
    [POSTING_REFUSAL_IS_A_QUIET_DAY] = {"", " is a quiet day for ", PLAN, LED},
    [POSTING_REFUSAL_ALREADY_HAS] = {"", " already has ", PLAN, LED},
    [POSTING_REFUSAL_HAS_NO_RHYTHM] = {"", " has no rhythm", PLAN, LED},
    [POSTING_REFUSAL_HAS_TOO_MANY_PLANNED] = {"", " has too many planned posts", PLAN, LED},
    [POSTING_REFUSAL_REFUSED_ONLY_AN_ACTIVE] = {"Refused: only an active person", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_YOU_DO_NOT] = {"Refused: you do not have permission", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_ONLY_A_PERSON] = {"Refused: only a person with the approver right", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THIS_TOOL_IS] = {"Refused: this tool is not in the version", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_FAILED_THE_POSTING_TOOL] = {"Failed: the posting tool is not available", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_INVALID_ARGUMENT] = {"Refused: invalid argument.", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_INVALID_BLOB] = {"Refused: invalid blob", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_TEXT_BLOB] = {"Refused: text blob", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_INVALID_PERIOD] = {"Refused: invalid period", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_AT_MOST_64] = {"Refused: at most 64", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_EVERY_POST_IN] = {"Refused: every post in the period", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_POST_EVENT_START] = {"Refused: post event start", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_GIVE_AT_OR] = {"Refused: give at or due_utc", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_CHANNEL_MUST_BE] = {"channel must be", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOT_FOUND_NO_POST] = {"Not found: no post", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_CONTENT_HASH_DOES] = {"Refused: content hash does not match", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_EVENT_OR] = {"Refused: the event or a setting changed", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_DESTINATION_CHANGED] = {"Refused: the destination changed", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_RULE_FOR] = {"Refused: the rule for this channel", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THIS_POST_WOULD] = {"Refused: this post would now go out on", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_NO_FREE_TIME] = {"Refused: no free time", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_POST_TEXT_CONTAINS] = {"Refused: post text contains", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_TEXT_CONTAINS] = {"Refused: the text contains", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_POST_TEXT_IS] = {"Refused: post text is not valid", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_TEXT_HAS] = {"Refused: the text has a sign", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_TEXT_IS] = {"Refused: the text is missing", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_TEXT_EXCEEDS] = {"text exceeds", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_ITS_TEXT_IS_LONGER] = {"Refused: its text is longer than the channel takes", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_DESK] = {"Refused: desk", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_POST_CANNOT] = {"Refused: the post cannot go out at this time", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REQUEST_VIOLATES_AN_EDITORIAL] = {"request violates an editorial rule", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_POST_HAS] = {"Refused: the post has fewer pictures", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THIS_POST_HAS] = {"Refused: this post has ", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_TOO_MANY_IMAGES] = {"too many images", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_THE_POST_MAY] = {"Refused: the post may not go out as it was written", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_AN_EARLIER_SENDING] = {"Refused: an earlier sending", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOTHING_WAS_CHANGED_THIS] = {"Nothing was changed: this post is approved already", NULL, APPROVE, WHOLE},
    [POSTING_REFUSAL_REFUSED_THIS_DRAFT_IS] = {"Refused: this draft is stale", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_TRANSITION_IS_NOT_ALLOWED] = {"transition is not allowed", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_SOURCE_EVENT_HAS_A] = {"source event has a cut field", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_POSTS_LIST_IS_FULL] = {"posts list is full", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_REFUSED_AT_MUST_BE] = {"Refused: at must be a real date", NULL, PLAN, WHOLE},
    [POSTING_REFUSAL_NOTHING_CHANGED_THIS_POST] = {"Nothing changed: this post was already handed over", NULL, PLAN, WHOLE},
    [POSTING_REFUSAL_NOT_CHANGED_THIS_POST] = {"Not changed: this post is live", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOT_CHANGED_THE_MESSAGE] = {"Not changed: the message of this withdrawn post", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOT_CHANGED_A_LATER] = {"Not changed: a later look did not find", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOT_CHANGED_THE_EVENT] = {"Not changed: the event is over", NULL, BOTH, WHOLE},
    [POSTING_REFUSAL_NOT_CHANGED_THE_LAST] = {"Not changed: the last change of this post may already be online", NULL, BOTH, WHOLE},
};

uint32_t posting_refusals_count(void) {
    return POSTING_REFUSALS;
}

posting_refusal posting_refusals_at(uint8_t tool, uint32_t index) {
    const posting_refusal none = {NULL, NULL, NULL};
    if (tool >= POSTING_REFUSALS_TOOLS || index >= POSTING_REFUSALS || (ROWS[index].tools & (1u << tool)) == 0u) return none;
    return (posting_refusal){ROWS[index].led == LED ? LEADS[tool] : "", ROWS[index].start, ROWS[index].part};
}

static bool begins(core_str_t text, size_t offset, const char *start) {
    size_t length = strlen(start);
    return offset + length <= text.len && memcmp(text.ptr + offset, start, length) == 0;
}

static bool holds(core_str_t text, const char *part) {
    if (part == NULL) return true;
    for (size_t offset = 0; offset + strlen(part) <= text.len; offset++) {
        if (begins(text, offset, part)) return true;
    }
    return false;
}

static size_t fit_of(core_str_t text, posting_refusal row) {
    if (row.start == NULL || !begins(text, 0, row.lead) || !begins(text, strlen(row.lead), row.start)) return 0;
    return holds(text, row.part) ? strlen(row.lead) + strlen(row.start) : 0;
}

uint32_t posting_refusals_find(uint8_t tool, core_str_t text) {
    uint32_t found = POSTING_REFUSALS;
    size_t longest = 0;
    for (uint32_t index = 0; text.ptr != NULL && index < POSTING_REFUSALS; index++) {
        size_t length = fit_of(text, posting_refusals_at(tool, index));
        if (length <= longest) continue;
        longest = length;
        found = index;
    }
    return found;
}
