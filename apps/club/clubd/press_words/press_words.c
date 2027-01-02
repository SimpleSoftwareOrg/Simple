#include "apps/club/clubd/press_words/press_words.h"

#include <stddef.h>
#include <string.h>

#include "systems/front/system/front_press.h"

typedef struct press_words_row {
    const char *start;
    const char *then;
    const char *words[2];
} press_words_row;

typedef struct press_words_table {
    const press_words_row *rows;
    uint32_t count;
} press_words_table;

typedef struct press_words_action {
    uint16_t family;
    uint16_t action;
    uint8_t column;
    const char *lead;
    press_words_table causes;
    press_words_table texts;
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
static const char MONEY_WAITS[] = "On its way. Look at the page of the night.";
static const char MONEY_UNKNOWN[] = "Not known whether it was saved. Look at the page of the night.";

static const char READ_RELOAD[] = "Not marked as read. Load the page again.";
static const char READ_LATER[] = "Not marked as read: the articles are not available now. Try again later.";
static const char READ_MAY_NOT[] = "Not marked as read: you may not read these articles.";
static const char READ_OWNERS[] = "Not marked as read: this article is for owners only.";
static const char READ_GONE[] = "Not marked as read: the article is not there any more.";
static const char READ_NEWER[] = "Not marked as read: the article has changed. Read the new version, then mark it.";
static const char READ_NO_ROOM[] = "Not marked as read: there is no room for more read marks. Tell an owner.";

static const press_words_row read_rows[] = {
    {"Refused: the arguments must be", NULL, {READ_RELOAD, NULL}},
    {"article is required", NULL, {READ_RELOAD, NULL}},
    {"article must be", NULL, {READ_RELOAD, NULL}},
    {"version must be", NULL, {READ_RELOAD, NULL}},
    {"unknown argument", NULL, {READ_RELOAD, NULL}},
    {"Failed: the know-how base is not available", NULL, {READ_LATER, NULL}},
    {"Refused: the know-how base is for staff and owners", NULL, {READ_MAY_NOT, NULL}},
    {"Refused: only owners", NULL, {READ_OWNERS, NULL}},
    {"Not found: there is no know-how article", NULL, {READ_GONE, NULL}},
    {"Refused: version ", NULL, {READ_NEWER, NULL}},
    {"Refused: read marks are kept for", NULL, {READ_NO_ROOM, NULL}},
    {"Failed: the read marks are full", NULL, {READ_NO_ROOM, NULL}},
};

static const char APPROVE_MAY_NOT[] = "Not approved: you may not approve posts.";
static const char PLAN_MAY_NOT[] = "Not planned: you may not plan posts.";
static const char APPROVE_NO_POSTING[] = "Not approved: posting is not available now. Try again later.";
static const char PLAN_NO_POSTING[] = "Not planned: posting is not available now. Try again later.";
static const char APPROVE_RELOAD[] = "Not approved. Load the page again.";
static const char PLAN_RELOAD[] = "Not planned. Load the page again.";
static const char APPROVE_GONE[] = "Not approved: the post is not there any more.";
static const char PLAN_GONE[] = "Not planned: the post is not there any more.";
static const char APPROVE_CHANGED[] = "Not approved: something changed. Look at the post and approve it again.";
static const char PLAN_CHANGED[] = "Not planned: something changed. Look at the post and approve it again.";
static const char APPROVE_NOT_YET[] = "Not approved: nobody has approved this post yet. Look at the post and approve it.";
static const char PLAN_NOT_YET[] = "Not planned: this post is not approved yet. Approve it first.";
static const char APPROVE_OLD_CAME[] = "Not approved: an older post turned out to be online. Look at the post and approve it again: "
                                       "the text then changes that one.";
static const char PLAN_OLD_CAME[] = "Not planned: an older post turned out to be online. Look at the post and approve it again: "
                                    "the text then changes that one.";
static const char APPROVE_WHERE[] = "Not approved: where or how it goes out has changed. Look at the post again.";
static const char PLAN_WHERE[] = "Not planned: where or how it goes out has changed. Look at the post again.";
static const char APPROVE_DAY[] = "Not approved: the day it would go out has changed. Look at the post again.";
static const char APPROVE_NO_FREE_TIME[] = "Not approved: there is no free time for it.";
static const char PLAN_NO_FREE_TIME[] = "Not planned: there is no free time for it.";
static const char APPROVE_BAD_WORD[] = "Not approved: the text has a word or a price that is not allowed.";
static const char APPROVE_BAD_SIGN[] = "Not approved: the text has a sign that cannot be sent. Correct the text.";
static const char APPROVE_NO_TEXT[] = "Not approved: the post has no text.";
static const char PLAN_NO_TEXT[] = "Not planned: the post has no text.";
static const char APPROVE_TOO_LONG[] = "Not approved: the text is too long.";
static const char PLAN_TOO_LONG[] = "Not planned: the text is too long.";
static const char APPROVE_CHANNEL_LONG[] = "Not approved: the text is too long for this channel. Shorten it.";
static const char APPROVE_BY_DESK[] = "Not approved: this post cannot be typed in by hand as it is.";
static const char APPROVE_NOT_NOW[] = "Not approved: it cannot go out at this time.";
static const char PLAN_NOT_NOW[] = "Not planned: it cannot go out at this time.";
static const char APPROVE_PICTURES[] = "Not approved: the number of pictures does not fit. Change the pictures.";
static const char PLAN_PICTURES[] = "Not planned: the number of pictures does not fit. Change the pictures.";
static const char APPROVE_PICTURE_FORM[] = "Not approved: this channel does not take one of the pictures.";
static const char PLAN_PICTURE_FORM[] = "Not planned: this channel does not take one of the pictures.";
static const char APPROVE_AS_WRITTEN[] = "Not approved: this post may not go out as it is written.";
static const char PLAN_AS_WRITTEN[] = "Not planned: this post may not go out as it is written.";
static const char APPROVE_SETTLE[] = "Not approved: this post may already be online. Settle that first.";
static const char PLAN_SETTLE[] = "Not planned: this post may already be online. Settle that first.";
static const char APPROVE_ALREADY[] = "This post is approved already. Look at the post to see with which text.";
static const char APPROVE_WITHDRAWN[] = "Not approved: this post was withdrawn.";
static const char PLAN_WITHDRAWN[] = "Not planned: this post was withdrawn.";
static const char APPROVE_REJECTED[] = "Not approved: this post was rejected.";
static const char PLAN_REJECTED[] = "Not planned: this post was rejected.";
static const char APPROVE_STALE[] = "Not approved: a newer text is needed. Look at the post.";
static const char PLAN_STALE[] = "Not planned: a newer text is needed. Look at the post.";
static const char APPROVE_NOT_NOW_STATE[] = "Not approved: the post is no longer waiting for approval.";
static const char PLAN_NOT_NOW_STATE[] = "Not planned: the post cannot be planned as it is now. Look at the post.";
static const char APPROVE_CUT[] = "Not approved: a part of the event is cut off. Correct the event in the calendar.";
static const char PLAN_CUT[] = "Not planned: a part of the event is cut off. Correct the event in the calendar.";
static const char APPROVE_FULL[] = "Not approved: the list of posts is full. Tell an owner.";
static const char PLAN_FULL[] = "Not planned: the list of posts is full. Tell an owner.";
static const char APPROVE_EVENT_GONE[] = "Not approved: the event is no longer in the calendar.";
static const char PLAN_EVENT_GONE[] = "Not planned: the event is no longer in the calendar.";
static const char APPROVE_CANCELLED[] = "Not approved: the event was cancelled.";
static const char PLAN_CANCELLED[] = "Not planned: the event was cancelled.";
static const char APPROVE_HIDDEN[] = "Not approved: the event is not published in the calendar.";
static const char PLAN_HIDDEN[] = "Not planned: the event is not published in the calendar.";
static const char APPROVE_NAMED[] = "Not approved: the text names an event that is hidden or was removed from the calendar.";
static const char PLAN_NAMED[] = "Not planned: the text names an event that is hidden or was removed from the calendar.";
static const char APPROVE_NAMES_LOST[] = "Not approved: the list of the events that the text names is gone. Edit the post and name them again.";
static const char PLAN_NAMES_LOST[] = "Not planned: the list of the events that the text names is gone. Edit the post and name them again.";
static const char APPROVE_SHOWN_AGAIN[] = "Not approved: the event was hidden and shown again. Look at the post and approve it again.";
static const char PLAN_SHOWN_AGAIN[] = "Not planned: the event was hidden and shown again. Look at the post and approve it again.";
static const char APPROVE_OVER[] = "Not approved: the event is over.";
static const char PLAN_OVER[] = "Not planned: the event is over.";
static const char APPROVE_BEGUN[] = "Not approved: the event has begun.";
static const char PLAN_BEGUN[] = "Not planned: the event has begun.";
static const char APPROVE_MOVED[] = "Not approved: the event was moved after this was written.";
static const char PLAN_MOVED[] = "Not planned: the event was moved after this was written.";
static const char APPROVE_NOT_KNOWN_EVENT[] = "Not approved: posting does not have the event of this post.";
static const char PLAN_NOT_KNOWN_EVENT[] = "Not planned: posting does not have the event of this post.";
static const char APPROVE_BUTTON[] = "Not approved: the address of the button is not right.";
static const char PLAN_BUTTON[] = "Not planned: the address of the button is not right.";
static const char APPROVE_BUTTON_NEW[] = "Not approved: the address of the button has changed. Look at the post and approve it again.";
static const char PLAN_BUTTON_NEW[] = "Not planned: the address of the button has changed. Look at the post and approve it again.";
static const char APPROVE_NO_ROUTE[] = "Not approved: this channel is not set for this event.";
static const char PLAN_NO_ROUTE[] = "Not planned: this channel is not set for this event.";
static const char APPROVE_NO_PLACE[] = "Not approved: this channel has no place for this brand. Tell an owner.";
static const char PLAN_NO_PLACE[] = "Not planned: this channel has no place for this brand. Tell an owner.";
static const char APPROVE_OLD_ONLINE[] = "Not approved: an older post is still online and cannot be changed.";
static const char PLAN_OLD_ONLINE[] = "Not planned: an older post is still online and cannot be changed.";
static const char APPROVE_OLD_UNSURE[] = "Not approved: it is not certain yet that the old post is gone. Look at the post.";
static const char PLAN_OLD_UNSURE[] = "Not planned: it is not certain yet that the old post is gone. Look at the post.";
static const char APPROVE_BEING_SENT[] = "Not approved now: this post is being sent, with the text approved before. Wait a minute, "
    "then look at the post.";
static const char PLAN_BEING_SENT[] = "Not planned now: this post is being sent, with the text approved before. Wait a minute, "
                                      "then look at the post.";
static const char APPROVE_NO_ROOM[] = "Not approved: there is no room for another message. Tell an owner.";
static const char PLAN_NO_ROOM[] = "Not planned: there is no room for another message. Tell an owner.";
static const char APPROVE_BY_HAND[] = "Not approved: a person has to change the post where it is online.";
static const char PLAN_BY_HAND[] = "Not planned: a person has to change the post where it is online.";
static const char APPROVE_NOT_FOUND_ONLINE[] = "Not approved: the post was not found on the channel. Open the channel and look.";
static const char PLAN_NOT_FOUND_ONLINE[] = "Not planned: the post was not found on the channel. Open the channel and look.";
static const char APPROVE_LOOKING[] = "Not approved: Simple is still looking whether an earlier post is online. Wait, then look at the post.";
static const char APPROVE_OLDER_PACK[] = "Not approved: an older text of this post still waits to be posted by hand. Settle that one first.";
static const char PLAN_OLDER_PACK[] = "Not planned: an older text of this post still waits to be posted by hand. Settle that one first.";
static const char PLAN_LOOKING[] = "Not planned: Simple is still looking whether an earlier post is online. Wait, then look at the post.";
static const char PLAN_AWAY[] = "Not planned: this channel now posts to another place, so the old post cannot be changed. Look at the post.";
static const char PLAN_NOT_ARRIVED[] = "Not planned: the change did not arrive; the post is online with its old text.";
static const char PLAN_OLDER_ONLINE[] = "Not planned: an older post is online, so this text was not sent. Look at the post.";
static const char PLAN_EVENT_CHANGED[] = "Not planned: the event changed, so the new text does not go out. The old post stays online.";
static const char PLAN_STAYS_HIDDEN[] = "Not planned: the event is hidden, so the new text does not go out. The old post stays online.";
static const char PLAN_STAYS_BEGUN[] = "Not planned: the event has begun, so the new text does not go out. The old post stays online.";
static const char PLAN_ONLINE_ALREADY[] = "Not planned: this post is online already.";
static const char PLAN_HANDED_OVER[] = "Not planned: this post was already handed over for sending. Look at the post.";
static const char PLAN_PASSED[] = "Not planned: that time is over. Choose a later time.";
static const char PLAN_QUIET[] = "Not planned: that day is a quiet day for this channel.";
static const char PLAN_DAY_FULL[] = "Not planned: this channel is full on that day. Choose another day.";
static const char PLAN_NO_RHYTHM[] = "Not planned: this channel has no rhythm, so a time must be given.";
static const char PLAN_NONE_LEFT[] = "Not planned: there is no free time before the start.";
static const char PLAN_TOO_MANY[] = "Not planned: this channel has too many planned posts.";
static const char PLAN_AFTER_START[] = "Not planned: that time is after the start.";
static const char PLAN_NO_HOUR[] = "Not planned: that hour does not exist. The clocks go forward.";
static const char PLAN_TWO_HOURS[] = "Not planned: that hour comes twice. The clocks go back.";
static const char PLAN_NO_CLOCK[] = "Not planned now. Try again in a minute.";
static const char PLAN_NO_ZONE[] = "Not planned: the venue's time zone is not set. Tell an owner.";
static const char PLAN_BAD_TIME[] = "Not planned: the date or time is not right.";

static const press_words_row cause_rows[] = {
    {"nobody has approved", NULL, {APPROVE_NOT_YET, PLAN_NOT_YET}},
    {"this post was approved before", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"a picture, the event's title", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"this approval was given to change", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"this text was approved as a new post, and an older message", NULL, {NULL, PLAN_OLDER_ONLINE}},
    {"this text was approved as a new post, and then an older message", NULL, {APPROVE_OLD_CAME, PLAN_OLD_CAME}},
    {"this text was approved as a new post", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"this post is not approved yet", NULL, {APPROVE_NOT_YET, PLAN_NOT_YET}},
    {"the text or the pictures are not the ones", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"the event or the channel changed after this post was written", NULL, {APPROVE_STALE, PLAN_STALE}},
    {"after this post was approved, ", NULL, {APPROVE_WHERE, PLAN_WHERE}},
    {"the event is no longer in the calendar", NULL, {APPROVE_EVENT_GONE, PLAN_EVENT_GONE}},
    {"the event was cancelled", NULL, {APPROVE_CANCELLED, PLAN_CANCELLED}},
    {"the event is not published", NULL, {APPROVE_HIDDEN, PLAN_HIDDEN}},
    {"the event was hidden in the calendar after the approval, and", NULL, {APPROVE_SHOWN_AGAIN, PLAN_SHOWN_AGAIN}},
    {"the event was hidden", NULL, {APPROVE_HIDDEN, PLAN_HIDDEN}},
    {"the event is over", NULL, {APPROVE_OVER, PLAN_OVER}},
    {"the event has begun", NULL, {APPROVE_BEGUN, PLAN_BEGUN}},
    {"not sent: the event has begun", NULL, {APPROVE_BEGUN, PLAN_BEGUN}},
    {"the event was moved", NULL, {APPROVE_MOVED, PLAN_MOVED}},
    {"an event of this post is in the calendar, but", NULL, {APPROVE_NOT_KNOWN_EVENT, PLAN_NOT_KNOWN_EVENT}},
    {"posting does not hold this event", NULL, {APPROVE_NOT_KNOWN_EVENT, PLAN_NOT_KNOWN_EVENT}},
    {"the button's address changed", NULL, {APPROVE_BUTTON_NEW, PLAN_BUTTON_NEW}},
    {"the button", NULL, {APPROVE_BUTTON, PLAN_BUTTON}},
    {"no rule sends this event", NULL, {APPROVE_NO_ROUTE, PLAN_NO_ROUTE}},
    {"this channel has places for", NULL, {APPROVE_NO_PLACE, PLAN_NO_PLACE}},
    {"this channel takes only", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"Telegram does not take", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"Google does not take", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"Facebook does not take", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"Instagram does not take", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"a picture has no address", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"with this channel's picture prefix", NULL, {APPROVE_PICTURE_FORM, PLAN_PICTURE_FORM}},
    {"the post has ", NULL, {APPROVE_PICTURES, PLAN_PICTURES}},
    {"the post names nights, but ", NULL, {APPROVE_NAMES_LOST, PLAN_NAMES_LOST}},
    {"the post names ", NULL, {APPROVE_NAMED, PLAN_NAMED}},
    {"this post may already be online", "Simple is still looking", {APPROVE_LOOKING, PLAN_LOOKING}},
    {"this post may already be online", NULL, {APPROVE_SETTLE, PLAN_SETTLE}},
    {"Simple cannot change the post that is online, because its number", NULL, {APPROVE_SETTLE, PLAN_SETTLE}},
    {"the text of this post is empty", NULL, {APPROVE_NO_TEXT, PLAN_NO_TEXT}},
    {"this post was withdrawn", NULL, {APPROVE_WITHDRAWN, PLAN_WITHDRAWN}},
    {"this post was rejected", NULL, {APPROVE_REJECTED, PLAN_REJECTED}},
    {"the server's list of posts is full", NULL, {APPROVE_FULL, PLAN_FULL}},
    {"this channel cannot change the post that is online", NULL, {APPROVE_OLD_ONLINE, PLAN_OLD_ONLINE}},
    {"this channel cannot change a post that is online", NULL, {APPROVE_OLD_ONLINE, PLAN_OLD_ONLINE}},
    {"this channel can neither change nor delete", NULL, {APPROVE_OLD_ONLINE, PLAN_OLD_ONLINE}},
    {"the old post was withdrawn and is still online", NULL, {APPROVE_OLD_ONLINE, PLAN_OLD_ONLINE}},
    {"the old post was withdrawn, and it is not certain", NULL, {APPROVE_OLD_UNSURE, PLAN_OLD_UNSURE}},
    {"it is being sent right now", NULL, {APPROVE_BEING_SENT, PLAN_BEING_SENT}},
    {"nothing was sent: Simple has no room", NULL, {APPROVE_NO_ROOM, PLAN_NO_ROOM}},
    {"Simple changes nothing online", NULL, {APPROVE_BY_HAND, PLAN_BY_HAND}},
    {"a person posted this by hand", NULL, {APPROVE_BY_HAND, PLAN_BY_HAND}},
    {"an older text of this post still waits in its pack", NULL, {APPROVE_OLDER_PACK, PLAN_OLDER_PACK}},
    {"Simple is still looking", NULL, {NULL, PLAN_LOOKING}},
    {"the new text can not go out any more, because the event has begun", NULL, {NULL, PLAN_STAYS_BEGUN}},
    {"this channel has another destination", NULL, {NULL, PLAN_AWAY}},
    {"the change did not arrive", NULL, {NULL, PLAN_NOT_ARRIVED}},
    {"an older message of this post is online", NULL, {NULL, PLAN_OLDER_ONLINE}},
    {"the new text does not go out any more, because the event changed", NULL, {NULL, PLAN_EVENT_CHANGED}},
    {"the new text does not go out any more, because the event is hidden", NULL, {NULL, PLAN_STAYS_HIDDEN}},
    {"the new text does not go out any more, because the event has begun", NULL, {NULL, PLAN_STAYS_BEGUN}},
    {"this post is online with this text", NULL, {NULL, PLAN_ONLINE_ALREADY}},
    {"the schedule does not take this post", NULL, {APPROVE_NOT_NOW_STATE, PLAN_NOT_NOW_STATE}},
    {"the server does not know the time", NULL, {NULL, PLAN_NO_CLOCK}},
    {"the venue's time zone is not set", NULL, {NULL, PLAN_NO_ZONE}},
    {"this hour does not exist", NULL, {NULL, PLAN_NO_HOUR}},
    {"this hour comes twice", NULL, {NULL, PLAN_TWO_HOURS}},
    {"what this post is about ", NULL, {NULL, PLAN_AFTER_START}},
    {"the rhythm of ", NULL, {NULL, PLAN_NONE_LEFT}},
    {"", " passed more than ", {NULL, PLAN_PASSED}},
    {"", " is already over.", {NULL, PLAN_PASSED}},
    {"", " is a quiet day for ", {NULL, PLAN_QUIET}},
    {"", " already has ", {NULL, PLAN_DAY_FULL}},
    {"", " has no rhythm", {NULL, PLAN_NO_RHYTHM}},
    {"", " has too many planned posts", {NULL, PLAN_TOO_MANY}},
};

static const press_words_row text_rows[] = {
    {"Refused: only an active person", NULL, {APPROVE_MAY_NOT, PLAN_MAY_NOT}},
    {"Refused: you do not have permission", NULL, {APPROVE_MAY_NOT, PLAN_MAY_NOT}},
    {"Refused: only a person with the approver right", NULL, {APPROVE_MAY_NOT, PLAN_MAY_NOT}},
    {"Refused: this tool is not in the version", NULL, {APPROVE_NO_POSTING, PLAN_NO_POSTING}},
    {"Failed: the posting tool is not available", NULL, {APPROVE_NO_POSTING, PLAN_NO_POSTING}},
    {"Refused: invalid argument.", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: invalid blob", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: text blob", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: invalid period", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: at most 64", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: every post in the period", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: post event start", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Refused: give at or due_utc", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"channel must be", NULL, {APPROVE_RELOAD, PLAN_RELOAD}},
    {"Not found: no post", NULL, {APPROVE_GONE, PLAN_GONE}},
    {"Refused: content hash does not match", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"Refused: the event or a setting changed", NULL, {APPROVE_CHANGED, PLAN_CHANGED}},
    {"Refused: the destination changed", NULL, {APPROVE_WHERE, PLAN_WHERE}},
    {"Refused: the rule for this channel", NULL, {APPROVE_WHERE, PLAN_WHERE}},
    {"Refused: this post would now go out on", NULL, {APPROVE_DAY, NULL}},
    {"Refused: no free time", NULL, {APPROVE_NO_FREE_TIME, PLAN_NO_FREE_TIME}},
    {"Refused: post text contains", NULL, {APPROVE_BAD_WORD, NULL}},
    {"Refused: the text contains", NULL, {APPROVE_BAD_WORD, NULL}},
    {"Refused: post text is not valid", NULL, {APPROVE_BAD_SIGN, NULL}},
    {"Refused: the text has a sign", NULL, {APPROVE_BAD_SIGN, NULL}},
    {"Refused: the text is missing", NULL, {APPROVE_NO_TEXT, PLAN_NO_TEXT}},
    {"text exceeds", NULL, {APPROVE_TOO_LONG, PLAN_TOO_LONG}},
    {"Refused: desk", NULL, {APPROVE_BY_DESK, NULL}},
    {"Refused: its text is longer than the channel takes", NULL, {APPROVE_CHANNEL_LONG, NULL}},
    {"Refused: the post cannot go out at this time", NULL, {APPROVE_NOT_NOW, PLAN_NOT_NOW}},
    {"request violates an editorial rule", NULL, {APPROVE_NOT_NOW, PLAN_NOT_NOW}},
    {"Refused: the post has fewer pictures", NULL, {APPROVE_PICTURES, PLAN_PICTURES}},
    {"Refused: this post has ", NULL, {APPROVE_PICTURES, PLAN_PICTURES}},
    {"too many images", NULL, {APPROVE_PICTURES, PLAN_PICTURES}},
    {"Refused: the post may not go out as it was written", NULL, {APPROVE_AS_WRITTEN, PLAN_AS_WRITTEN}},
    {"Refused: an earlier sending", NULL, {APPROVE_SETTLE, PLAN_SETTLE}},
    {"Nothing was changed: this post is approved already", NULL, {APPROVE_ALREADY, NULL}},
    {"Refused: this draft is stale", NULL, {APPROVE_STALE, PLAN_STALE}},
    {"transition is not allowed", NULL, {APPROVE_NOT_NOW_STATE, PLAN_NOT_NOW_STATE}},
    {"source event has a cut field", NULL, {APPROVE_CUT, PLAN_CUT}},
    {"posts list is full", NULL, {APPROVE_FULL, PLAN_FULL}},
    {"Refused: at must be a real date", NULL, {NULL, PLAN_BAD_TIME}},
    {"Nothing changed: this post was already handed over", NULL, {NULL, PLAN_HANDED_OVER}},
    {"Not changed: this post is live", NULL, {APPROVE_BY_HAND, PLAN_BY_HAND}},
    {"Not changed: the message of this withdrawn post", NULL, {APPROVE_BY_HAND, PLAN_BY_HAND}},
    {"Not changed: a later look did not find", NULL, {APPROVE_NOT_FOUND_ONLINE, PLAN_NOT_FOUND_ONLINE}},
    {"Not changed: the event is over", NULL, {APPROVE_OVER, PLAN_OVER}},
    {"Not changed: the last change of this post may already be online", "Simple is still looking", {APPROVE_LOOKING, PLAN_LOOKING}},
    {"Not changed: the last change of this post may already be online", NULL, {APPROVE_SETTLE, PLAN_SETTLE}},
};

static const press_words_action ACTIONS[] = {
    {.family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ, .texts = {read_rows, sizeof read_rows / sizeof read_rows[0]},
     .done = "Marked as read.", .refused = "Not marked as read. Look at the article to see why.",
     .waits = ARTICLE_WAITS, .unknown = ARTICLE_UNKNOWN},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE, .column = 0, .lead = "Not approved: ",
     .causes = {cause_rows, sizeof cause_rows / sizeof cause_rows[0]}, .texts = {text_rows, sizeof text_rows / sizeof text_rows[0]},
     .done = "Approved. What happens next stands beside the post.", .refused = "Not approved. Look at the post to see why.",
     .waits = POST_WAITS, .unknown = POST_UNKNOWN},
    {.family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE, .column = 1, .lead = "Not planned: ",
     .causes = {cause_rows, sizeof cause_rows / sizeof cause_rows[0]}, .texts = {text_rows, sizeof text_rows / sizeof text_rows[0]},
     .done = "Planned. What happens next stands beside the post.", .refused = "Not planned. Look at the post to see why.",
     .waits = POST_WAITS, .unknown = POST_UNKNOWN},
    {.family = FRONT_PRESS_NOTIFICATIONS, .action = FRONT_PRESS_NOTIFICATIONS_DONE, .done = "Marked as dealt with.",
     .refused = "Not marked. Look at the notice to see why.", .waits = NOTICE_WAITS, .unknown = NOTICE_UNKNOWN},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_INCOME, .done = "The income is saved.",
     .refused = "The income was not saved. Look at the night and enter it again.", .waits = MONEY_WAITS, .unknown = MONEY_UNKNOWN},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_COST, .done = "The cost is saved.",
     .refused = "The cost was not saved. Look at the night and enter it again.", .waits = MONEY_WAITS, .unknown = MONEY_UNKNOWN},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_ANSWER_COST_GAP, .done = "The answer is saved.",
     .refused = "The answer was not saved. Look at what is missing and enter it again.", .waits = MONEY_WAITS, .unknown = MONEY_UNKNOWN},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_FILL_COSTS, .done = "The costs are saved.",
     .refused = "The costs were not saved. Look at what is missing and enter them again.", .waits = MONEY_WAITS, .unknown = MONEY_UNKNOWN},
    {.family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_TILL_DAY, .done = "The day is saved.",
     .refused = "The day was not saved. Look at the page and try again.", .waits = MONEY_WAITS, .unknown = MONEY_UNKNOWN},
    {.family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_KEEP, .done = "It is kept. Whoever may open it sees it now.",
     .refused = "The try was not kept. Load the page again.", .waits = "On its way. Load the page again.",
     .unknown = "Not known whether it was kept. Load the page again."},
    {.family = FRONT_PRESS_SCREENS, .action = FRONT_PRESS_SCREENS_DROP, .done = "The try is gone. You see what everybody has.",
     .refused = "The try was not thrown away. Load the page again.", .waits = "On its way. Load the page again.",
     .unknown = "Not known whether it was thrown away. Load the page again."},
    {.family = FRONT_PRESS_SALES, .action = FRONT_PRESS_SALES_SET_FREE, .done = "The free entrances are saved.",
     .refused = "The free entrances were not saved. Look at the night and enter them again.",
     .waits = MONEY_WAITS, .unknown = "Not known whether they were saved. Look at the page of the night."},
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

static bool press_words_starts(core_str_t text, const char *start) {
    size_t length = strlen(start);
    return text.len >= length && memcmp(text.ptr, start, length) == 0;
}

static bool press_words_holds(core_str_t text, const char *part) {
    size_t length = strlen(part);
    for (size_t offset = 0; offset + length <= text.len; offset++) {
        if (memcmp(text.ptr + offset, part, length) == 0) return true;
    }
    return false;
}

static const char *press_words_find(press_words_table table, core_str_t text, uint8_t column) {
    for (uint32_t index = 0; index < table.count; index++) {
        const press_words_row *row = &table.rows[index];
        if (press_words_starts(text, row->start) && (row->then == NULL || press_words_holds(text, row->then))) return row->words[column];
    }
    return NULL;
}

static const char *press_words_refused(const press_words_action *found, core_str_t told) {
    press_words_table table = found->texts;
    const char *words;
    if (told.ptr == NULL) return found->refused;
    if (found->lead != NULL && press_words_starts(told, found->lead)) {
        size_t length = strlen(found->lead);
        told = (core_str_t){told.ptr + length, told.len - length};
        table = found->causes;
    }
    words = press_words_find(table, told, found->column);
    return words == NULL ? found->refused : words;
}

bool press_words_row_at(uint32_t table, uint32_t index, const char **start, const char **part) {
    const press_words_table tables[] = {{read_rows, sizeof read_rows / sizeof read_rows[0]},
                                        {cause_rows, sizeof cause_rows / sizeof cause_rows[0]},
                                        {text_rows, sizeof text_rows / sizeof text_rows[0]}};
    if (table >= sizeof tables / sizeof tables[0] || index >= tables[table].count) return false;
    *start = tables[table].rows[index].start;
    *part = tables[table].rows[index].then;
    return true;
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
