#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/resolve_words/src/resolve_words_internal.h"

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

static const char *const NO_WORDS[RESOLVE_WORDS_NO_MAX + 1] = {
    [RESOLVE_WORDS_NO_CLEAR] = "Nothing changed: it is known how this publication ended, or somebody settled it already."
                               " Nothing is left to do for it. If the post needs something else, `alerts` or `waiting` names it.",
    [RESOLVE_WORDS_NO_LOOKING] = "Nothing changed: Simple is still looking whether this post is online. That can take half an"
                                 " hour; alerts names it when a person is needed.",
    [RESOLVE_WORDS_NO_OPEN] = "Nothing changed: it is not known yet how this publication ends, or somebody settled it already. Wait a"
                              " minute, then call alerts: it names this post when a person is needed.",
    [RESOLVE_WORDS_NO_WAITS] = "Nothing changed: this publication waits for a person, and `resolve` does not settle it. `waiting` names"
                               " the step.",
    [RESOLVE_WORDS_NO_ARGS] = "Refused: give pub_id, and outcome as online, send_again or not_online. message and url go only"
                              " with online.",
    [RESOLVE_WORDS_NO_NUMBER] = "Refused: message must be the number of the message on this channel, written with digits only.",
    [RESOLVE_WORDS_NO_OTHER_NUMBER] = "Refused: url names another message than message does. Give only the right one.",
    [RESOLVE_WORDS_NO_TAKEN] = "Refused: that message belongs to another post on this channel. Look for this post's own message.",
    [RESOLVE_WORDS_NO_WITHDRAWN] = "Not sent again: this post was withdrawn.",
    [RESOLVE_WORDS_NO_NEWER] = "Not sent again: this post was written anew since. Call resolve with outcome \"not_online\", then"
                               " approve and schedule the new text.",
    [RESOLVE_WORDS_NO_EDIT_AGAIN] = "Not sent again: this was a change of a message that is online, and a second sending would be a"
                                    " second message. If the old text is still there, call resolve with outcome \"not_online\":"
                                    " that means only that the change did not arrive. After that, until the event is over, edit and"
                                    " approve send the new text once more. Or change the message by hand on the channel and call"
                                    " resolve with outcome \"online\".",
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
    [RESOLVE_WORDS_NO_TYPED] = "Nothing changed: the number of this message was typed by hand, so Simple did not change it, and the old"
                               " text is still online, unless the message is gone.",
    [RESOLVE_WORDS_NO_UNSENT] = "Nothing changed: Simple did not send this post, and it sends nothing on a channel that is worked by hand."
                                " Post it there by hand, then call resolve with outcome \"online\"; or call withdraw if nobody shall post it.",
    [RESOLVE_WORDS_NO_ONLY_NUMBER] = "Nothing changed: this post is online, only its number is missing. Call resolve with only pub_id;"
                                     " it says what can be done.",
    [RESOLVE_WORDS_NO_NEW_TEXT] = "Nothing changed: this post is noted as online, and no new text of it waits. To take it down, call"
                                  " withdraw.",
    [RESOLVE_WORDS_NO_STILL_LIVE] = "Nothing changed: it is known that this post is online, or somebody settled it already. If its message"
                                    " is gone from the channel, call withdraw, then do what its answer says.",
    [RESOLVE_WORDS_NO_LEAVING] = "Nothing changed: this post was withdrawn, and Simple is still deleting its message from the channel, so"
                                 " no word about the message counts now. When the deletion is done, the new text can be approved;"
                                 " if you still see the message on the channel then, delete it there by hand first. If a person has to"
                                 " look, `alerts` says so.",
    [RESOLVE_WORDS_NO_WITHDRAWN_LIVE] = "Nothing changed: this post was withdrawn, and its number is not known. Delete it by hand on the"
                                        " channel if it is still there, then do what `alerts` says.",
};

void resolve_words_settle(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    if (is_looking) {
        posting_view_buf_cstr(buf, " Simple is still looking whether it is online, which can take half an hour; `alerts` names it when"
                                   " a person is needed, and it then names resolve.");
        return;
    }
    posting_view_buf_cstr(buf, " Settle that first: call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "; it says how to check.");
}

void resolve_words_blocked(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "this post may already be online, because the channel's answer was lost.");
    resolve_words_settle(buf, pub_id, is_looking);
}

void resolve_words_change_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    posting_view_buf_cstr(buf, "Not changed: the last change of this post may already be online, because the channel's answer was lost.");
    resolve_words_settle(buf, pub_id, is_looking);
}

static void put_sentence_look(posting_view_buf *buf, core_str_t number) {
    posting_view_put_look_first(buf, number, POSTING_LINES_LOOK_SENTENCE);
}

void resolve_words_put_gone_call(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, "call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"not_online\". Until then the message counts as online.");
}

void resolve_words_deletion_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, "Not changed: the channel's answer to the deletion of this post was lost. Look at the channel: if the old"
                               " message is still there, delete it by hand; then ");
    resolve_words_put_gone_call(buf, pub_id);
    posting_view_buf_cstr(buf, " After that, edit it.");
}

static void put_delete_by_hand(posting_view_buf *buf, core_str_t number, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, " ");
    put_sentence_look(buf, number);
    posting_view_buf_cstr(buf, "delete it there by hand and ");
    resolve_words_put_gone_call(buf, pub_id);
}

static void put_message(posting_view_buf *buf, const resolve_words_deletion *told) {
    bool has_url = told->url.ptr != NULL && told->url.len > 0;
    core_str_t name = has_url ? told->url : told->number;
    if ((told->is_moved == 0 && told->is_left == 0) || name.ptr == NULL || name.len == 0) return;
    posting_view_buf_cstr(buf, has_url ? " The message: " : " The number of the message: ");
    posting_view_buf_plain(buf, name.ptr, name.len);
}

static const char ASKED_AGAIN[] = "The channel is asked once more to delete the message. If it refuses again, `alerts` says what to do.";

static const char *const DELETION_WORDS[] = {
    "Simple has deleted nothing: the number of this message was typed by hand, and Simple did not look whether it"
    " is right.",
    "Simple has deleted nothing: it cannot delete posts on this channel. Delete the message there by hand, then ",
    "Simple has deleted nothing. This channel has another destination since the message went out, so Simple does not ask it to delete the"
    " message. Delete it there by hand, then ",
    "Simple has deleted nothing: it cannot delete posts on this channel any more. Delete the message there by hand, then ",
    "Simple has deleted nothing with this call: the old message may still be online. Look at the channel: if it is still there, delete it by"
    " hand; then ",
    "Simple has deleted nothing: the number of this message is not known. Delete the message there by hand, then "
};

static void put_said(posting_view_buf *buf, uint8_t is_told, const char *words) {
    if (is_told == 0) return;
    if (buf->used > 0) posting_view_buf_cstr(buf, " ");
    posting_view_buf_cstr(buf, words);
}

void resolve_words_put_deletion(posting_view_buf *buf, const resolve_words_deletion *told) {
    const uint8_t is_told[] = {told->is_typed, told->is_never, told->is_moved, told->is_left, told->is_stuck, told->is_unknown};
    resolve_words_put_held(buf, told);
    put_said(buf, told->is_running, "Wait: the message is being deleted. `alerts` says so if that fails.");
    put_said(buf, told->is_asked, ASKED_AGAIN);
    for (size_t index = 0; told->gone_pub_id != NULL && index < sizeof is_told / sizeof is_told[0]; index++) {
        if (is_told[index] == 0) continue;
        put_said(buf, 1u, DELETION_WORDS[index]);
        if (index == 0) put_delete_by_hand(buf, told->number, told->gone_pub_id);
        else resolve_words_put_gone_call(buf, told->gone_pub_id);
    }
    put_message(buf, told);
}

static void put_correct_there(posting_view_buf *buf, core_str_t number) {
    posting_view_buf_cstr(buf, "Not changed: this post is live, and the number of its message was typed by hand, so Simple does not change or"
                               " delete it. ");
    put_sentence_look(buf, number);
    posting_view_buf_cstr(buf, "correct it there by hand.");
}

void resolve_words_typed_number_begun(posting_view_buf *buf, core_str_t number) {
    put_correct_there(buf, number);
    posting_view_buf_cstr(buf, " The event has begun, so no new post goes out.");
}

void resolve_words_typed_number_edit(posting_view_buf *buf, core_str_t number) {
    put_correct_there(buf, number);
    posting_view_buf_cstr(buf, " Or, for a new post, call withdraw and do what its answer says. After that, edit,"
                               " approve and schedule: it goes out as a new post.");
}

void resolve_words_typed_number_left(posting_view_buf *buf, core_str_t number) {
    posting_view_buf_cstr(buf, "Not changed: the message of this withdrawn post is still online, as far as Simple knows, and its number was typed by"
                               " hand, so Simple does not change or delete it.");
    posting_view_buf_cstr(buf, " ");
    put_sentence_look(buf, number);
    posting_view_buf_cstr(buf, "delete it there by hand and call resolve as `alerts` says. After that, edit it.");
}

void resolve_words_taken(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_when_place *owner,
                         const posting_when_moment *start) {
    posting_view_buf_cstr(buf, "Refused: that message belongs to another post on this channel");
    if (owner->title.ptr != NULL && owner->title.len > 0) {
        posting_view_buf_cstr(buf, ", the post for \"");
        posting_view_buf_plain(buf, owner->title.ptr, owner->title.len);
        posting_view_buf_cstr(buf, "\"");
    }
    if (start->utc > 0) {
        posting_view_buf_cstr(buf, " that starts on ");
        posting_when_put_time(buf, start);
    }
    posting_view_buf_id(buf, " (post_id=", post_id);
    posting_view_buf_cstr(buf, "). Look for this post's own message.");
}

static const char OTHER_NUMBER[] = " (with its number as message, if it is another one)";

void resolve_words_typed_kept(posting_view_buf *buf, core_str_t number) {
    resolve_words_refuse(buf, RESOLVE_WORDS_NO_TYPED);
    posting_view_buf_cstr(buf, " ");
    put_sentence_look(buf, number);
    posting_view_buf_cstr(buf, "correct it there by hand and call resolve with outcome \"online\"");
    posting_view_buf_cstr(buf, OTHER_NUMBER);
    posting_view_buf_cstr(buf, "; or call withdraw, then delete it there by hand.");
}

void resolve_words_put_text(posting_view_buf *buf, const resolve_words_case *item) {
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

static void put_old_place(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_moved == SENT_PLACE_HOLDS) return;
    if (item->is_moved == SENT_PLACE_UNKNOWN) {
        posting_view_buf_cstr(buf, " Simple no longer knows where this message was sent: if this channel had another destination then, look"
                                   " there, not at the one it has now.");
        return;
    }
    posting_view_buf_cstr(buf, " Look at the destination this channel had when the message went out");
    if (item->is_edit == 0) {
        posting_view_buf_cstr(buf, " on ");
        posting_when_put_time(buf, &item->due);
    }
    posting_view_buf_cstr(buf, ", not at the one it has now.");
}

void resolve_words_look(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "How to check: open ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, " and look for ");
    resolve_words_put_text(buf, item);
    if (sent_words_is_known(item->event) && !sent_words_differ(item->event)) sent_words_put_event(buf, item->event, ", for ");
    if (item->is_edit == 0) {
        posting_view_buf_cstr(buf, ", sent soon after ");
        posting_when_put_time(buf, &item->due);
    }
    sent_words_put_old(buf, item->event);
    posting_view_buf_cstr(buf, ".");
    put_old_place(buf, item);
}

static void put_answers(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, " Then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\", with its message number or url if you have it");
    if (item->is_edit != 0) {
        posting_view_buf_cstr(buf, "; or \"not_online\" when the old text is still there. That means only that the change did not arrive: the post"
                                   " still counts as online, with its old text.");
        if (item->may_edit != 0) posting_view_buf_cstr(buf, " After that, edit and approve send the new text once more.");
        return;
    }
    if (item->is_withdrawn == 0 && item->is_begun == 0) posting_view_buf_cstr(buf, "; or \"send_again\" when it is not there and shall go out");
    posting_view_buf_cstr(buf, "; or \"not_online\" when it is not there and nothing shall be sent.");
}

static void ask_refused(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, resolve_words_why_refused(item));
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ". ");
    if (item->is_typed != 0) put_sentence_look(buf, item->number);
    posting_view_buf_cstr(buf, item->is_typed != 0 ? "either correct it there by hand, so that it is " : "Either correct it there by hand, so that it is ");
    resolve_words_put_text(buf, item);
    sent_words_put_event(buf, item->event, ", for ");
    posting_view_buf_cstr(buf, ", then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\"");
    if (item->is_typed != 0) posting_view_buf_cstr(buf, OTHER_NUMBER);
    posting_view_buf_cstr(buf, "; or call withdraw");
    posting_view_buf_cstr(buf, item->can_delete != 0 && item->is_typed == 0 ? " to take it down." : ", then delete it there by hand.");
}

void resolve_words_ask(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_refused != 0) {
        ask_refused(buf, item);
        return;
    }
    posting_view_buf_cstr(buf, item->is_edit != 0 ? "It is not known whether the changed text is online. "
                                                  : "It is not known whether this post is online. ");
    resolve_words_look(buf, item);
    if (item->place_changed.utc > 0) {
        posting_view_buf_cstr(buf, " The destination was changed on ");
        posting_when_put_time(buf, &item->place_changed);
        posting_view_buf_cstr(buf, ".");
    }
    put_answers(buf, item);
}

static const char *way_to_the_new_text(uint8_t next) {
    static const char *const WAYS[] = {"", "approve the new text", "call edit with the new text, then approve it"};
    return next < sizeof WAYS / sizeof WAYS[0] ? WAYS[next] : "";
}

static bool has_typed_number(const resolve_words_case *item) {
    return item->number.len > 0 && (item->is_edit == 0 || item->is_typed != 0);
}

static void put_replaces(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->next == RESOLVE_WORDS_NEXT_NONE || item->can_edit == 0) return;
    posting_view_buf_cstr(buf, " Now ");
    posting_view_buf_cstr(buf, way_to_the_new_text(item->next));
    if (!has_typed_number(item)) {
        posting_view_buf_cstr(buf, ": it replaces the old one.");
        return;
    }
    posting_view_buf_cstr(buf, ". ");
    put_sentence_look(buf, item->number);
    posting_view_buf_cstr(buf, "change the message there by hand; `alerts` says how to close that.");
}

void resolve_words_ask_number(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "This post is online on ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ", but its number is not known, so Simple cannot change or delete it. ");
    resolve_words_look(buf, item);
    posting_view_buf_cstr(buf, " Then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\" and its message number or url");
    if (item->next == RESOLVE_WORDS_NEXT_NONE) {
        posting_view_buf_cstr(buf, ". To take it down, call withdraw.");
        return;
    }
    posting_view_buf_cstr(buf, item->can_edit != 0 ? ". Simple does not change or delete a message whose number was"
                                                     " typed by hand: when the new text is approved, change the message there by hand." : ".");
    posting_view_buf_cstr(buf, " Or delete it by hand and call resolve with outcome \"not_online\"; the new text goes out as a new post"
                               " when it is approved and scheduled.");
}

void resolve_words_gone(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Noted, on your word: the old post is no longer online. Simple has not looked. If it is still there, there will be"
                               " two posts. Nothing is sent now. To post the new text, ");
    posting_view_buf_cstr(buf, way_to_the_new_text(item->next));
    posting_view_buf_cstr(buf, " and schedule it: it goes out as a new post.");
}

void resolve_words_two_online(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], core_str_t typed_number) {
    posting_view_buf_cstr(buf, "Two posts are online: this old one and the new one. ");
    if (typed_number.len > 0) put_sentence_look(buf, typed_number);
    posting_view_buf_cstr(buf, typed_number.len > 0 ? "delete" : "Delete");
    posting_view_buf_cstr(buf, " the old one by hand on the channel, then call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"not_online\".");
}

static void put_stay_why(posting_view_buf *buf, resolve_words_stay why) {
    static const char *const WHY[] = {"Simple has not deleted this message.", "The channel's answer to the deletion of this message was lost.",
                                      "The channel refused to delete this message."};
    if (why == RESOLVE_WORDS_STAY_NOT_FOUND) {
        posting_view_buf_cstr(buf, posting_alerts_seen_not_found_words());
        posting_view_buf_cstr(buf, "; ");
        return;
    }
    posting_view_buf_cstr(buf, WHY[(uint32_t)why < sizeof WHY / sizeof WHY[0] ? (uint32_t)why : 0u]);
    posting_view_buf_cstr(buf, " ");
}

void resolve_words_stays(posting_view_buf *buf, const resolve_words_old *old) {
    const char *look = old->why == RESOLVE_WORDS_STAY_NOT_FOUND ? "if the message is still there, "
                                                                : "Look at the channel: if the message is still there, ";
    put_stay_why(buf, old->why);
    if (old->typed_number.len > 0) put_sentence_look(buf, old->typed_number);
    else posting_view_buf_cstr(buf, look);
    posting_view_buf_cstr(buf, "delete it there by hand, then ");
    resolve_words_put_gone_call(buf, old->pub_id);
    if (old->is_beside != 0) posting_view_buf_cstr(buf, " Do not call withdraw, it takes down the new text.");
}

void resolve_words_deleted(posting_view_buf *buf, bool new_text_waits) {
    posting_view_buf_cstr(buf, "Noted, on your word: the old message is no longer online. Simple has not looked. Nothing is sent.");
    if (new_text_waits) posting_view_buf_cstr(buf, " The approved new text has no time yet: call schedule to send it.");
}

static void put_other_place(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, item->is_moved == SENT_PLACE_UNKNOWN ? " Simple no longer knows where this message was sent, so it cannot change or"
                                                                      " delete the message."
                                                                    : " This channel has another destination since then, so Simple cannot change"
                                                                      " or delete the message.");
}

static void put_unknown_number(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->can_edit == 0 && item->can_delete == 0) posting_view_buf_cstr(buf, " Simple cannot change or delete posts on this channel.");
    else if (item->is_moved != 0) put_other_place(buf, item);
    else posting_view_buf_cstr(buf, " Its number is not known, so Simple cannot change or delete it.");
    if (item->is_withdrawn == 0) {
        posting_view_buf_cstr(buf, " To change or delete it, do that by hand on the channel.");
        return;
    }
    posting_view_buf_cstr(buf, " This post was withdrawn: delete the message by hand, then ");
    resolve_words_put_gone_call(buf, item->pub_id);
}

static void put_can(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_moved != 0) {
        put_other_place(buf, item);
        return;
    }
    if (has_typed_number(item) && (item->can_edit != 0 || item->can_delete != 0)) {
        posting_view_buf_cstr(buf, " Simple does not change or delete it, because its number was typed by hand.");
        return;
    }
    if (item->can_edit != 0 && item->can_delete != 0) posting_view_buf_cstr(buf, " Simple can change and delete that message.");
    else if (item->can_delete != 0) posting_view_buf_cstr(buf, " Simple can delete that message, but not change it.");
    else if (item->can_edit != 0) posting_view_buf_cstr(buf, " Simple can change that message, but not delete it.");
    else posting_view_buf_cstr(buf, " Simple cannot change or delete posts on this channel.");
}

static void put_withdrawn_typed(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->can_delete == 0) posting_view_buf_cstr(buf, " This post was withdrawn, and Simple cannot delete on this channel.");
    else posting_view_buf_cstr(buf, " This post was withdrawn. Simple does not delete a message whose number was typed by hand.");
    put_delete_by_hand(buf, item->number, item->pub_id);
}

static void put_withdrawn(posting_view_buf *buf, const resolve_words_case *item) {
    if (has_typed_number(item)) {
        put_withdrawn_typed(buf, item);
    } else if (item->can_delete == 0) {
        posting_view_buf_cstr(buf, " This post was withdrawn, and Simple cannot delete on this channel: delete the message by hand, then ");
        resolve_words_put_gone_call(buf, item->pub_id);
    } else if (item->is_moved != 0) {
        put_other_place(buf, item);
        posting_view_buf_cstr(buf, " This post was withdrawn: delete the message by hand, then ");
        resolve_words_put_gone_call(buf, item->pub_id);
    } else {
        posting_view_buf_cstr(buf, " This post was withdrawn: Simple deletes message ");
        posting_view_buf_plain(buf, item->number.ptr, item->number.len);
        posting_view_buf_cstr(buf, " now.");
    }
}

static void put_known_number(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_withdrawn != 0) {
        put_withdrawn(buf, item);
        return;
    }
    posting_view_buf_cstr(buf, " It is noted as message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, ".");
    if (item->is_edit == 0) posting_view_buf_cstr(buf, " Simple did not look whether that number is right.");
    put_can(buf, item);
    put_replaces(buf, item);
}

static void put_corrected(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Noted: the text was corrected by hand on ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, ". Simple sends nothing.");
    if (item->is_changed != 0) {
        posting_view_buf_cstr(buf, " The event or its address changed since this text was approved: look whether the text there is still right.");
    }
    if (item->number.len == 0 || item->number.ptr == NULL) return;
    posting_view_buf_cstr(buf, item->is_typed != 0 ? " Simple has message " : " It is still message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, item->is_typed != 0 ? " noted for it, a number typed by hand." : ".");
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

void resolve_words_left(posting_view_buf *buf, const resolve_words_case *item) {
    if (item->is_edit != 0) {
        posting_view_buf_cstr(buf, item->is_withdrawn != 0 ? "Closed: the change is not online, and this post was withdrawn. Nothing is sent."
                                                           : "Closed: the change did not arrive. The post still counts as online, with its old text. Nothing"
                                                             " is sent.");
        if (item->may_edit != 0) posting_view_buf_cstr(buf, " To send the new text after all, call edit with it, then approve.");
        return;
    }
    posting_view_buf_cstr(buf, "Closed: this post is not online. Nothing is sent.");
    if (item->is_withdrawn == 0 && item->is_begun != 0) {
        posting_view_buf_cstr(buf, " The event has already begun, so there is nothing more to do. Only if the event is moved to a later time can"
                                   " this post be planned again.");
    } else if (item->is_withdrawn == 0) {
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
