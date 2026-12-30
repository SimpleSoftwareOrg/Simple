#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const held_words_step STEPS[HELD_WORDS_ROWS] = {
    [HELD_WORDS_MUST_GO] = {.reason = "the old post was withdrawn and is still online, and the new text cannot go out any more",
                            .action = "withdraw",
                            .todo = "call withdraw: the channel is asked once more to delete the old message; if it refuses again, delete it there by hand"
                                    " and do what the answer says"},
    [HELD_WORDS_LOOKS] = {.reason = "Simple is still looking whether an earlier message of this post is online", .action = "none",
                          .todo = "nothing, Simple says it here when it knows"},
    [HELD_WORDS_OLDER_PACK] = {.sends = POSTING_SENDS,
                               .reason = "an older text of this post still waits in its pack, for somebody to post it by hand", .action = "none",
                               .todo = "settle the older text first, its row in waiting says how; then plan this one with schedule"},
    [HELD_WORDS_BEGUN] = {.reason = "the new text can not go out any more, because the event has begun; the old post stays online", .action = "reject",
                          .todo = "call reject; if the text that is online is wrong, correct it there by hand"},
    [HELD_WORDS_AWAY_WAITS] = {.sends = POSTING_SENDS,
                               .reason = "this channel has another destination since then, so Simple cannot change the old post", .action = "reject",
                               .todo = "if the old text is right, or you correct it there by hand, call reject; if the destination was changed by"
                                       " mistake, set it again with route_ids_set, that holds for every post that goes there: Simple then changes the"
                                       " old post by itself"},
    [HELD_WORDS_AWAY] = {.sends = POSTING_SENDS,
                         .reason = "this channel has another destination since then, so Simple cannot change the old post", .action = "reject",
                         .todo = "if the old text is right, or you correct it there by hand, call reject; if the destination was changed by mistake,"
                                 " set it again with route_ids_set, that holds for every post that goes there; then call reject, edit and approve"},
    [HELD_WORDS_NOT_ARRIVED] = {.sends = POSTING_SENDS, .reason = "the change did not arrive; the post is online with its old text", .action = "edit",
                                .todo = "to send the new text after all, call edit with it, then approve; if the old text is right, call reject"},
    [HELD_WORDS_REFUSED] = {.sends = POSTING_SENDS,
                            .reason = "an older message of this post is online, so the new text was not sent as a new post", .action = "reject",
                            .todo = "call reject, then edit and approve: then it changes that message"},
    [HELD_WORDS_CAME] = {.sends = POSTING_SENDS,
                         .reason = "this text was approved as a new post, and an older message of this post is online", .action = "reject",
                         .todo = "look at it with show; then call reject, edit and approve: then it changes that message"},
    [HELD_WORDS_NO_CHANGE] = {.sends = POSTING_SENDS,
                              .reason = "this channel cannot change a post that is online, so the new text is not sent", .action = "reject",
                              .todo = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw to take"
                                      " it down, then edit, approve and, when the event is public, schedule"},
    [HELD_WORDS_NO_WAY] = {.sends = POSTING_SENDS,
                           .reason = "this channel can neither change nor delete a post, so the new text is not sent", .action = "reject",
                           .todo = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw and do what its"
                                   " answer says; then edit, approve and, when the event is public, schedule"},
    [HELD_WORDS_BY_A_PERSON] = {.sends = POSTING_SENDS,
                                .reason = "a person posted this by hand, so Simple does not change it and the new text is not sent", .action = "reject",
                                .todo = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw and do"
                                        " what its answer says; then edit, approve and, when the event is public, schedule"},
    [HELD_WORDS_TOO_LATE] = {.reason = "not sent: the event has begun", .action = "none", .todo = "nothing, this row ends with the event"},
    [HELD_WORDS_HIDDEN] = {.sends = POSTING_SENDS, .reason = "the event is not published in the calendar", .action = "show",
                           .todo = "publish it there first; then edit, approve and schedule"},
    [HELD_WORDS_NO_ROOM] = {.reason = "nothing was sent: Simple has no room for another message", .action = "none",
                            .todo = "tell the operator; it does not go out later by itself"},
    [HELD_WORDS_SEND_REFUSED] = {.sends = POSTING_SENDS, .reason = "nothing was sent, and nothing is in the way any more", .action = "withdraw",
                                 .todo = "call withdraw, then edit, approve and schedule"},
    [HELD_WORDS_FREE] = {.sends = POSTING_SENDS, .reason = "it was held back, and nothing is in the way any more", .action = "schedule",
                         .todo = "schedule it again with at=now or a new time, or withdraw it"},
    [HELD_WORDS_STALE_CHANGED] = {.reason = "the new text does not go out any more, because the event changed; the old post stays online", .action = "show",
                                  .todo = "if its text is wrong, correct it there by hand, or call withdraw to take it down"},
    [HELD_WORDS_STALE_HIDDEN] = {.reason = "the new text does not go out any more, because the event is hidden; the old post stays online", .action = "show",
                                 .todo = "if its text is wrong, correct it there by hand, or call withdraw to take it down"},
    [HELD_WORDS_STALE_BEGUN] = {.reason = "the new text does not go out any more, because the event has begun; the old post stays online", .action = "show",
                                .todo = "nothing, this row ends with the event; to take the post down call withdraw"},
    [HELD_WORDS_STALE_PUBLIC] = {.sends = POSTING_SENDS,
                                 .reason = "the event was hidden after the approval", .action = "edit", .todo = "call edit, then approve and schedule"}
};

static bool cannot_change(const posting_out_text *text) {
    return text->is_by_person != 0 || text->can_edit == 0 || text->is_place_away != 0;
}

static bool is_stale_by_event(uint8_t why) {
    return why == POSTING_APPROVAL_EVENT_NOT_PUBLIC || why == POSTING_APPROVAL_EVENT_MOVED || why == POSTING_APPROVAL_CONTENT_CHANGED;
}

static held_words_row row_of_stale_beside_old(held_words_event event) {
    if (event == HELD_WORDS_EVENT_BEGUN) return HELD_WORDS_STALE_BEGUN;
    return event == HELD_WORDS_EVENT_HIDDEN ? HELD_WORDS_STALE_HIDDEN : HELD_WORDS_STALE_CHANGED;
}

static bool is_public_again(const held_words_case *item) {
    return item->stale_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC && item->event == HELD_WORDS_EVENT_AHEAD;
}

static held_words_row row_of_stale(const held_words_case *item) {
    if (!is_stale_by_event(item->stale_why) || item->event == HELD_WORDS_EVENT_CLOSED) return HELD_WORDS_NOTHING;
    if (item->text.out == POSTING_BOOK_OUT_NONE) return is_public_again(item) ? HELD_WORDS_STALE_PUBLIC : HELD_WORDS_NOTHING;
    if (item->text.out != POSTING_BOOK_OUT_ONLINE || item->text.is_unwanted != 0 || !cannot_change(&item->text)) return HELD_WORDS_NOTHING;
    return row_of_stale_beside_old(item->event);
}

static held_words_row row_that_cannot_change(const posting_out_text *text) {
    if (text->is_by_person != 0) return HELD_WORDS_BY_A_PERSON;
    if (text->can_edit == 0) return text->can_delete != 0 ? HELD_WORDS_NO_CHANGE : HELD_WORDS_NO_WAY;
    return text->is_change != 0 && text->own != POSTING_OUT_OWN_UNSENT ? HELD_WORDS_AWAY_WAITS : HELD_WORDS_AWAY;
}

static held_words_row row_beside_old(const held_words_case *item) {
    const posting_out_text *text = &item->text;
    if (text->own == POSTING_OUT_OWN_OPEN) return HELD_WORDS_NOTHING;
    if (cannot_change(text)) return item->event == HELD_WORDS_EVENT_BEGUN ? HELD_WORDS_BEGUN : row_that_cannot_change(text);
    if (text->own != POSTING_OUT_OWN_UNSENT) return text->is_change != 0 ? HELD_WORDS_NOTHING : HELD_WORDS_CAME;
    return text->is_change != 0 ? HELD_WORDS_NOT_ARRIVED : HELD_WORDS_REFUSED;
}

static held_words_row row_while_online(const held_words_case *item) {
    if (item->text.is_unwanted != 0) return item->event == HELD_WORDS_EVENT_AHEAD ? HELD_WORDS_NOTHING : HELD_WORDS_MUST_GO;
    if (item->event == HELD_WORDS_EVENT_CLOSED || item->event == HELD_WORDS_EVENT_HIDDEN) return HELD_WORDS_NOTHING;
    return row_beside_old(item);
}

static bool sender_refused(const posting_out_text *text) {
    return text->own == POSTING_OUT_OWN_UNSENT && text->is_change == 0 && text->is_turned_away == 0;
}

static bool is_held_back(const held_words_case *item) {
    return sender_refused(&item->text) || item->text.is_held != 0 || item->is_missed != 0 || item->text.has_room == 0;
}

static held_words_row row_when_free(const held_words_case *item) {
    const bool was_refused = sender_refused(&item->text);
    if (!is_held_back(item) || item->event == HELD_WORDS_EVENT_CLOSED) return HELD_WORDS_NOTHING;
    if (item->event == HELD_WORDS_EVENT_BEGUN) return HELD_WORDS_TOO_LATE;
    if (item->event == HELD_WORDS_EVENT_HIDDEN) return HELD_WORDS_HIDDEN;
    if (item->text.has_room == 0) return HELD_WORDS_NO_ROOM;
    if (was_refused) return HELD_WORDS_SEND_REFUSED;
    return item->may_go_out != 0 && item->text.own == POSTING_OUT_OWN_NONE ? HELD_WORDS_FREE : HELD_WORDS_NOTHING;
}

static held_words_row row_while_unsure(const held_words_case *item) {
    if (item->is_asked != 0) return HELD_WORDS_NOTHING;
    if (item->text.is_older_pack == 0) return HELD_WORDS_LOOKS;
    if (item->event == HELD_WORDS_EVENT_CLOSED) return HELD_WORDS_NOTHING;
    return item->event == HELD_WORDS_EVENT_BEGUN ? HELD_WORDS_TOO_LATE : HELD_WORDS_OLDER_PACK;
}

held_words_row held_words_row_of(const held_words_case *item) {
    if (item->text.state == EDITORIAL_POST_STALE_STATE) return row_of_stale(item);
    if (item->is_approved == 0 || item->text.own == POSTING_OUT_OWN_LIVE) return HELD_WORDS_NOTHING;
    if (item->text.own == POSTING_OUT_OWN_WENT) return HELD_WORDS_NOTHING;
    switch (item->text.out) {
    case POSTING_BOOK_OUT_ONLINE: return row_while_online(item);
    case POSTING_BOOK_OUT_LEAVING: return HELD_WORDS_NOTHING;
    case POSTING_BOOK_OUT_MAYBE: return row_while_unsure(item);
    default: return row_when_free(item);
    }
}

held_words_step held_words_step_of(held_words_row row) {
    return row < HELD_WORDS_ROWS ? STEPS[row] : STEPS[HELD_WORDS_NOTHING];
}

void held_words_say(posting_view_buf *buf, held_words_row row) {
    const held_words_step step = held_words_step_of(row);
    if (step.reason == NULL) return;
    posting_view_buf_cstr(buf, step.reason);
    posting_view_buf_cstr(buf, ". What to do: ");
    posting_view_buf_cstr(buf, step.todo);
    posting_view_buf_cstr(buf, ".");
}
