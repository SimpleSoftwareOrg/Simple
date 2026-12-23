#include "systems/posting/editorial/resolve_words/resolve_words.h"

#include "systems/posting/shared/posting_utf8/posting_utf8.h"

static const char *const NO_WORDS[RESOLVE_WORDS_NO_MAX + 1] = {
    [RESOLVE_WORDS_NO_CLEAR] = "Nothing changed: it is known how this publication ended, or somebody settled it already."
                               " Call show for its state.",
    [RESOLVE_WORDS_NO_LOOKING] = "Nothing changed: Simple is still looking whether this post is online. That can take half an"
                                 " hour; alerts names it when a person is needed.",
    [RESOLVE_WORDS_NO_ARGS] = "Refused: give pub_id, and outcome as online, send_again or not_online. message and url go only"
                              " with online.",
    [RESOLVE_WORDS_NO_NUMBER] = "Refused: message must be the number of the message on this channel, written with digits only.",
    [RESOLVE_WORDS_NO_OTHER_NUMBER] = "Refused: url names another message than message does. Give only the right one.",
    [RESOLVE_WORDS_NO_TAKEN] = "Refused: that message belongs to another post on this channel. Look for this post's own message.",
    [RESOLVE_WORDS_NO_WITHDRAWN] = "Not sent again: this post was withdrawn.",
    [RESOLVE_WORDS_NO_NEWER] = "Not sent again: this post was written anew since. Call resolve with outcome \"not_online\", then"
                               " approve and schedule the new text.",
    [RESOLVE_WORDS_NO_EDIT_AGAIN] = "Not sent again: this was a change of a message that is online, and a second sending would be a"
                                    " second message. Change the message by hand on the channel and call resolve with outcome"
                                    " \"online\", or leave the old text with outcome \"not_online\".",
    [RESOLVE_WORDS_NO_DESK_AGAIN] = "Not sent again: a desk run is not repeated. Call resolve with outcome \"not_online\", then"
                                    " withdraw, edit, approve and schedule.",
    [RESOLVE_WORDS_NO_CLOCK] = "Nothing changed: the server does not know the time yet. Try again in a minute.",
    [RESOLVE_WORDS_NO_FEED_NUMBER] = "Refused: message must be the whole number of the post on this channel, two numbers with _"
                                     " between them.",
    [RESOLVE_WORDS_NO_BUSINESS_NUMBER] = "Refused: message must be the id of the post on this channel, or its whole name with"
                                         " accounts, locations and localPosts.",
    [RESOLVE_WORDS_NO_ELSEWHERE] = "Refused: that is not a message in the place this post was sent to.",
    [RESOLVE_WORDS_NO_COMPARE] = "Refused: Simple cannot tell whether that address belongs to the place this post was sent to. Give"
                                 " the number of the message as message too.",
    [RESOLVE_WORDS_NO_KNOWN] = "Refused: a changed message keeps its number, and this is not the one Simple knows. Leave message and"
                               " url out.",
    [RESOLVE_WORDS_NO_REFUSED] = "Nothing changed: the channel refused this change, so the old text is still online, unless the"
                                 " message is gone. Correct it there by hand, then call resolve with outcome \"online\"; or call withdraw to take it down.",
};

void resolve_words_settle(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, " Settle that first: call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "; it says how to check.");
}

void resolve_words_blocked(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "this post may already be online, because the channel's answer was lost.");
    resolve_words_settle(buf, pub_id);
}

void resolve_words_change_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, "Not changed: the last change of this post may already be online, because the channel's answer was lost.");
    resolve_words_settle(buf, pub_id);
}

void resolve_words_deletion_lost(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Not changed: the channel's answer to the deletion of this post was lost. Look at the channel: if the old"
                               " message is still there, delete it by hand, then call withdraw. After that, edit it.");
}

static void put_message(posting_view_buf *buf, const resolve_words_deletion *told) {
    bool has_url = told->url.ptr != NULL && told->url.len > 0;
    core_str_t name = has_url ? told->url : told->number;
    if ((told->is_moved == 0 && told->is_left == 0) || name.ptr == NULL || name.len == 0) return;
    posting_view_buf_cstr(buf, has_url ? " The message: " : " The number of the message: ");
    posting_view_buf_plain(buf, name.ptr, name.len);
}

void resolve_words_put_deletion(posting_view_buf *buf, const resolve_words_deletion *told) {
    const struct { uint8_t is_told; const char *words; } SENTENCES[] = {
        {told->is_running, "Wait: the message is being deleted. `alerts` says so if that fails."},
        {told->is_asked, "The channel is asked once more to delete the message. If it refuses again, `alerts` says so: then delete the"
                         " message there by hand and call withdraw again."},
        {told->is_moved, "This channel has another destination since the message went out, so Simple does not ask it to delete the"
                         " message. Delete it there by hand, then call withdraw again."},
        {told->is_left, "Simple has deleted nothing, delete it there by hand: this channel can no longer delete. Then call withdraw again."},
        {told->is_closed, "Simple has deleted nothing with this call. If the old message is still on the channel, delete it by hand."}};
    size_t start = buf->used;
    for (size_t index = 0; index < sizeof SENTENCES / sizeof SENTENCES[0]; index++) {
        if (SENTENCES[index].is_told == 0) continue;
        if (buf->used > start) posting_view_buf_cstr(buf, " ");
        posting_view_buf_cstr(buf, SENTENCES[index].words);
    }
    put_message(buf, told);
}

static void put_text(posting_view_buf *buf, const resolve_words_case *item) {
    size_t shown = item->text.ptr == NULL ? 0u : posting_utf8_prefix(item->text.ptr, item->text.len, RESOLVE_WORDS_TEXT_MAX);
    if (item->is_newer != 0) {
        posting_view_buf_cstr(buf, "a post of this event with an earlier text");
        return;
    }
    if (shown == 0u) {
        posting_view_buf_cstr(buf, "a post without text");
        return;
    }
    posting_view_buf_cstr(buf, "a post that begins \"");
    posting_view_buf_plain(buf, item->text.ptr, shown);
    posting_view_buf_cstr(buf, shown < item->text.len ? "...\"" : "\"");
}

void resolve_words_look(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "How to check: open ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, " and look for ");
    put_text(buf, item);
    if (item->is_edit == 0) {
        posting_view_buf_cstr(buf, ", sent soon after ");
        posting_when_put_time(buf, &item->due);
    }
    posting_view_buf_cstr(buf, ".");
}

static void put_answers(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, " Then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\", with its message number or url if you have it");
    if (item->is_edit != 0) {
        posting_view_buf_cstr(buf, "; or \"not_online\" when the old text is still there and may stay.");
        return;
    }
    if (item->is_withdrawn == 0) posting_view_buf_cstr(buf, "; or \"send_again\" when it is not there and shall go out");
    posting_view_buf_cstr(buf, "; or \"not_online\" when it is not there and nothing shall be sent.");
}

static void ask_refused(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "The channel refused to change this message, so the old text is still online, unless the message is gone, on ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ". Either correct it there by hand, so that it is ");
    put_text(buf, item);
    posting_view_buf_cstr(buf, ", then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\"; or call withdraw to take it down.");
}

void resolve_words_ask(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_refused != 0) {
        ask_refused(buf, item);
        return;
    }
    posting_view_buf_cstr(buf, item->is_edit != 0 ? "It is not known whether the changed text is online. "
                                                  : "It is not known whether this post is online. ");
    resolve_words_look(buf, item);
    put_answers(buf, item);
}

static void put_unknown_number(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->can_edit == 0 && item->can_delete == 0) posting_view_buf_cstr(buf, " Simple cannot change or delete posts on this channel.");
    else if (item->is_moved != 0) posting_view_buf_cstr(buf, " This channel has another destination since then, so Simple cannot change or"
                                                             " delete the message.");
    else posting_view_buf_cstr(buf, " Its number is not known, so Simple cannot change or delete it.");
    posting_view_buf_cstr(buf, item->is_withdrawn != 0 ? " This post was withdrawn: delete the message by hand, then call withdraw"
                                                         " once more."
                                                       : " To change or delete it, do that by hand on the channel.");
}

static const char OTHER_PLACE[] = " This channel has another destination since then, so Simple cannot change or delete the message.";

static void put_can(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_moved != 0) posting_view_buf_cstr(buf, OTHER_PLACE);
    else if (item->can_edit != 0 && item->can_delete != 0) posting_view_buf_cstr(buf, " Simple can change and delete that message.");
    else if (item->can_delete != 0) posting_view_buf_cstr(buf, " Simple can delete that message, but not change it.");
    else if (item->can_edit != 0) posting_view_buf_cstr(buf, " Simple can change that message, but not delete it.");
    else posting_view_buf_cstr(buf, " Simple cannot change or delete posts on this channel.");
}

static void put_known_number(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_withdrawn != 0 && item->can_delete == 0) {
        posting_view_buf_cstr(buf, " This post was withdrawn, and Simple cannot delete on this channel: delete the message by hand,"
                                   " then call withdraw once more.");
        return;
    }
    if (item->is_withdrawn != 0 && item->is_moved != 0) {
        posting_view_buf_cstr(buf, OTHER_PLACE);
        posting_view_buf_cstr(buf, " This post was withdrawn: delete the message by hand, then call withdraw once more.");
        return;
    }
    posting_view_buf_cstr(buf, item->is_withdrawn != 0 ? " This post was withdrawn: Simple deletes message " : " It is noted as message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, item->is_withdrawn != 0 ? " now." : ".");
    if (item->is_edit == 0) posting_view_buf_cstr(buf, " Simple did not look whether that number is right.");
    if (item->is_withdrawn == 0) put_can(buf, item);
}

static void put_corrected(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Noted: the text was corrected by hand on ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ". Simple sends nothing.");
    if (item->is_changed != 0) {
        posting_view_buf_cstr(buf, " The event or its address changed since this text was approved: look whether the text there is still right.");
    }
    if (item->number.len == 0 || item->number.ptr == NULL) return;
    posting_view_buf_cstr(buf, " It is still message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, ".");
}

void resolve_words_online(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_refused != 0) {
        put_corrected(buf, item);
        return;
    }
    posting_view_buf_cstr(buf, item->is_edit != 0 ? "Noted: the changed text is online on " : "Noted: this post is online on ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ".");
    if (item->number.len > 0 && item->number.ptr != NULL) put_known_number(buf, item);
    else put_unknown_number(buf, item);
}

void resolve_words_again(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "This post goes out once more on ");
    posting_when_put_channel(buf, &item->place);
    if (item->due.utc > item->now_utc) {
        posting_view_buf_cstr(buf, ": ");
        posting_when_put_time(buf, &item->due);
        posting_view_buf_cstr(buf, ".");
    } else {
        posting_view_buf_cstr(buf, ", at once if the channel is on.");
    }
    posting_view_buf_cstr(buf, " If the first message appears after all, delete one of them by hand. Call show to see how it went.");
}

void resolve_words_left(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_edit != 0) {
        posting_view_buf_cstr(buf, item->is_withdrawn != 0 ? "Closed: the change is not online, and this post was withdrawn. Nothing is sent."
                                                           : "Closed: the message keeps its old text. Nothing is sent.");
        return;
    }
    posting_view_buf_cstr(buf, "Closed: this post is not online. Nothing is sent.");
    if (item->is_withdrawn == 0) {
        posting_view_buf_cstr(buf, " To post it later, call withdraw, then edit, then approve, then schedule.");
    }
}

void resolve_words_close_first(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, " Settle this one first: if it is not online, call resolve with outcome \"not_online\".");
}

void resolve_words_give_up(posting_view_buf *buf) {
    resolve_words_close_first(buf);
    posting_view_buf_cstr(buf, " To post it later, then call withdraw, edit, approve and schedule.");
}

void resolve_words_refuse(posting_view_buf *buf, resolve_words_no why) {
    uint32_t place = (uint32_t)why;
    posting_view_buf_cstr(buf, NO_WORDS[place <= RESOLVE_WORDS_NO_MAX ? place : RESOLVE_WORDS_NO_CLEAR]);
}
