#include "systems/posting/editorial/approval_words/approval_words.h"

#include <string.h>

#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

_Static_assert(sizeof(posting_zone_setting) == sizeof(editorial_rule_zone_set), "a zone entry is copied as it is");

static const char AGAIN[] = " To post it after all, call edit, then approve, then schedule.";

static const char NOTHING[] = " Nothing goes out for it. If a post is still live, call withdraw to take it down.";

static const char PICTURES[] = " Change the pictures with edit, then approve, then schedule.";

static const char COMPOSED_PICTURE[] = " Give another picture with compose, using only post_id and image_url, then do what"
                                       " its answer says.";

static const char AS_NEW[] = " To send it as a new post, call withdraw first, then edit, then approve, then schedule.";

static const char *const PLAIN_WORDS[APPROVAL_WORDS_NOT_HELD + 1] = {
    [POSTING_APPROVAL_NOT_APPROVED] = "nobody has approved this post.",
    [POSTING_APPROVAL_OLD_FORM] = "this post was approved before an approval covered the event's time and the button's"
                                  " address.",
    [POSTING_APPROVAL_EVENT_GONE] = "the event is no longer in the calendar.",
    [POSTING_APPROVAL_EVENT_CANCELLED] = "the event was cancelled.",
    [POSTING_APPROVAL_EVENT_NOT_PUBLIC] = "the event is not published in the calendar. Publish it there first.",
    [POSTING_APPROVAL_EVENT_OVER] = "the event is over.",
    [POSTING_APPROVAL_BUTTON_UNUSABLE] = "the button has no usable address. Check the event's page name and the channel's"
                                         " base address first.",
    [POSTING_APPROVAL_CONTENT_CHANGED] = "a picture, the event's title or its end is no longer the approved one.",
    [POSTING_APPROVAL_EDIT_ONLY] = "this approval was given to change the post that is live, not to send a new one.",
    [POSTING_APPROVAL_PICTURE_UNUSABLE] = "a picture has no address under the picture base, so the post would go out"
                                          " without it.",
    [APPROVAL_WORDS_NOT_HELD] = "the server keeps the newest 128 posts ready to send, and this one is not among them."
};

static bool zone_of(const posting_content_state *content, posting_zone_setting *zone) {
    if (content == NULL || content->has_zone == 0) return false;
    memcpy(zone, &content->zone, sizeof *zone);
    return posting_zone_valid(zone);
}

static void put_moment(posting_view_buf *buf, const posting_content_state *content, int64_t utc) {
    posting_zone_setting zone;
    post_local_date local;
    posting_when_moment moment = {.utc = utc};
    if (zone_of(content, &zone) && posting_zone_local_date(&zone, utc, &local)) {
        moment = (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                       .hour = local.hour, .minute = local.minute, .weekday = local.weekday,
                                       .is_local = 1u};
        posting_when_put_time(buf, &moment);
        return;
    }
    posting_view_buf_cstr(buf, "start_utc ");
    posting_view_buf_i64(buf, utc);
}

void approval_words_button(posting_view_buf *buf, const posting_content_button *button) {
    switch (button->status) {
    case POSTING_CONTENT_BUTTON_ADDRESS: posting_view_buf_plain(buf, button->address, button->len); return;
    case POSTING_CONTENT_BUTTON_BAD_BASE: posting_view_buf_cstr(buf, "none (the channel's base address is wrong)"); return;
    case POSTING_CONTENT_BUTTON_NO_SLUG: posting_view_buf_cstr(buf, "none (the event has no page name)"); return;
    case POSTING_CONTENT_BUTTON_BAD_SLUG: posting_view_buf_cstr(buf, "none (the event's page name is wrong)"); return;
    default: posting_view_buf_cstr(buf, "none"); return;
    }
}

void approval_words_addresses(posting_view_buf *buf, const posting_content_approval *found) {
    posting_view_buf_cstr(buf, "from ");
    approval_words_button(buf, &found->approved);
    posting_view_buf_cstr(buf, " to ");
    approval_words_button(buf, &found->current);
}

static uint8_t with_pictures(const posting_content_approval *found, uint8_t why) {
    return why != POSTING_APPROVAL_OK ? why : found->pictures_why;
}

uint8_t approval_words_send_why(const posting_content_approval *found) {
    return with_pictures(found, found->send_why);
}

uint8_t approval_words_why(const posting_content_approval *found, uint8_t state) {
    if (state == EDITORIAL_POST_DRAFT) return with_pictures(found, found->event_why);
    if (state != EDITORIAL_POST_APPROVED_STATE && state != EDITORIAL_POST_SCHEDULED_STATE) return found->lost_why;
    if (found->for_edit != 0 && found->edit_why == POSTING_APPROVAL_OK) return POSTING_APPROVAL_OK;
    return approval_words_send_why(found);
}

static void say_moved(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, "the event was moved from ");
    put_moment(buf, item->content, item->found->written_start_utc);
    posting_view_buf_cstr(buf, " to ");
    put_moment(buf, item->content, item->found->event_start_utc);
    posting_view_buf_cstr(buf, " after this post was written.");
}

static void say_address(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, "the button's address changed ");
    approval_words_addresses(buf, item->found);
    posting_view_buf_cstr(buf, " after this post was approved.");
}

static void say_too_many(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, "the post has ");
    posting_view_buf_u64(buf, item->found->picture_count);
    posting_view_buf_cstr(buf, " pictures, but its channel sends at most ");
    posting_view_buf_u64(buf, item->found->picture_max);
    posting_view_buf_cstr(buf, " in one post.");
}

static const char *what_to_do(uint8_t why) {
    if (why == POSTING_APPROVAL_PICTURE_UNUSABLE || why == POSTING_APPROVAL_PICTURES_OVER) return PICTURES;
    if (why == POSTING_APPROVAL_EVENT_CANCELLED || why == POSTING_APPROVAL_EVENT_GONE) return NOTHING;
    if (why == POSTING_APPROVAL_EVENT_OVER) return NOTHING;
    return why == POSTING_APPROVAL_EDIT_ONLY ? AS_NEW : AGAIN;
}

static const char *advice_of(const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_PICTURE_UNUSABLE && item->composed != 0) return COMPOSED_PICTURE;
    return what_to_do(item->why);
}

void approval_words_put_why(posting_view_buf *buf, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OK || item->why > APPROVAL_WORDS_NOT_HELD) return;
    if (item->why == POSTING_APPROVAL_EVENT_MOVED && item->found != NULL) say_moved(buf, item);
    if (item->why == POSTING_APPROVAL_BUTTON_CHANGED && item->found != NULL) say_address(buf, item);
    if (item->why == POSTING_APPROVAL_PICTURES_OVER && item->found != NULL) say_too_many(buf, item);
    if (PLAIN_WORDS[item->why] != NULL) posting_view_buf_cstr(buf, PLAIN_WORDS[item->why]);
}

void approval_words_say(posting_view_buf *buf, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OK || item->why > APPROVAL_WORDS_NOT_HELD) return;
    posting_view_buf_cstr(buf, item->lead);
    approval_words_put_why(buf, item);
    posting_view_buf_cstr(buf, advice_of(item));
}
