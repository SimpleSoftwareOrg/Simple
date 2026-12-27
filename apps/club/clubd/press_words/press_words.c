#include "apps/club/clubd/press_words/press_words.h"

#include <stddef.h>
#include <string.h>

#include "systems/front/system/front_press.h"

typedef struct press_words_entry {
    const char *start;
    const char *words;
} press_words_entry;

typedef struct press_words_action {
    uint16_t family;
    uint16_t action;
    uint32_t count;
    const press_words_entry *entries;
    const char *done;
    const char *refused;
    const char *waits;
    const char *unknown;
} press_words_action;

static const char OPEN[] = "Still at work. Wait a moment.";
static const char POST_WAITS[] = "On its way. Look at the post.";
static const char POST_UNKNOWN[] = "Not known whether it was done. Look at the post.";
static const char ARTICLE_WAITS[] = "On its way. Look at the article.";
static const char ARTICLE_UNKNOWN[] = "Not known whether it was done. Look at the article.";
static const char NOTICE_WAITS[] = "On its way. Look at the notice.";
static const char NOTICE_UNKNOWN[] = "Not known whether it was done. Look at the notice.";

static const char READ_RELOAD[] = "Not marked as read. Load the page again.";
static const char READ_LATER[] = "Not marked as read: the articles are not available now. Try again later.";
static const char READ_MAY_NOT[] = "Not marked as read: you may not read these articles.";
static const char READ_OWNERS[] = "Not marked as read: this article is for owners only.";
static const char READ_GONE[] = "Not marked as read: the article is not there any more.";
static const char READ_NEWER[] = "Not marked as read: the article has changed. Read the new version, then mark it.";
static const char READ_NO_ROOM[] = "Not marked as read: there is no room for more read marks. Tell an owner.";

static const press_words_entry read_words[] = {
    {"Refused: the arguments must be", READ_RELOAD},
    {"article is required", READ_RELOAD},
    {"article must be", READ_RELOAD},
    {"version must be", READ_RELOAD},
    {"unknown argument", READ_RELOAD},
    {"Failed: the know-how base is not available", READ_LATER},
    {"Refused: the know-how base is for staff and owners", READ_MAY_NOT},
    {"Refused: only owners", READ_OWNERS},
    {"Not found: there is no know-how article", READ_GONE},
    {"Refused: version ", READ_NEWER},
    {"Refused: read marks are kept for", READ_NO_ROOM},
    {"Failed: the read marks are full", READ_NO_ROOM},
};

static const char APPROVE_MAY_NOT[] = "Not approved: you may not approve posts.";
static const char APPROVE_NO_POSTING[] = "Not approved: posting is not available now. Try again later.";
static const char APPROVE_RELOAD[] = "Not approved. Load the page again.";
static const char APPROVE_GONE[] = "Not approved: the post is not there any more.";
static const char APPROVE_CHANGED[] = "Not approved: something changed. Look at the post and approve it again.";
static const char APPROVE_WHERE[] = "Not approved: where or how it goes out has changed. Look at the post again.";
static const char APPROVE_DAY[] = "Not approved: the day it would go out has changed. Look at the post again.";
static const char APPROVE_NO_TIME[] = "Not approved: there is no free time for it.";
static const char APPROVE_BAD_WORD[] = "Not approved: the text has a word or a price that is not allowed.";
static const char APPROVE_BAD_SIGN[] = "Not approved: the text has a sign that cannot be sent. Correct the text.";
static const char APPROVE_NO_TEXT[] = "Not approved: the post has no text.";
static const char APPROVE_TOO_LONG[] = "Not approved: the text is too long.";
static const char APPROVE_BY_DESK[] = "Not approved: this post cannot be typed in by hand as it is.";
static const char APPROVE_NOT_NOW[] = "Not approved: it cannot go out at this time.";
static const char APPROVE_PICTURES[] = "Not approved: the number of pictures does not fit. Change the pictures.";
static const char APPROVE_PICTURE_FORM[] = "Not approved: this channel does not take one of the pictures.";
static const char APPROVE_AS_WRITTEN[] = "Not approved: this post may not go out as it is written.";
static const char APPROVE_SETTLE[] = "Not approved: this post may already be online. Settle that first.";
static const char APPROVE_ALREADY[] = "This post is approved already.";
static const char APPROVE_WITHDRAWN[] = "Not approved: this post was withdrawn.";
static const char APPROVE_REJECTED[] = "Not approved: this post was rejected.";
static const char APPROVE_STALE[] = "Not approved: a newer text is needed. Look at the post.";
static const char APPROVE_NOT_DRAFT[] = "Not approved: the post is no longer waiting for approval.";
static const char APPROVE_CUT[] = "Not approved: a part of the event is cut off. Correct the event in the calendar.";
static const char APPROVE_FULL[] = "Not approved: the list of posts is full. Tell an owner.";
static const char APPROVE_EVENT_GONE[] = "Not approved: the event is no longer in the calendar.";
static const char APPROVE_CANCELLED[] = "Not approved: the event was cancelled.";
static const char APPROVE_HIDDEN[] = "Not approved: the event is not published in the calendar.";
static const char APPROVE_OVER[] = "Not approved: the event is over.";
static const char APPROVE_BEGUN[] = "Not approved: the event has begun.";
static const char APPROVE_MOVED[] = "Not approved: the event was moved after this was written.";
static const char APPROVE_NOT_KNOWN_EVENT[] = "Not approved: posting does not have the event of this post.";
static const char APPROVE_BUTTON[] = "Not approved: the address of the button is not right.";
static const char APPROVE_NO_ROUTE[] = "Not approved: this channel is not set for this event.";
static const char APPROVE_NO_PLACE[] = "Not approved: this channel has no place for this brand. Tell an owner.";
static const char APPROVE_OLD_ONLINE[] = "Not approved: an older post is still online and cannot be changed.";
static const char APPROVE_BEING_SENT[] = "It is being sent right now. Wait a minute, then look at the post.";
static const char APPROVE_NO_ROOM[] = "Not approved: there is no room for another message. Tell an owner.";
static const char APPROVE_BY_HAND[] = "Not approved: a person has to change the post where it is online.";

static const press_words_entry approve_words[] = {
    {"Refused: only an active person", APPROVE_MAY_NOT},
    {"Refused: you do not have permission", APPROVE_MAY_NOT},
    {"Refused: only a person with the approver right", APPROVE_MAY_NOT},
    {"Refused: this tool is not in the version", APPROVE_NO_POSTING},
    {"Failed: the posting tool is not available", APPROVE_NO_POSTING},
    {"Refused: invalid argument.", APPROVE_RELOAD},
    {"Refused: invalid blob", APPROVE_RELOAD},
    {"Refused: text blob", APPROVE_RELOAD},
    {"Refused: invalid period", APPROVE_RELOAD},
    {"Refused: at most 64", APPROVE_RELOAD},
    {"Refused: every post in the period", APPROVE_RELOAD},
    {"Refused: post event start", APPROVE_RELOAD},
    {"channel must be", APPROVE_RELOAD},
    {"Not found: no post", APPROVE_GONE},
    {"Refused: content hash does not match", APPROVE_CHANGED},
    {"Refused: the event or a setting changed", APPROVE_CHANGED},
    {"Not approved: a picture, the event's title", APPROVE_CHANGED},
    {"Not approved: this approval was given to change", APPROVE_CHANGED},
    {"Not approved: this post was approved before", APPROVE_CHANGED},
    {"Not approved: nobody has approved", APPROVE_CHANGED},
    {"Not approved: this text was approved as a new post", APPROVE_CHANGED},
    {"Refused: the destination changed", APPROVE_WHERE},
    {"Refused: the rule for this channel", APPROVE_WHERE},
    {"Not approved: after this post was approved, ", APPROVE_WHERE},
    {"Refused: this post would now go out on", APPROVE_DAY},
    {"Refused: no free time", APPROVE_NO_TIME},
    {"Refused: post text contains", APPROVE_BAD_WORD},
    {"Refused: the text contains", APPROVE_BAD_WORD},
    {"Refused: post text is not valid", APPROVE_BAD_SIGN},
    {"Refused: the text has a sign", APPROVE_BAD_SIGN},
    {"Refused: the text is missing", APPROVE_NO_TEXT},
    {"Not approved: the text of this post is empty", APPROVE_NO_TEXT},
    {"text exceeds", APPROVE_TOO_LONG},
    {"Refused: desk", APPROVE_BY_DESK},
    {"Refused: the post cannot go out at this time", APPROVE_NOT_NOW},
    {"request violates an editorial rule", APPROVE_NOT_NOW},
    {"unknown rejection reason", APPROVE_NOT_NOW},
    {"Refused: the post has fewer pictures", APPROVE_PICTURES},
    {"Refused: this post has ", APPROVE_PICTURES},
    {"Not approved: the post has ", APPROVE_PICTURES},
    {"too many images", APPROVE_PICTURES},
    {"Not approved: this channel takes only", APPROVE_PICTURE_FORM},
    {"Not approved: Telegram does not take", APPROVE_PICTURE_FORM},
    {"Not approved: Google does not take", APPROVE_PICTURE_FORM},
    {"Not approved: Facebook does not take", APPROVE_PICTURE_FORM},
    {"Not approved: Instagram does not take", APPROVE_PICTURE_FORM},
    {"Not approved: a picture has no address", APPROVE_PICTURE_FORM},
    {"Not approved: with this channel's picture prefix", APPROVE_PICTURE_FORM},
    {"Refused: the post may not go out as it was written", APPROVE_AS_WRITTEN},
    {"Refused: an earlier sending", APPROVE_SETTLE},
    {"Not approved: this post may already be online", APPROVE_SETTLE},
    {"Not approved: Simple cannot change the post that is online, because its number", APPROVE_SETTLE},
    {"Nothing was changed: this post is approved already", APPROVE_ALREADY},
    {"Not approved: this post was withdrawn", APPROVE_WITHDRAWN},
    {"Not approved: this post was rejected", APPROVE_REJECTED},
    {"Refused: this draft is stale", APPROVE_STALE},
    {"transition is not allowed", APPROVE_NOT_DRAFT},
    {"source event has a cut field", APPROVE_CUT},
    {"posts list is full", APPROVE_FULL},
    {"Not approved: the server's list of posts is full", APPROVE_FULL},
    {"Not approved: the event is no longer in the calendar", APPROVE_EVENT_GONE},
    {"Not approved: the event was cancelled", APPROVE_CANCELLED},
    {"Not approved: the event is not published", APPROVE_HIDDEN},
    {"Not approved: the event was hidden", APPROVE_HIDDEN},
    {"Not approved: the event is over", APPROVE_OVER},
    {"Not approved: the event has begun", APPROVE_BEGUN},
    {"Not approved: the event was moved", APPROVE_MOVED},
    {"Not approved: the event is in the calendar, but", APPROVE_NOT_KNOWN_EVENT},
    {"Not approved: posting does not hold this event", APPROVE_NOT_KNOWN_EVENT},
    {"Not approved: the button", APPROVE_BUTTON},
    {"Not approved: no rule sends this event", APPROVE_NO_ROUTE},
    {"Not approved: this channel has places for", APPROVE_NO_PLACE},
    {"Not approved: this channel cannot change the post that is online", APPROVE_OLD_ONLINE},
    {"Not approved: the old post was withdrawn", APPROVE_OLD_ONLINE},
    {"Not approved: it is being sent right now", APPROVE_BEING_SENT},
    {"Not approved: nothing was sent", APPROVE_NO_ROOM},
    {"Not approved: Simple changes nothing online", APPROVE_BY_HAND},
    {"Not changed: this post is live", APPROVE_BY_HAND},
    {"Not changed: a later look did not find", APPROVE_BY_HAND},
    {"Not changed: the message of this withdrawn post", APPROVE_BY_HAND},
    {"Not changed: the event is over", APPROVE_BY_HAND},
};

static const press_words_action ACTIONS[] = {
    {.family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ, .count = sizeof read_words / sizeof read_words[0],
     .entries = read_words, .done = "Marked as read.", .refused = "Not marked as read. The article itself says why.",
     .waits = ARTICLE_WAITS, .unknown = ARTICLE_UNKNOWN},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE, .count = sizeof approve_words / sizeof approve_words[0],
     .entries = approve_words, .done = "Approved. When it goes out stands beside the post.",
     .refused = "Not approved. The post itself says why.", .waits = POST_WAITS, .unknown = POST_UNKNOWN},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE, .done = "Planned. When it goes out stands beside the post.",
     .refused = "Not planned. The post itself says why.", .waits = POST_WAITS, .unknown = POST_UNKNOWN},
    {.family = FRONT_PRESS_NOTIFICATIONS, .action = FRONT_PRESS_NOTIFICATIONS_DONE, .done = "Marked as dealt with.",
     .refused = "Not marked. The notice itself says why.", .waits = NOTICE_WAITS, .unknown = NOTICE_UNKNOWN},
};

static const press_words_action ANY_ACTION = {.done = "It was carried out.", .refused = "It was refused. Load the page again.",
                                              .waits = "On its way. Load the page again.",
                                              .unknown = "Not known whether it was done. Load the page again."};

static const press_words_action *press_words_of(uint16_t family, uint16_t action) {
    for (uint32_t index = 0; index < sizeof ACTIONS / sizeof ACTIONS[0]; index++) {
        if (ACTIONS[index].family == family && ACTIONS[index].action == action) return &ACTIONS[index];
    }
    return &ANY_ACTION;
}

static const char *press_words_refused(const press_words_action *found, core_str_t told) {
    for (uint32_t index = 0; told.ptr != NULL && index < found->count; index++) {
        const press_words_entry *entry = &found->entries[index];
        size_t length = strlen(entry->start);
        if (told.len >= length && memcmp(told.ptr, entry->start, length) == 0) return entry->words;
    }
    return found->refused;
}

const char *press_words(uint16_t family, uint16_t action, press_status status, core_str_t told) {
    const press_words_action *found = press_words_of(family, action);
    switch (status) {
    case PRESS_STATUS_OPEN: return OPEN;
    case PRESS_STATUS_DONE: return found->done;
    case PRESS_STATUS_REFUSED: return press_words_refused(found, told);
    case PRESS_STATUS_WAITS: return found->waits;
    default: return found->unknown;
    }
}
