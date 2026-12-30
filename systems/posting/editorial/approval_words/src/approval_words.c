#include "systems/posting/editorial/approval_words/approval_words.h"

#include <string.h>

#include "systems/posting/editorial/approval_words/src/approval_named.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

_Static_assert(sizeof(posting_zone_setting) == sizeof(editorial_rule_zone_set), "a zone entry is copied as it is");
_Static_assert(POSTING_EVENT_SEATS == 128, "the words give the places of the event books");
static const char AGAIN[] = " To post it after all, call edit, then approve, then schedule.";

static const char AGAIN_QUIET[] = " To post it after all, call edit, then approve; every day left before the event is a quiet day.";

static const char HIDDEN_AGAIN[] = " Publish the event in the calendar first; then call edit, then approve, then schedule.";

static const char HIDDEN_AGAIN_QUIET[] = " Publish the event in the calendar first; then call edit, then approve; every day left"
                                         " before the event is a quiet day.";

static const char HIDDEN_APPROVE_AGAIN[] = " Publish the event in the calendar first; then approve it again, then call schedule.";

static const char HIDDEN_APPROVE_AGAIN_QUIET[] = " Publish the event in the calendar first; then approve it again; every day left"
                                                 " before the event is a quiet day.";

static const char HIDDEN_START_ANEW[] = " Publish the event in the calendar first; then call withdraw, then edit, then approve, then schedule.";

static const char HIDDEN_START_ANEW_QUIET[] = " Publish the event in the calendar first; then call withdraw, then edit, then approve;"
                                              " every day left before the event is a quiet day.";

static const char OVER[] = " The event is over, nothing to do.";
static const char BEGUN[] = " The event has begun, so nothing can go out for it any more.";
static const char BEGUN_CORRECT[] = " The event has begun, so no new post goes out for it. To correct the one online, call edit, then approve.";

static const char WAIT_FOR_SHOW[] = " Wait a minute, then call show: it says where the post stands.";

static const char NO_NUMBER_WAY[] = " To correct it, call resolve, it says how to give the number or how to send the new text as a new post.";

static const char NOTHING[] = " Nothing goes out for it. If a post is still live, call withdraw to take it down.";

static const char ALL_GONE[] = " Nothing goes out for it.";

static const char PICTURES[] = " Change the pictures with edit, then approve, then schedule.";

static const char JPEG_PICTURE[] = " Give the event a .jpg or .jpeg picture in the calendar, or name another picture with edit. Or an owner sets"
                                   " a picture form that ends in .jpeg: posting_rule_set with kind image_form and a prefix such as jpeg/*.jpeg."
                                   " Then approve, then schedule.";

static const char JPEG_SETTING[] = " An owner sets media_formats of this channel to 1 with posting_channel_desc_set. Then approve, then schedule.";

static const char PICTURE_FORM_UNSET[] = " An owner sets the channel's picture form: posting_rule_set with kind image_form. Or name another picture"
                                         " with edit. Then approve, then schedule.";

static const char COMPOSED_PICTURE[] = " Give another picture with compose, using only post_id and image_url, then do what its answer says.";

static const char APPROVE_AGAIN[] = " To post it after all, approve it again, then call schedule.";

static const char APPROVE_AGAIN_QUIET[] = " To post it after all, approve it again; every day left before the event is a quiet day.";

static const char START_ANEW[] = " To post it after all, call withdraw, then edit, then approve, then schedule.";

static const char START_ANEW_QUIET[] = " To post it after all, call withdraw, then edit, then approve; every day left before"
                                       " the event is a quiet day.";

static const char CHANGE_IT[] = " Look at it with show, then approve it again for that message.";

static const char APPROVE_ALONE[] = " To post it after all, approve it again; `schedule` is not needed.";

static const char NOT_NOW[] = " Nothing goes out for it for now.";

static const char AS_NEW[] = " To send it as a new post, call withdraw first, then edit, then approve, then schedule.";

static const char KEPT[] = " This channel cannot take a post down, so the approved text goes to the post that is online. To send a new one,"
                           " write it with compose.";

static const char OLD_DOWN_FIRST[] = " Take the old post down first: call withdraw; if an alert then says that it is still online, do what the"
                                     " alert says. Then call edit, approve and schedule.";

static const char OLD_LEAVING[] = "the old post was withdrawn, and it is not certain yet that it is gone, so the new text is not sent.";

static const char PACK_WAITS[] = "an older text of this post still waits in its pack, for somebody to post it by hand.";

static const char SETTLE_THE_PACK[] = " Settle the older text first, its row in waiting says how.";

static const char WAIT_FOR_OLD[] = " If `alerts` says that the old post may still be online, do what it says; otherwise wait until it is deleted. Then"
                                   " approve the new text, if nobody has yet, and call schedule.";

static const char WRITE_TEXT[] = " Call edit with text set to the whole text of the post, then approve, then schedule.";
static const char PICTURES_QUIET[] = " Change the pictures with edit, then approve; every day left before the event is a quiet day.";

static const char JPEG_PICTURE_QUIET[] = " Give the event a .jpg or .jpeg picture in the calendar, or name another picture with edit. Or an owner"
                                         " sets a picture form that ends in .jpeg: posting_rule_set with kind image_form and a prefix such as"
                                         " jpeg/*.jpeg. Then approve; every day left before the event is a quiet day.";

static const char JPEG_SETTING_QUIET[] = " An owner sets media_formats of this channel to 1 with posting_channel_desc_set. Then approve; every"
                                         " day left before the event is a quiet day.";

static const char PICTURE_FORM_UNSET_QUIET[] = " An owner sets the channel's picture form: posting_rule_set with kind image_form. Or name another"
                                               " picture with edit. Then approve; every day left before the event is a quiet day.";

static const char AS_NEW_QUIET[] = " To send it as a new post, call withdraw first, then edit, then approve; every day left before the event is a"
                                   " quiet day.";

static const char OLD_DOWN_FIRST_QUIET[] = " Take the old post down first: call withdraw; if an alert then says that it is still online, do what"
                                           " the alert says. Then call edit, approve; every day left before the event is a quiet day.";

static const char WAIT_FOR_OLD_QUIET[] = " If `alerts` says that the old post may still be online, do what it says; otherwise wait until it is"
                                         " deleted. Then approve the new text, if nobody has yet; every day left before the event is a quiet day.";

static const char WRITE_TEXT_QUIET[] = " Call edit with text set to the whole text of the post, then approve; every day left before the event is a"
                                       " quiet day.";
static const char BY_HAND[] = " If it is online, correct or delete it there by hand.";

static const char TOO_LONG[] = "with this channel's picture prefix, the address of a picture is too long, so the post would go out"
                               " without it.";

static const char CLOSE_IT[] = " Call withdraw to close this post.";

static const char REJECT_IT[] = " Call reject to close the new text, then the post that is online stays as it is.";

static const char LEAVE_IT[] = " The post that is online stays as it is; withdraw would take it back.";

static const char WAIT_FOR_ANSWER[] = " Wait a minute, then call waiting: it names the next step.";

static const char TELL_OPERATOR[] = " Tell the operator; it does not go out later by itself.";

static const char WAS_HIDDEN[] = "the event was hidden in the calendar after the approval, and it is published again.";

static const char *const PLAIN_WORDS[APPROVAL_WORDS_WHYS] = {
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
    [POSTING_APPROVAL_NO_ROUTE] = "no rule sends this event to this channel any more (its brand or kind changed, or the rule was"
                                  " switched off). To post it all the same, write it with compose.",
    [POSTING_APPROVAL_EVENT_NO_ROOM] = "an event of this post is in the calendar, but posting has no room for it (it holds 128). Once fewer are coming,"
                                       " change that event in the calendar: then it is taken in.",
    [POSTING_APPROVAL_EVENT_UNKNOWN] = "posting does not hold this event; it may have been removed, or there was no room for it"
                                       " (it holds 128).",
    [POSTING_APPROVAL_UNCLEAR] = "this post may already be online, because the channel gave no clear answer.",
    [POSTING_APPROVAL_EVENT_BEGUN] = "the event has begun, so the post is not sent a second time.",
    [POSTING_APPROVAL_NO_NUMBER] = "Simple cannot change the post that is online, because its number is not known.",
    [POSTING_APPROVAL_NO_TEXT] = "the text of this post is empty.",
    [POSTING_APPROVAL_OLD_ONLINE] = "this channel cannot change the post that is online, so the new text is not sent.",
    [POSTING_APPROVAL_OLD_CAME] = "this text was approved as a new post, and then an older message of this post turned out to be online.",
    [APPROVAL_WORDS_NOT_HELD] = "the server's list of posts is full and does not hold this one, so Simple can neither send it nor change"
                                " or delete it.",
    [APPROVAL_WORDS_BEGUN] = "the event has begun, and a new post goes out only before the start, so nothing can go out for it any more.",
    [APPROVAL_WORDS_BEING_SENT] = "it is being sent right now, and the channel has not answered yet.",
    [APPROVAL_WORDS_NO_ROOM] = "nothing was sent: Simple has no room for another message."
};

static bool zone_of(const posting_content_state *content, posting_zone_setting *zone) {
    if (content == NULL || content->has_zone == 0) return false;
    memcpy(zone, &content->zone, sizeof *zone);
    return posting_zone_valid(zone);
}

bool approval_words_has_zone(const posting_content_state *content) {
    posting_zone_setting zone;
    return zone_of(content, &zone);
}

void approval_words_moment(posting_view_buf *buf, const posting_content_state *content, int64_t utc) {
    static const posting_zone_setting world = {0};
    posting_zone_setting zone;
    post_local_date local;
    const bool has_zone = zone_of(content, &zone);
    posting_when_moment moment;
    if (!posting_zone_local_date(has_zone ? &zone : &world, utc, &local)) {
        posting_view_buf_cstr(buf, "start_utc ");
        posting_view_buf_i64(buf, utc);
        return;
    }
    moment = (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                   .hour = local.hour, .minute = local.minute, .weekday = local.weekday,
                                   .is_local = 1u};
    posting_when_put_time(buf, &moment);
    if (!has_zone) posting_view_buf_cstr(buf, " UTC");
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
    if (found->send_why == POSTING_APPROVAL_SETUP_CHANGED && found->pictures_why != POSTING_APPROVAL_OK) return found->pictures_why;
    return with_pictures(found, found->send_why);
}

uint8_t approval_words_too_late(const posting_content_approval *found) {
    if (found->edits_live != 0) return POSTING_APPROVAL_OK;
    if (found->event_why == POSTING_APPROVAL_EVENT_OVER) return POSTING_APPROVAL_EVENT_OVER;
    if (found->phase == POSTING_PHASE_AHEAD) return POSTING_APPROVAL_OK;
    if (found->event_why == POSTING_APPROVAL_EVENT_GONE || found->event_why == POSTING_APPROVAL_EVENT_CANCELLED) return found->event_why;
    return found->phase == POSTING_PHASE_OVER ? POSTING_APPROVAL_EVENT_OVER : APPROVAL_WORDS_BEGUN;
}

static uint8_t to_approve_why(const posting_content_approval *found) {
    const uint8_t late = approval_words_too_late(found);
    if (late != POSTING_APPROVAL_OK) return late;
    return found->event_why != POSTING_APPROVAL_OK ? found->event_why : with_pictures(found, found->route_why);
}

static uint8_t again_why(const posting_content_approval *found) {
    return found->lost_why == POSTING_APPROVAL_OLD_CAME ? POSTING_APPROVAL_OLD_CAME : POSTING_APPROVAL_SETUP_CHANGED;
}

uint8_t approval_words_why(const posting_content_approval *found, uint8_t state) {
    uint8_t why = to_approve_why(found);
    if (state == EDITORIAL_POST_DRAFT) return why;
    if (state == EDITORIAL_POST_WITHDRAWN_STATE && found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) {
        return POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    }
    if (found->approve_again != 0) return why != POSTING_APPROVAL_OK ? why : again_why(found);
    if (state != EDITORIAL_POST_APPROVED_STATE && state != EDITORIAL_POST_SCHEDULED_STATE) return found->lost_why;
    if (found->for_edit != 0 && found->edit_why == POSTING_APPROVAL_OK) return POSTING_APPROVAL_OK;
    return approval_words_send_why(found);
}

static void say_moved(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, "the event was moved from ");
    approval_words_moment(buf, item->content, item->found->written_start_utc);
    posting_view_buf_cstr(buf, " to ");
    approval_words_moment(buf, item->content, item->found->event_start_utc);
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
    static const char *const ways[APPROVAL_WORDS_WHYS] = {
        [POSTING_APPROVAL_PICTURE_UNUSABLE] = PICTURES, [POSTING_APPROVAL_PICTURES_OVER] = PICTURES,
        [POSTING_APPROVAL_EVENT_CANCELLED] = NOTHING, [POSTING_APPROVAL_EVENT_GONE] = NOTHING,
        [POSTING_APPROVAL_EVENT_NOT_PUBLIC] = "",
        [POSTING_APPROVAL_EVENT_OVER] = NOTHING, [POSTING_APPROVAL_EVENT_BEGUN] = NOTHING, [POSTING_APPROVAL_EVENT_NO_ROOM] = NOT_NOW,
        [POSTING_APPROVAL_EVENT_UNKNOWN] = NOT_NOW, [POSTING_APPROVAL_NO_ROUTE] = "",
        [POSTING_APPROVAL_OTHER_BRANDS] = "",
        [POSTING_APPROVAL_EDIT_ONLY] = AS_NEW, [POSTING_APPROVAL_NO_TEXT] = WRITE_TEXT, [POSTING_APPROVAL_OLD_ONLINE] = OLD_DOWN_FIRST,
        [POSTING_APPROVAL_OLD_CAME] = CHANGE_IT, [APPROVAL_WORDS_BEING_SENT] = WAIT_FOR_ANSWER,
        [APPROVAL_WORDS_NOT_HELD] = BY_HAND, [APPROVAL_WORDS_NO_ROOM] = TELL_OPERATOR, [APPROVAL_WORDS_NAMED_OFF] = ""
    };
    return why >= APPROVAL_WORDS_WHYS || ways[why] == NULL ? AGAIN : ways[why];
}

static const char *form_advice(const approval_words_case *item) {
    if (item->form == POSTING_PICTURE_FORM_SETTING) return JPEG_SETTING;
    if (item->composed != 0) return COMPOSED_PICTURE;
    return item->form >= POSTING_PICTURE_FORM_NOT_LISTED ? PICTURE_FORM_UNSET : JPEG_PICTURE;
}

static const char *begun_advice(const approval_words_case *item) {
    if (item->found == NULL || !post_moves_is_online(item->found)) {
        return item->state == EDITORIAL_POST_WITHDRAWN_STATE ? NOTHING : CLOSE_IT;
    }
    return item->state == EDITORIAL_POST_DRAFT ? REJECT_IT : LEAVE_IT;
}

static bool is_leaving(const approval_words_case *item) {
    return item->why == POSTING_APPROVAL_OLD_ONLINE && item->found != NULL && item->found->older_live == POSTING_CONTENT_LIVE_LEAVING;
}

static const char *old_post_advice(const approval_words_case *item) {
    if (is_leaving(item) && item->found->phase == POSTING_PHASE_AHEAD) return WAIT_FOR_OLD;
    if (item->why == POSTING_APPROVAL_EDIT_ONLY && item->found->older_live == POSTING_CONTENT_LIVE_KEPT) return KEPT;
    if (item->why == POSTING_APPROVAL_OLD_ONLINE && item->found->phase != POSTING_PHASE_AHEAD) return LEAVE_IT;
    return what_to_do(item->why);
}

static bool is_still_approved(const approval_words_case *item) {
    return item->state == EDITORIAL_POST_APPROVED_STATE || item->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const char *setup_advice(const approval_words_case *item) {
    const bool is_ended = item->state == EDITORIAL_POST_WITHDRAWN_STATE || item->state == EDITORIAL_POST_REJECTED_STATE;
    if (is_ended || item->will.kind == APPROVAL_WORDS_CANNOT) return AGAIN;
    return item->will.kind > APPROVAL_WORDS_NEEDS_SCHEDULE ? APPROVE_ALONE : APPROVE_AGAIN;
}

static const char *draft_advice(const approval_words_case *item) {
    if (item->why == APPROVAL_WORDS_PICTURE_FORM) return form_advice(item);
    if (item->why == APPROVAL_WORDS_BEGUN) return begun_advice(item);
    if (item->why == POSTING_APPROVAL_PICTURE_UNUSABLE && item->composed != 0) return COMPOSED_PICTURE;
    if (item->why == POSTING_APPROVAL_SETUP_CHANGED) return setup_advice(item);
    return item->found == NULL ? what_to_do(item->why) : old_post_advice(item);
}

static bool is_moved_online(const approval_words_case *item) {
    return (item->why == POSTING_APPROVAL_BUTTON_CHANGED || item->why == POSTING_APPROVAL_SETUP_CHANGED) &&
           item->found->place_moved != 0 && posting_content_stays_online(item->found);
}

static bool is_sent_again(const char *advice) {
    return advice == AGAIN || advice == APPROVE_AGAIN || advice == APPROVE_ALONE;
}

static const char *approved_advice(const approval_words_case *item) {
    if (item->found == NULL) return START_ANEW;
    if (item->found->phase != POSTING_PHASE_AHEAD) return begun_advice(item);
    return posting_content_stays_online(item->found) ? AGAIN : START_ANEW;
}

static bool is_only_a_pack(const approval_words_case *item) {
    return item->why == POSTING_APPROVAL_UNCLEAR && item->is_older_pack != 0 && item->settle_pub == NULL;
}

const char *approval_words_no_number_way(void) {
    return NO_NUMBER_WAY;
}

static bool number_unknown_call(const approval_words_case *item) {
    return approval_words_call_without_number(item->content, item->post_id);
}

static bool event_is_over(const approval_words_case *item) {
    return item->found != NULL && item->found->phase == POSTING_PHASE_OVER;
}

static bool event_has_begun(const approval_words_case *item) {
    return item->found != NULL && item->found->phase == POSTING_PHASE_BEGUN;
}

static bool event_is_hidden(const approval_words_case *item) {
    return item->found != NULL && item->found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

static const char *hidden_advice_of(const char *advice) {
    if (advice == AGAIN) return HIDDEN_AGAIN;
    if (advice == APPROVE_AGAIN) return HIDDEN_APPROVE_AGAIN;
    if (advice == START_ANEW) return HIDDEN_START_ANEW;
    return advice;
}

static const char *open_advice_of(const approval_words_case *item) {
    const char *advice = is_only_a_pack(item) ? SETTLE_THE_PACK : draft_advice(item);
    if (advice == NOTHING && item->is_gone != 0) return item->why == APPROVAL_WORDS_BEGUN ? "" : ALL_GONE;
    if (item->found != NULL && is_moved_online(item)) return "";
    return is_still_approved(item) && is_sent_again(advice) ? approved_advice(item) : advice;
}

static const char *called_advice_of(const char *advice, const approval_words_case *item) {
    if (item->state == EDITORIAL_POST_WITHDRAWN_STATE || item->state == EDITORIAL_POST_REJECTED_STATE) return advice;
    return hidden_advice_of(advice);
}

static bool may_send_again(const char *advice) {
    return advice == AGAIN || advice == APPROVE_AGAIN || advice == START_ANEW;
}

static bool text_may_be_out(const approval_words_case *item) {
    return posting_content_out_of_any(item->content, item->post_id).out != POSTING_BOOK_OUT_NONE;
}

static bool can_be_corrected(const posting_content_approval *found) {
    return found->edits_live != 0 || (found->is_live != 0 && found->can_edit != 0);
}

static const char *begun_words(const approval_words_case *item) {
    if (can_be_corrected(item->found)) return BEGUN_CORRECT;
    if (post_moves_is_online(item->found)) return LEAVE_IT;
    return text_may_be_out(item) ? "" : BEGUN;
}

static const char *waiting_advice(const char *advice, const approval_words_case *item) {
    if (may_send_again(advice) && number_unknown_call(item)) return WAIT_FOR_SHOW;
    if (item->found != NULL && item->found->without_number != 0) return NO_NUMBER_WAY;
    return !event_is_hidden(item) && event_has_begun(item) && may_send_again(advice) ? begun_words(item) : NULL;
}

static const char *over_advice(const char *advice, const approval_words_case *item) {
    if (post_moves_is_online(item->found) || can_be_corrected(item->found)) return may_send_again(advice) ? LEAVE_IT : advice;
    if (item->found->older_live != 0 || number_unknown_call(item)) return advice;
    return text_may_be_out(item) ? "" : OVER;
}

static const char *advice_of(const approval_words_case *item) {
    const char *advice = open_advice_of(item), *waiting = waiting_advice(advice, item);
    if (waiting != NULL) return waiting;
    if (event_is_over(item) && item->why != POSTING_APPROVAL_EVENT_OVER) return over_advice(advice, item);
    return event_is_hidden(item) ? called_advice_of(advice, item) : advice;
}

static const char *plain_words_of(const approval_words_case *item) {
    if (is_leaving(item)) return OLD_LEAVING;
    if (is_only_a_pack(item)) return PACK_WAITS;
    if (item->why == POSTING_APPROVAL_EVENT_NOT_PUBLIC && item->found != NULL) {
        if (item->found->phase != POSTING_PHASE_AHEAD) return "the event is not published in the calendar.";
        if (item->found->event_why == POSTING_APPROVAL_OK) return WAS_HIDDEN;
    }
    return item->why == POSTING_APPROVAL_PICTURE_UNUSABLE && item->too_long != 0 ? TOO_LONG : PLAIN_WORDS[item->why];
}

static void say_form(posting_view_buf *buf, const approval_words_case *item) {
    posting_picture_form_text words = posting_picture_form_words(item->form);
    if (item->why == APPROVAL_WORDS_NAMED_OFF) approval_named_say(buf, item);
    if (item->why != APPROVAL_WORDS_PICTURE_FORM) return;
    if (words.start == NULL) words = posting_picture_form_words(POSTING_PICTURE_FORM_ENDING);
    posting_view_buf_cstr(buf, words.start);
    posting_view_buf_cstr(buf, words.rest);
    posting_view_buf_cstr(buf, ".");
}

static void say_with_facts(posting_view_buf *buf, const approval_words_case *item) {
    switch (item->why) {
    case POSTING_APPROVAL_EVENT_MOVED: say_moved(buf, item); return;
    case POSTING_APPROVAL_BUTTON_CHANGED: say_address(buf, item); return;
    case POSTING_APPROVAL_PICTURES_OVER: say_too_many(buf, item); return;
    case POSTING_APPROVAL_SETUP_CHANGED: approval_words_setup(buf, item); return;
    case POSTING_APPROVAL_OTHER_BRANDS: approval_words_other_brands(buf, item->found); return;
    default: say_form(buf, item); return;
    }
}

void approval_words_put_why(posting_view_buf *buf, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OK || item->why >= APPROVAL_WORDS_WHYS) return;
    if (item->found != NULL) say_with_facts(buf, item);
    if (plain_words_of(item) != NULL) posting_view_buf_cstr(buf, plain_words_of(item));
}

static bool needs_wait_or_settle(posting_view_buf *buf, const approval_words_case *item) {
    if (item->why == APPROVAL_WORDS_BEING_SENT || item->is_sending != 0) {
        posting_view_buf_cstr(buf, WAIT_FOR_ANSWER);
        return true;
    }
    if (item->settle_pub != NULL) {
        resolve_words_settle(buf, item->settle_pub, posting_content_is_looked_for(item->content, item->settle_pub));
        return true;
    }
    return false;
}

static const char *const QUIET_FROM[] = {
    AGAIN, APPROVE_AGAIN, START_ANEW, HIDDEN_AGAIN, HIDDEN_APPROVE_AGAIN, HIDDEN_START_ANEW,
    PICTURES, JPEG_PICTURE, JPEG_SETTING, PICTURE_FORM_UNSET, AS_NEW, OLD_DOWN_FIRST, WAIT_FOR_OLD, WRITE_TEXT
};

static const char *const QUIET_TO[] = {
    AGAIN_QUIET, APPROVE_AGAIN_QUIET, START_ANEW_QUIET, HIDDEN_AGAIN_QUIET, HIDDEN_APPROVE_AGAIN_QUIET,
    HIDDEN_START_ANEW_QUIET, PICTURES_QUIET, JPEG_PICTURE_QUIET, JPEG_SETTING_QUIET, PICTURE_FORM_UNSET_QUIET,
    AS_NEW_QUIET, OLD_DOWN_FIRST_QUIET, WAIT_FOR_OLD_QUIET, WRITE_TEXT_QUIET
};

static const char *quiet_advice_of(const char *advice, uint8_t all_quiet) {
    if (all_quiet == 0u) return advice;
    for (size_t index = 0u; index < sizeof QUIET_FROM / sizeof QUIET_FROM[0]; index++) {
        if (advice == QUIET_FROM[index]) return QUIET_TO[index];
    }
    return advice;
}

void approval_words_say(posting_view_buf *buf, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OK || item->why >= APPROVAL_WORDS_WHYS) return;
    posting_view_buf_cstr(buf, item->lead);
    approval_words_put_why(buf, item);
    if (needs_wait_or_settle(buf, item)) return;
    if (item->online != 0 && !is_leaving(item)) approval_words_online(buf, item);
    else posting_view_buf_cstr(buf, quiet_advice_of(advice_of(item), item->all_quiet));
}
