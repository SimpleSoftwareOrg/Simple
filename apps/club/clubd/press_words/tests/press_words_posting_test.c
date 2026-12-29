#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_press.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/correct_words/correct_words.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

enum { POSTING_ROOM = 2048, POSTING_FORMS = 96, POSTING_SIDES = 2 };

typedef struct words_pair {
    const char *approve;
    const char *plan;
} words_pair;

typedef struct time_case {
    uint8_t outcome;
    const char *plan;
} time_case;

typedef struct held_case {
    held_words_row row;
    const char *plan;
} held_case;

static const char A_MAY_NOT[] = "Not approved: you may not approve posts.";
static const char P_MAY_NOT[] = "Not planned: you may not plan posts.";
static const char A_NO_POSTING[] = "Not approved: posting is not available now. Try again later.";
static const char P_NO_POSTING[] = "Not planned: posting is not available now. Try again later.";
static const char A_GONE[] = "Not approved: the post is not there any more.";
static const char P_GONE[] = "Not planned: the post is not there any more.";
static const char A_CHANGED[] = "Not approved: something changed. Look at the post and approve it again.";
static const char P_CHANGED[] = "Not planned: something changed. Look at the post and approve it again.";
static const char A_WHERE[] = "Not approved: where or how it goes out has changed. Look at the post again.";
static const char P_WHERE[] = "Not planned: where or how it goes out has changed. Look at the post again.";
static const char A_DAY[] = "Not approved: the day it would go out has changed. Look at the post again.";
static const char A_NO_FREE[] = "Not approved: there is no free time for it.";
static const char P_NO_FREE[] = "Not planned: there is no free time for it.";
static const char A_BAD_WORD[] = "Not approved: the text has a word or a price that is not allowed.";
static const char A_BAD_SIGN[] = "Not approved: the text has a sign that cannot be sent. Correct the text.";
static const char A_NO_TEXT[] = "Not approved: the post has no text.";
static const char P_NO_TEXT[] = "Not planned: the post has no text.";
static const char A_TOO_LONG[] = "Not approved: the text is too long.";
static const char P_TOO_LONG[] = "Not planned: the text is too long.";
static const char A_BY_DESK[] = "Not approved: this post cannot be typed in by hand as it is.";
static const char A_NOT_NOW[] = "Not approved: it cannot go out at this time.";
static const char P_NOT_NOW[] = "Not planned: it cannot go out at this time.";
static const char A_PICTURES[] = "Not approved: the number of pictures does not fit. Change the pictures.";
static const char P_PICTURES[] = "Not planned: the number of pictures does not fit. Change the pictures.";
static const char A_FORM[] = "Not approved: this channel does not take one of the pictures.";
static const char P_FORM[] = "Not planned: this channel does not take one of the pictures.";
static const char A_AS_WRITTEN[] = "Not approved: this post may not go out as it is written.";
static const char P_AS_WRITTEN[] = "Not planned: this post may not go out as it is written.";
static const char A_SETTLE[] = "Not approved: this post may already be online. Settle that first.";
static const char P_SETTLE[] = "Not planned: this post may already be online. Settle that first.";
static const char A_WITHDRAWN[] = "Not approved: this post was withdrawn.";
static const char P_WITHDRAWN[] = "Not planned: this post was withdrawn.";
static const char A_REJECTED[] = "Not approved: this post was rejected.";
static const char P_REJECTED[] = "Not planned: this post was rejected.";
static const char A_STALE[] = "Not approved: a newer text is needed. Look at the post.";
static const char P_STALE[] = "Not planned: a newer text is needed. Look at the post.";
static const char A_STATE[] = "Not approved: the post is no longer waiting for approval.";
static const char P_STATE[] = "Not planned: the post cannot be planned as it is now. Look at the post.";
static const char A_CUT[] = "Not approved: a part of the event is cut off. Correct the event in the calendar.";
static const char P_CUT[] = "Not planned: a part of the event is cut off. Correct the event in the calendar.";
static const char A_FULL[] = "Not approved: the list of posts is full. Tell an owner.";
static const char P_FULL[] = "Not planned: the list of posts is full. Tell an owner.";
static const char A_EVENT_GONE[] = "Not approved: the event is no longer in the calendar.";
static const char P_EVENT_GONE[] = "Not planned: the event is no longer in the calendar.";
static const char A_CANCELLED[] = "Not approved: the event was cancelled.";
static const char P_CANCELLED[] = "Not planned: the event was cancelled.";
static const char A_HIDDEN[] = "Not approved: the event is not published in the calendar.";
static const char P_HIDDEN[] = "Not planned: the event is not published in the calendar.";
static const char A_SHOWN_AGAIN[] = "Not approved: the event was hidden and shown again. Look at the post and approve it again.";
static const char P_SHOWN_AGAIN[] = "Not planned: the event was hidden and shown again. Look at the post and approve it again.";
static const char A_OVER[] = "Not approved: the event is over.";
static const char P_OVER[] = "Not planned: the event is over.";
static const char A_BEGUN[] = "Not approved: the event has begun.";
static const char P_BEGUN[] = "Not planned: the event has begun.";
static const char A_MOVED[] = "Not approved: the event was moved after this was written.";
static const char P_MOVED[] = "Not planned: the event was moved after this was written.";
static const char A_UNKNOWN_EVENT[] = "Not approved: posting does not have the event of this post.";
static const char P_UNKNOWN_EVENT[] = "Not planned: posting does not have the event of this post.";
static const char A_BUTTON[] = "Not approved: the address of the button is not right.";
static const char P_BUTTON[] = "Not planned: the address of the button is not right.";
static const char A_BUTTON_NEW[] = "Not approved: the address of the button has changed. Look at the post and approve it again.";
static const char P_BUTTON_NEW[] = "Not planned: the address of the button has changed. Look at the post and approve it again.";
static const char A_NO_ROUTE[] = "Not approved: this channel is not set for this event.";
static const char P_NO_ROUTE[] = "Not planned: this channel is not set for this event.";
static const char A_NO_PLACE[] = "Not approved: this channel has no place for this brand. Tell an owner.";
static const char P_NO_PLACE[] = "Not planned: this channel has no place for this brand. Tell an owner.";
static const char A_OLD_ONLINE[] = "Not approved: an older post is still online and cannot be changed.";
static const char P_OLD_ONLINE[] = "Not planned: an older post is still online and cannot be changed.";
static const char A_OLD_UNSURE[] = "Not approved: it is not certain yet that the old post is gone. Look at the post.";
static const char P_OLD_UNSURE[] = "Not planned: it is not certain yet that the old post is gone. Look at the post.";
static const char A_NO_ROOM[] = "Not approved: there is no room for another message. Tell an owner.";
static const char P_NO_ROOM[] = "Not planned: there is no room for another message. Tell an owner.";
static const char A_BY_HAND[] = "Not approved: a person has to change the post where it is online.";
static const char P_BY_HAND[] = "Not planned: a person has to change the post where it is online.";
static const char A_NOT_FOUND[] = "Not approved: the post was not found on the channel. Open the channel and look.";
static const char P_NOT_FOUND[] = "Not planned: the post was not found on the channel. Open the channel and look.";
static const char A_ANY[] = "Not approved. Look at the post to see why.";
static const char P_ANY[] = "Not planned. Look at the post to see why.";
static const char A_RELOAD[] = "Not approved. Load the page again.";
static const char P_RELOAD[] = "Not planned. Load the page again.";
static const char A_SENDING[] = "Not approved now: this post is being sent, with the text approved before. Wait a minute, then look at the post.";
static const char P_SENDING[] = "Not planned now: this post is being sent, with the text approved before. Wait a minute, then look at the post.";
static const char A_NOT_YET[] = "Not approved: nobody has approved this post yet. Look at the post and approve it.";
static const char P_NOT_YET[] = "Not planned: this post is not approved yet. Approve it first.";
static const char A_OLD_CAME[] = "Not approved: an older post turned out to be online. Look at the post and approve it again: the text then changes that one.";
static const char P_OLD_CAME[] = "Not planned: an older post turned out to be online. Look at the post and approve it again: the text then changes that one.";
static const char A_ALREADY[] = "This post is approved already. Look at the post to see with which text.";
static const char A_LOOKING[] = "Not approved: Simple is still looking whether an earlier post is online. Wait, then look at the post.";
static const char A_OLDER_PACK[] = "Not approved: an older text of this post still waits to be posted by hand. Settle that one first.";
static const char P_OLDER_PACK[] = "Not planned: an older text of this post still waits to be posted by hand. Settle that one first.";
static const char P_LOOKING[] = "Not planned: Simple is still looking whether an earlier post is online. Wait, then look at the post.";
static const char P_AWAY[] = "Not planned: this channel now posts to another place, so the old post cannot be changed. Look at the post.";
static const char P_NOT_ARRIVED[] = "Not planned: the change did not arrive; the post is online with its old text.";
static const char P_OLDER[] = "Not planned: an older post is online, so this text was not sent. Look at the post.";
static const char P_EVENT_CHANGED[] = "Not planned: the event changed, so the new text does not go out. The old post stays online.";
static const char P_STAYS_HIDDEN[] = "Not planned: the event is hidden, so the new text does not go out. The old post stays online.";
static const char P_STAYS_BEGUN[] = "Not planned: the event has begun, so the new text does not go out. The old post stays online.";
static const char P_ONLINE[] = "Not planned: this post is online already.";
static const char P_HANDED[] = "Not planned: this post was already handed over for sending. Look at the post.";
static const char P_PASSED[] = "Not planned: that time is over. Choose a later time.";
static const char P_QUIET[] = "Not planned: that day is a quiet day for this channel.";
static const char P_DAY_FULL[] = "Not planned: this channel is full on that day. Choose another day.";
static const char P_NO_RHYTHM[] = "Not planned: this channel has no rhythm, so a time must be given.";
static const char P_NONE_LEFT[] = "Not planned: there is no free time before the start.";
static const char P_TOO_MANY[] = "Not planned: this channel has too many planned posts.";
static const char P_AFTER[] = "Not planned: that time is after the start.";
static const char P_NO_HOUR[] = "Not planned: that hour does not exist. The clocks go forward.";
static const char P_TWO_HOURS[] = "Not planned: that hour comes twice. The clocks go back.";
static const char P_NO_ZONE[] = "Not planned: the venue's time zone is not set. Tell an owner.";
static const char P_BAD_TIME[] = "Not planned: the date or time is not right.";
static const char P_NO_CLOCK[] = "Not planned now. Try again in a minute.";
static const char A_NAMED[] = "Not approved: the text names an event that is hidden or was removed from the calendar.";
static const char P_NAMED[] = "Not planned: the text names an event that is hidden or was removed from the calendar.";

static const words_pair causes[APPROVAL_WORDS_WHYS] = {
    [1] = {A_NOT_YET, P_NOT_YET},
    [2] = {A_CHANGED, P_CHANGED},
    [3] = {A_EVENT_GONE, P_EVENT_GONE},
    [4] = {A_CANCELLED, P_CANCELLED},
    [5] = {A_SHOWN_AGAIN, P_SHOWN_AGAIN},
    [6] = {A_OVER, P_OVER},
    [7] = {A_MOVED, P_MOVED},
    [8] = {A_BUTTON_NEW, P_BUTTON_NEW},
    [9] = {A_BUTTON, P_BUTTON},
    [10] = {A_CHANGED, P_CHANGED},
    [11] = {A_CHANGED, P_CHANGED},
    [12] = {A_FORM, P_FORM},
    [13] = {A_PICTURES, P_PICTURES},
    [14] = {A_NO_ROUTE, P_NO_ROUTE},
    [15] = {A_WHERE, P_WHERE},
    [16] = {A_NO_PLACE, P_NO_PLACE},
    [17] = {A_UNKNOWN_EVENT, P_UNKNOWN_EVENT},
    [18] = {A_UNKNOWN_EVENT, P_UNKNOWN_EVENT},
    [19] = {A_SETTLE, P_SETTLE},
    [20] = {A_BEGUN, P_BEGUN},
    [21] = {A_SETTLE, P_SETTLE},
    [22] = {A_NO_TEXT, P_NO_TEXT},
    [23] = {A_OLD_ONLINE, P_OLD_ONLINE},
    [24] = {A_OLD_CAME, P_OLD_CAME},
    [25] = {A_FULL, P_FULL},
    [26] = {A_FORM, P_FORM},
    [27] = {A_BEGUN, P_BEGUN},
    [28] = {A_SENDING, P_SENDING},
    [29] = {A_NO_ROOM, P_NO_ROOM},
    [30] = {A_NAMED, P_NAMED},
};

static const words_pair reasons[POSTING_REASON_END] = {
    [EDITORIAL_REJECTED_FULL] = {A_FULL, P_FULL},
    [EDITORIAL_REJECTED_BAD_CHANNEL] = {A_RELOAD, P_RELOAD},
    [EDITORIAL_REJECTED_TOO_LONG] = {A_TOO_LONG, P_TOO_LONG},
    [EDITORIAL_REJECTED_TOO_MANY_IMAGES] = {A_PICTURES, P_PICTURES},
    [EDITORIAL_REJECTED_CUT_FIELD] = {A_CUT, P_CUT},
    [EDITORIAL_REJECTED_BAD_TRANSITION] = {A_STATE, P_STATE},
    [EDITORIAL_REJECTED_BAD_RULE] = {A_NOT_NOW, P_NOT_NOW},
    [POSTING_REASON_CALLER_CLASS] = {A_MAY_NOT, P_MAY_NOT},
    [POSTING_REASON_ROLE_DENIED] = {A_MAY_NOT, P_MAY_NOT},
    [POSTING_REASON_NOT_APPROVER] = {A_MAY_NOT, P_MAY_NOT},
    [POSTING_REASON_UNKNOWN_TOOL] = {A_NO_POSTING, P_NO_POSTING},
    [POSTING_REASON_UNAVAILABLE] = {A_NO_POSTING, P_NO_POSTING},
    [POSTING_REASON_BAD_ARGS] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_POST_NOT_FOUND] = {A_GONE, P_GONE},
    [POSTING_REASON_EVENT_NOT_FOUND] = {A_GONE, P_GONE},
    [POSTING_REASON_STALE_HASH] = {A_CHANGED, P_CHANGED},
    [POSTING_REASON_NO_TEXT] = {A_NO_TEXT, P_NO_TEXT},
    [POSTING_REASON_BAD_BLOB] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_BLOB_MISSING] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_BLOB_MISMATCH] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_BAD_PERIOD] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_TOO_MANY_PAIRS] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_RESTRICTED_TERM] = {A_BAD_WORD, P_ANY},
    [POSTING_REASON_FORBIDDEN_PRICE] = {A_BAD_WORD, P_ANY},
    [POSTING_REASON_INVALID_UTF8] = {A_BAD_SIGN, P_ANY},
    [POSTING_REASON_BLIND_APPROVAL] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_OUT_OF_PERIOD] = {A_RELOAD, P_RELOAD},
    [POSTING_REASON_DESK_UNTYPEABLE] = {A_BY_DESK, P_ANY},
    [POSTING_REASON_DESK_TOO_LONG] = {A_BY_DESK, P_ANY},
    [POSTING_REASON_TIME_REFUSED] = {A_NOT_NOW, P_NOT_NOW},
    [POSTING_REASON_TOO_FEW_PICTURES] = {A_PICTURES, P_PICTURES},
    [POSTING_REASON_APPROVAL_REFUSED] = {A_AS_WRITTEN, P_AS_WRITTEN},
    [POSTING_REASON_DRAFT_BEHIND] = {A_CHANGED, P_CHANGED},
    [POSTING_REASON_UNCLEAR] = {A_SETTLE, P_SETTLE},
    [POSTING_REASON_PLACE_CHANGED] = {A_WHERE, P_WHERE},
    [POSTING_REASON_RULE_CHANGED] = {A_WHERE, P_WHERE},
    [POSTING_REASON_DAY_CHANGED] = {A_DAY, P_ANY},
    [POSTING_REASON_NO_TIME_LATER] = {A_NO_FREE, P_NO_FREE},
    [POSTING_REASON_SOONER] = {A_DAY, P_ANY},
    [POSTING_REASON_UNSEEN_SIGN] = {A_BAD_SIGN, P_ANY},
};

static const char *const leads[POSTING_SIDES] = {"Not approved: ", "Not planned: "};
static const uint16_t actions[POSTING_SIDES] = {FRONT_PRESS_POSTING_APPROVE, FRONT_PRESS_POSTING_SCHEDULE};
static char said_text[POSTING_ROOM];
static posting_view_buf said_buf;

static posting_view_buf *said_start(void) {
    memset(said_text, 0, sizeof said_text);
    said_buf = (posting_view_buf){.data = said_text, .cap = sizeof said_text};
    return &said_buf;
}

static void check_side(ctest_t *test, uint32_t side, const char *expected) {
    const core_str_t told = {said_text, said_buf.used};
    CHECK(test, told.len > 0 && expected != NULL);
    if (expected == NULL) return;
    CHECK_EQ_STR(test, press_words(FRONT_PRESS_POSTING, actions[side], PRESS_STATUS_REFUSED, told), expected);
}

static void check_both(ctest_t *test, words_pair expected) {
    check_side(test, 0, expected.approve);
    check_side(test, 1, expected.plan);
}

static void check_text(ctest_t *test, const char *told, words_pair expected) {
    CHECK(test, told != NULL);
    if (told == NULL) return;
    posting_view_buf_cstr(said_start(), told);
    check_both(test, expected);
}

static void t_posting_the_four_sentences_of_the_second_reader(ctest_t *test) {
    static const core_str_t number = {NULL, 0};
    correct_words_case item = {.message = CORRECT_WORDS_GONE, .typed = number};
    check_text(test, "Not approved: it is being sent right now, and the channel has not answered yet.", (words_pair){A_SENDING, P_ANY});
    correct_words_why_not(said_start(), &item);
    check_both(test, (words_pair){A_NOT_FOUND, P_NOT_FOUND});
    check_text(test, "Not changed: the event is over, so the text online stays as it is.", (words_pair){A_OVER, P_OVER});
    check_text(test, "Not approved: the old post was withdrawn, and it is not certain yet that it is gone, so the new text is not sent.",
               (words_pair){A_OLD_UNSURE, P_ANY});
}

static void t_posting_a_text_too_long_for_the_channel(ctest_t *test) {
    posting_answer_lines_refuse_too_long(said_start(), NULL, NULL, (core_str_t){NULL, 0});
    check_side(test, 0, "Not approved: the text is too long for this channel. Shorten it.");
}

static void t_posting_every_reason_of_the_tool(ctest_t *test) {
    for (uint8_t reason = POSTING_REASON_CALLER_CLASS; reason < POSTING_REASON_END; reason++) {
        check_text(test, posting_view_reason_text(reason), reasons[reason]);
    }
    for (uint8_t reason = 1; reason <= EDITORIAL_REJECTED_BAD_RULE; reason++) {
        check_text(test, posts_reason_text(reason), reasons[reason]);
    }
    check_text(test, posts_reason_text(EDITORIAL_REJECTED_BAD_RULE + 1), (words_pair){A_ANY, P_ANY});
}

static void t_posting_a_closed_or_stale_post(ctest_t *test) {
    const uint8_t why = EDITORIAL_REJECTED_BAD_TRANSITION;
    const uint8_t tool = POSTING_TOOL_APPROVE;
    check_text(test, posts_closed_text(tool, EDITORIAL_POST_APPROVED_STATE, why), (words_pair){A_ALREADY, P_ANY});
    check_text(test, posts_closed_text(tool, EDITORIAL_POST_SCHEDULED_STATE, why), (words_pair){A_ALREADY, P_ANY});
    check_text(test, posts_closed_text(tool, EDITORIAL_POST_WITHDRAWN_STATE, why), (words_pair){A_WITHDRAWN, P_ANY});
    check_text(test, posts_closed_text(tool, EDITORIAL_POST_REJECTED_STATE, why), (words_pair){A_REJECTED, P_ANY});
    check_text(test, posts_stale_text(tool, EDITORIAL_POST_STALE_STATE, why), (words_pair){A_STALE, P_STALE});
}

static void check_cause(ctest_t *test, approval_words_case *item, words_pair expected) {
    const char *sentences[POSTING_SIDES] = {expected.approve, expected.plan};
    for (uint32_t side = 0; side < POSTING_SIDES; side++) {
        item->lead = leads[side];
        approval_words_say(said_start(), item);
        check_side(test, side, sentences[side]);
    }
}

static void check_cause_variants(ctest_t *test, uint8_t why) {
    static posting_content_approval found;
    static const posting_content_state content;
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {1u};
    approval_words_case item = {.found = &found, .content = &content, .post_id = post_id, .why = why, .state = EDITORIAL_POST_DRAFT};
    memset(&found, 0, sizeof found);
    check_cause(test, &item, causes[why]);
    item.too_long = 1;
    check_cause(test, &item, causes[why]);
    found.older_live = POSTING_CONTENT_LIVE_LEAVING;
    check_cause(test, &item, why == POSTING_APPROVAL_OLD_ONLINE ? (words_pair){A_OLD_UNSURE, P_OLD_UNSURE} : causes[why]);
    found.event_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    if (why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) check_cause(test, &item, (words_pair){A_HIDDEN, P_HIDDEN});
}

static void t_posting_every_cause_of_an_approval(ctest_t *test) {
    CHECK_EQ_U64(test, APPROVAL_WORDS_WHYS, 31);
    for (uint8_t why = POSTING_APPROVAL_OK + 1; why < APPROVAL_WORDS_WHYS; why++) check_cause_variants(test, why);
}

static void t_posting_every_form_of_a_picture(ctest_t *test) {
    static posting_content_approval found;
    uint32_t forms = 0;
    for (uint8_t form = 1; form < POSTING_FORMS; form++) {
        approval_words_case item = {.found = &found, .why = APPROVAL_WORDS_PICTURE_FORM, .form = form};
        if (posting_picture_form_words(form).start == NULL) continue;
        check_cause(test, &item, (words_pair){A_FORM, P_FORM});
        forms++;
    }
    CHECK(test, forms > 30);
}

static void t_posting_may_already_be_online(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {1};
    static posting_content_approval found;
    approval_words_case item = {.found = &found, .settle_pub = pub_id, .why = POSTING_APPROVAL_UNCLEAR, .state = EDITORIAL_POST_DRAFT};
    check_cause(test, &item, (words_pair){A_SETTLE, P_SETTLE});
    item.why = POSTING_APPROVAL_NO_NUMBER;
    check_cause(test, &item, (words_pair){A_SETTLE, P_SETTLE});
    item = (approval_words_case){.found = &found, .why = POSTING_APPROVAL_UNCLEAR, .state = EDITORIAL_POST_DRAFT, .is_older_pack = 1u};
    check_cause(test, &item, (words_pair){A_OLDER_PACK, P_OLDER_PACK});
    for (uint32_t side = 0; side < POSTING_SIDES; side++) {
        const char *sentences[POSTING_SIDES] = {A_SETTLE, P_SETTLE};
        const char *looking[POSTING_SIDES] = {A_LOOKING, P_LOOKING};
        resolve_words_blocked(said_start(), leads[side], pub_id, false);
        check_side(test, side, sentences[side]);
        resolve_words_blocked(said_start(), leads[side], pub_id, true);
        check_side(test, side, looking[side]);
    }
    resolve_words_change_lost(said_start(), pub_id, false);
    check_both(test, (words_pair){A_SETTLE, P_SETTLE});
    resolve_words_change_lost(said_start(), pub_id, true);
    check_both(test, (words_pair){A_LOOKING, P_LOOKING});
}

static void t_posting_left_to_a_person(ctest_t *test) {
    const char *sentences[POSTING_SIDES] = {A_BY_HAND, P_BY_HAND};
    for (uint8_t hold = PUB_FOLLOW_HOLD_TYPED; hold <= PUB_FOLLOW_HOLD_POSTED; hold++) {
        for (uint32_t side = 0; side < POSTING_SIDES; side++) {
            posting_view_buf *buf = said_start();
            posting_view_buf_cstr(buf, leads[side]);
            approval_words_put_left(buf, (pub_follow_hold)hold);
            check_side(test, side, sentences[side]);
        }
    }
}

static void t_posting_a_correction_that_is_lost(ctest_t *test) {
    static const core_str_t number = {"17", 2};
    correct_words_case item = {.message = CORRECT_WORDS_GONE, .typed = number};
    correct_words_why_not(said_start(), &item);
    check_both(test, (words_pair){A_BY_HAND, P_BY_HAND});
    resolve_words_typed_number_begun(said_start(), number);
    check_both(test, (words_pair){A_BY_HAND, P_BY_HAND});
    resolve_words_typed_number_left(said_start(), number);
    check_both(test, (words_pair){A_BY_HAND, P_BY_HAND});
}

static void t_posting_the_sheet_and_the_text(ctest_t *test) {
    static const posting_when_moment day = {.year = 2027, .month = 1, .day = 2, .is_local = 1};
    static const posting_lines_moved moved = {0};
    const need_words_post post = {.state = EDITORIAL_POST_DRAFT, .pictures = 1, .pictures_least = 2};
    const posting_when_place place = {0};
    approval_words_refuse_day(said_start(), &day, &day);
    check_side(test, 0, A_DAY);
    approval_words_other_day(said_start(), &day, &day);
    check_side(test, 0, A_DAY);
    approval_words_refuse_place(said_start(), &moved, (core_str_t){"Telegram", 8});
    check_side(test, 0, A_WHERE);
    need_words_refuse_pictures(said_start(), &post, &place);
    check_both(test, (words_pair){A_PICTURES, P_PICTURES});
    answer_words_put_quoted(said_start(), POSTING_REASON_RESTRICTED_TERM, (core_str_t){"word", 4});
    check_side(test, 0, A_BAD_WORD);
    posting_view_buf_cstr(said_start(), "Refused: ");
    answer_words_desk(&said_buf, 2, (core_str_t){"title", 5});
    check_side(test, 0, A_BY_DESK);
}

static void t_schedule_every_state_and_closed_way(ctest_t *test) {
    static const char *const states[EDITORIAL_POST_WITHDRAWN_STATE + 1] = {
        [EDITORIAL_POST_DRAFT] = P_NOT_YET, [EDITORIAL_POST_STALE_STATE] = P_STALE, [EDITORIAL_POST_APPROVED_STATE] = P_CHANGED,
        [EDITORIAL_POST_SCHEDULED_STATE] = P_CHANGED, [EDITORIAL_POST_REJECTED_STATE] = P_REJECTED,
        [EDITORIAL_POST_WITHDRAWN_STATE] = P_WITHDRAWN};
    static const char *const ways[] = {[POSTING_WHEN_CLOSED_UNKNOWN] = P_STATE, [POSTING_WHEN_CLOSED_SENT] = P_HANDED,
                                       [POSTING_WHEN_CLOSED_ONLINE] = P_ONLINE};
    static const posting_when_moment due = {.year = 2027, .month = 1, .day = 2, .is_local = 1};
    for (uint8_t state = EDITORIAL_POST_DRAFT; state <= EDITORIAL_POST_WITHDRAWN_STATE; state++) {
        posting_when_say_state(said_start(), state, 0);
        check_side(test, 1, states[state]);
    }
    for (uint8_t way = POSTING_WHEN_CLOSED_UNKNOWN; way <= POSTING_WHEN_CLOSED_ONLINE; way++) {
        posting_when_say_closed(said_start(), way, &due);
        check_side(test, 1, ways[way]);
    }
    posting_when_say_state(said_start(), EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_EVENT_CANCELLED);
    check_side(test, 1, P_CANCELLED);
    posting_when_say_state(said_start(), EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_EVENT_REMOVED);
    check_side(test, 1, P_EVENT_GONE);
}

static void t_schedule_every_answer_about_the_time(ctest_t *test) {
    static const time_case cases[] = {
        {POSTING_WHEN_BAD_TEXT, P_BAD_TIME}, {POSTING_WHEN_NO_CLOCK, P_NO_CLOCK}, {POSTING_WHEN_NO_ZONE, P_NO_ZONE},
        {POSTING_WHEN_NO_RHYTHM, P_NO_RHYTHM}, {POSTING_WHEN_SKIPPED_HOUR, P_NO_HOUR}, {POSTING_WHEN_DOUBLE_HOUR, P_TWO_HOURS},
        {POSTING_WHEN_PAST, P_PASSED}, {POSTING_WHEN_AFTER_START, P_AFTER}, {POSTING_WHEN_QUIET_DAY, P_QUIET},
        {POSTING_WHEN_DAY_FULL, P_DAY_FULL}, {POSTING_WHEN_NO_TIME_LEFT, P_NONE_LEFT}, {POSTING_WHEN_TOO_MANY, P_TOO_MANY}};
    static posting_when_answer answer;
    const posting_when_place place = {.channel_name = {"Telegram", 8}, .channel = 1};
    CHECK_EQ_U64(test, sizeof cases / sizeof cases[0], POSTING_WHEN_TOO_MANY);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        answer = (posting_when_answer){.due = {.year = 2027, .month = 1, .day = 2, .is_local = 1}, .outcome = cases[index].outcome};
        posting_when_say(said_start(), &place, &answer);
        check_side(test, 1, cases[index].plan);
    }
    answer.now_utc = 100000;
    CHECK(test, posting_when_too_late(said_start(), &answer, 3600));
    check_side(test, 1, P_PASSED);
    check_text(test, "Refused: give at or due_utc, not both.", (words_pair){A_RELOAD, P_RELOAD});
}

static void t_schedule_every_post_that_is_held_back(ctest_t *test) {
    static const held_case cases[] = {
        {HELD_WORDS_MUST_GO, P_OLD_ONLINE}, {HELD_WORDS_LOOKS, P_LOOKING}, {HELD_WORDS_OLDER_PACK, P_OLDER_PACK},
        {HELD_WORDS_BEGUN, P_STAYS_BEGUN},
        {HELD_WORDS_AWAY_WAITS, P_AWAY}, {HELD_WORDS_AWAY, P_AWAY}, {HELD_WORDS_NOT_ARRIVED, P_NOT_ARRIVED},
        {HELD_WORDS_REFUSED, P_OLDER}, {HELD_WORDS_CAME, P_OLDER}, {HELD_WORDS_NO_CHANGE, P_OLD_ONLINE},
        {HELD_WORDS_NO_WAY, P_OLD_ONLINE}, {HELD_WORDS_TOO_LATE, P_BEGUN}, {HELD_WORDS_HIDDEN, P_HIDDEN},
        {HELD_WORDS_NO_ROOM, P_NO_ROOM}, {HELD_WORDS_STALE_CHANGED, P_EVENT_CHANGED}, {HELD_WORDS_STALE_HIDDEN, P_STAYS_HIDDEN},
        {HELD_WORDS_STALE_BEGUN, P_STAYS_BEGUN}, {HELD_WORDS_STALE_PUBLIC, P_HIDDEN}, {HELD_WORDS_BY_A_PERSON, P_BY_HAND}};
    CHECK_EQ_U64(test, sizeof cases / sizeof cases[0] + 3u, HELD_WORDS_ROWS);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        posting_view_buf *buf = said_start();
        posting_view_buf_cstr(buf, leads[1]);
        held_words_say(buf, cases[index].row);
        check_side(test, 1, cases[index].plan);
    }
}

CTEST_SUITE("press_words_posting",
            {"a_text_too_long_for_the_channel", t_posting_a_text_too_long_for_the_channel},
            {"the_four_sentences_of_the_second_reader", t_posting_the_four_sentences_of_the_second_reader},
            {"every_reason_of_the_tool_has_its_sentence", t_posting_every_reason_of_the_tool},
            {"a_closed_or_stale_post_has_its_sentence", t_posting_a_closed_or_stale_post},
            {"every_cause_of_an_approval_has_its_sentence", t_posting_every_cause_of_an_approval},
            {"every_form_of_a_picture_has_its_sentence", t_posting_every_form_of_a_picture},
            {"may_already_be_online_is_never_a_plain_no", t_posting_may_already_be_online},
            {"left_to_a_person_has_its_sentence", t_posting_left_to_a_person},
            {"a_lost_correction_has_its_sentence", t_posting_a_correction_that_is_lost},
            {"the_sheet_and_the_text_have_their_sentences", t_posting_the_sheet_and_the_text},
            {"every_state_and_closed_way_of_a_plan", t_schedule_every_state_and_closed_way},
            {"every_answer_about_the_time", t_schedule_every_answer_about_the_time},
            {"every_post_that_is_held_back", t_schedule_every_post_that_is_held_back})
