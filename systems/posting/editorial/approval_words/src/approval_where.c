#include "lib/base/core/units.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static void put_brand_name(posting_view_buf *buf, uint8_t brand) {
    if (brand == 0) {
        posting_view_buf_cstr(buf, "posts without a brand");
        return;
    }
    posting_view_buf_cstr(buf, "brand ");
    posting_view_buf_u64(buf, brand);
}

static void put_rule(posting_view_buf *buf, const posting_content_approval *found) {
    if (found->route.has_place == 0) {
        posting_view_buf_cstr(buf, "nowhere yet, no place is set for this channel");
        return;
    }
    posting_view_buf_cstr(buf, found->route.has_own != 0 ? "the place set for " : "the channel's main place, no place is set for ");
    put_brand_name(buf, found->subject.brand);
    if (found->route.has_own != 0 || found->route.brand_has_place == 0) return;
    if (found->route.lang_has_place != 0) {
        posting_view_buf_cstr(buf, " for this kind of event");
        return;
    }
    posting_view_buf_cstr(buf, " in ");
    posting_view_buf_plain(buf, found->subject.lang, sizeof found->subject.lang);
}

static void put_place(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found) {
    const posting_route_ids *ids = posting_route_ids_for(&content->places, &found->subject);
    const char *before = " (";
    put_rule(buf, found);
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS && found->route.has_place != 0; kind++) {
        const posting_lines_place place = posting_lines_place_of(ids, kind, found->route.is_test);
        if (place.kind == 0) continue;
        posting_view_buf_cstr(buf, before);
        posting_lines_put_place(buf, &place);
        before = ", ";
    }
    if (*before == ',') posting_view_buf_cstr(buf, ")");
}

static const char *no_new_place(const posting_content_state *content, const posting_content_approval *found) {
    if (found->without_number != 0) return "is not decided yet, settle the post that is online first";
    if (found->is_live != 0) return "is online already";
    if (found->edits_live != 0 && posting_content_by_hand(content, found->subject.channel)) {
        return "is not sent, because this channel is worked by hand now: a person changes the post that is live";
    }
    if (found->edits_live != 0) return "changes the post that is live";
    if (found->older_live == POSTING_CONTENT_LIVE_LEAVING) return "is not sent until it is certain that the old post is gone";
    if (found->older_live != 0) return "is not sent while the old post is online, because this channel cannot change that one";
    if (found->route_why == POSTING_APPROVAL_NO_ROUTE) return "goes nowhere, no rule sends this event to this channel";
    return NULL;
}

static void put_goes_to(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found, const char *verb) {
    const char *said = no_new_place(content, found);
    if (said != NULL) {
        posting_view_buf_cstr(buf, said);
        return;
    }
    posting_view_buf_cstr(buf, verb);
    put_place(buf, content, found);
    posting_view_buf_cstr(buf, found->route.is_story != 0 ? ", as a story" : ", as a feed post");
    if (found->route.is_test != 0 && !posting_content_by_hand(content, found->subject.channel)) posting_view_buf_cstr(buf, ", with the TEST bot");
}

void approval_words_goes_to(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found) {
    put_goes_to(buf, content, found, "goes to ");
}

void approval_words_by_hand(posting_view_buf *buf, core_str_t number) {
    posting_view_buf_cstr(buf, "; Simple has changed nothing: the number of the message online was typed by hand. ");
    posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_SENTENCE);
    posting_view_buf_cstr(buf, "change it there by hand and call resolve as `alerts` says");
}

void approval_words_moved(posting_view_buf *buf, const pub_follow_next *next) {
    posting_view_buf_cstr(buf, sent_place_why(next->is_moved));
    posting_view_buf_cstr(buf, ", so Simple cannot change the old post");
}

void approval_words_beside(posting_view_buf *buf, const pub_follow_next *next) {
    if (next->own.len == 0 || next->beside.len == 0) return;
    posting_view_buf_cstr(buf, ", message ");
    posting_view_buf_plain(buf, next->own.ptr, next->own.len);
    posting_view_buf_cstr(buf, "; message ");
    posting_view_buf_plain(buf, next->beside.ptr, next->beside.len);
    posting_view_buf_cstr(buf, " is online too: its number was typed by hand, so Simple does not change it. If it is an old copy of this post, delete it"
                               " there by hand; if it is not, leave it alone. Then call resolve as `alerts` says");
}

bool approval_words_hidden_online(const approval_words_post *post, const posting_content_approval *found) {
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC && posting_content_stays_online(found);
}

void approval_words_hidden(posting_view_buf *buf, const approval_words_post *post) {
    const bool is_ours = post->next.typed.len == 0 && post->next.is_moved == 0;
    posting_view_buf_cstr(buf, "the event is hidden in the calendar, but this post is still online. To take it down, ");
    if (!is_ours || !sent_place_channel_can(post->content, post->channel, EDITORIAL_CHAN_CAN_DELETE)) {
        posting_view_buf_cstr(buf, "delete it there by hand, then call withdraw and do what its answer says");
        return;
    }
    posting_view_buf_cstr(buf, "call withdraw");
}

static void put_approved_for(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    if (found->edits_live != 0 && post->next.typed.len > 0u) {
        approval_words_by_hand(buf, post->next.typed);
        return;
    }
    if (found->edits_live != 0 && post->next.is_moved != 0) {
        posting_view_buf_cstr(buf, "; Simple has changed nothing: ");
        approval_words_moved(buf, &post->next);
        return;
    }
    posting_view_buf_cstr(buf, "; it ");
    approval_words_goes_to(buf, post->content, found);
    if (found->edits_live != 0) approval_words_beside(buf, &post->next);
}

void approval_words_approved_for(posting_view_buf *buf, const approval_words_post *post) {
    posting_content_approval found;
    if (!posting_content_approval_of(post->content, post->post_id, &found)) return;
    put_approved_for(buf, post, &found);
    if (!approval_words_hidden_online(post, &found)) return;
    posting_view_buf_cstr(buf, "; ");
    approval_words_hidden(buf, post);
}

void approval_words_place_line(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found, bool was_sent) {
    posting_view_buf_part(buf, POSTING_PART_PLACE, "place: ");
    put_goes_to(buf, content, found, was_sent ? "sent to " : "goes to ");
    if ((found->marks & POSTING_ROUTE_PLACE_CHANGED) != 0 && approval_words_has_zone(content)) {
        posting_view_buf_cstr(buf, " (the destination was changed on ");
        approval_words_moment(buf, content, found->place_changed_us / CORE_MICROS_PER_SECOND);
        posting_view_buf_cstr(buf, ")");
    }
    posting_lines_put_row_end(buf);
}

void approval_words_times(posting_view_buf *buf, const posting_content_state *content, const uint8_t *event_id) {
    const posting_content_event *event = posting_lines_event(content, event_id);
    if (event == NULL || event->has_core == 0) return;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "starts: ");
    approval_words_moment(buf, content, event->start_utc);
    posting_lines_put_row_end(buf);
    posting_view_buf_part(buf, POSTING_PART_OTHER, "ends: ");
    approval_words_moment(buf, content, event->end_utc);
    posting_lines_put_row_end(buf);
}
