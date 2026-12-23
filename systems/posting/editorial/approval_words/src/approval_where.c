#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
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

static void put_place(posting_view_buf *buf, const posting_content_approval *found) {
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

static const char *no_new_place(const posting_content_approval *found) {
    if (found->without_number != 0) return "is not decided yet, settle the post that is online first";
    if (found->is_live != 0) return "is online already";
    if (found->edits_live != 0) return "changes the post that is live";
    if (found->older_live != 0) return "is not sent while the old post is online, because this channel cannot change that one";
    if (found->route_why == POSTING_APPROVAL_NO_ROUTE) return "goes nowhere, no rule sends this event to this channel";
    return NULL;
}

void approval_words_goes_to(posting_view_buf *buf, const posting_content_approval *found) {
    const char *said = no_new_place(found);
    if (said != NULL) {
        posting_view_buf_cstr(buf, said);
        return;
    }
    posting_view_buf_cstr(buf, "goes to ");
    put_place(buf, found);
    posting_view_buf_cstr(buf, found->route.is_story != 0 ? ", as a story" : ", as a feed post");
    if (found->route.is_test != 0) posting_view_buf_cstr(buf, ", with the TEST bot");
}

void approval_words_by_hand(posting_view_buf *buf, core_str_t number) {
    posting_view_buf_cstr(buf, "; Simple has changed nothing: the number of the message online was typed by hand or found by a look. ");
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
    posting_view_buf_cstr(buf, " is online too: its number was typed by hand or found by a look, so Simple does not change it. If it is an old copy of"
                               " this post, delete it there by hand; if it is not, leave it alone. Then call resolve as `alerts` says");
}

void approval_words_match(posting_view_buf *buf, const char *lead, const approval_words_post *post, const posting_content_approval *found) {
    resolve_words_match_first(buf, lead, posting_content_open_match(post->content, post->post_id));
    if (found->is_live != 0) return;
    posting_view_buf_cstr(buf, " After \"not_online\" this text can be scheduled: it ");
    approval_words_goes_to(buf, found);
}

bool approval_words_hidden_online(const approval_words_post *post, const posting_content_approval *found) {
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC && (found->is_live != 0 || found->older_live != 0);
}

void approval_words_hidden(posting_view_buf *buf, const approval_words_post *post) {
    const bool is_ours = post->next.typed.len == 0 && post->next.is_moved == 0;
    if (posting_content_open_match(post->content, post->post_id) != NULL) {
        posting_view_buf_cstr(buf, "the event is hidden in the calendar; whether this post is still online is the question about the message above");
        return;
    }
    posting_view_buf_cstr(buf, "the event is hidden in the calendar, but this post is still online. To take it down, ");
    if (!is_ours || !sent_place_channel_can(post->content, post->channel, EDITORIAL_CHAN_CAN_DELETE)) {
        posting_view_buf_cstr(buf, "delete it there by hand, then ");
    }
    posting_view_buf_cstr(buf, "call withdraw");
}

static void put_approved_for(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    if (posting_content_open_match(post->content, post->post_id) != NULL) {
        approval_words_match(buf, "; it waits for one question and does not go out before that: ", post, found);
        return;
    }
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
    approval_words_goes_to(buf, found);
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

void approval_words_place_line(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found) {
    posting_view_buf_cstr(buf, "place: ");
    approval_words_goes_to(buf, found);
    if ((found->marks & POSTING_ROUTE_PLACE_CHANGED) != 0 && approval_words_has_zone(content)) {
        posting_view_buf_cstr(buf, " (the destination was changed on ");
        approval_words_moment(buf, content, found->place_changed_us / 1000000);
        posting_view_buf_cstr(buf, ")");
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void approval_words_times(posting_view_buf *buf, const posting_content_state *content, const uint8_t *event_id) {
    const posting_content_event *event = posting_lines_event(content, event_id);
    if (event == NULL || event->has_core == 0) return;
    posting_view_buf_cstr(buf, "starts: ");
    approval_words_moment(buf, content, event->start_utc);
    posting_view_buf_cstr(buf, "\nends: ");
    approval_words_moment(buf, content, event->end_utc);
    posting_view_buf_raw(buf, "\n", 1u);
}

bool approval_words_put_hash(posting_view_buf *buf, const posting_content_approval *found) {
    uint8_t shown[EDITORIAL_HASH_BYTES];
    if (!approval_words_sheet_hash(found, shown)) return false;
    posting_view_buf_hex(buf, shown, sizeof shown);
    return true;
}
