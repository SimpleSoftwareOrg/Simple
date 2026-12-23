#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static char resolve_words_room[2048];
static const uint8_t RESOLVE_WORDS_PUB[EDITORIAL_ID_BYTES] = {0x30, [15] = 1};

typedef void (*resolve_words_put)(posting_view_buf *buf, const resolve_words_case *item);

static resolve_words_case resolve_words_plain(void) {
    return (resolve_words_case){.pub_id = RESOLVE_WORDS_PUB, .place = {.channel = 2}, .due = {.utc = 1800000000},
                                .text = core_str_from_cstr("Blue Party tonight"), .now_utc = 1800000100,
                                .can_edit = 1, .can_delete = 1};
}

static const char *resolve_words_of(resolve_words_put put, const resolve_words_case *item) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    put(&buf, item);
    resolve_words_room[buf.used] = '\0';
    return resolve_words_room;
}

static void t_resolve_words_ask_names_place_text_time_and_answers(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask, &item),
                 "It is not known whether this post is online. How to check: open channel 2 and look for a post that begins"
                 " \"Blue Party tonight\", sent soon after due_utc 1800000000. Then call resolve with"
                 " pub_id=30000000000000000000000000000001 and outcome \"online\", with its message number or url if you have"
                 " it; or \"send_again\" when it is not there and shall go out; or \"not_online\" when it is not there and"
                 " nothing shall be sent.");
    item.is_withdrawn = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), "send_again") == NULL);
    item.is_edit = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask, &item),
                 "It is not known whether the changed text is online. How to check: open channel 2 and look for a post that"
                 " begins \"Blue Party tonight\". Then call resolve with pub_id=30000000000000000000000000000001 and outcome"
                 " \"online\", with its message number or url if you have it; or \"not_online\" when the old text is still"
                 " there. That means only that the change did not arrive: the post still counts as online, with its old text.");
    item.may_edit = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item),
                       "still counts as online, with its old text. After that, edit and approve send the new text once more.") != NULL);
}

static void t_resolve_words_look_names_the_old_destination(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_moved = SENT_PLACE_MOVED;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item),
                       "due_utc 1800000000. Look at the destination this channel had when the message went out on due_utc 1800000000,"
                       " not at the one it has now. Then call resolve") != NULL);
    item.place_changed.utc = 1800000060;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item),
                       " not at the one it has now. The destination was changed on due_utc 1800000060. Then call resolve") != NULL);
    item.is_edit = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item),
                       " Look at the destination this channel had when the message went out, not at the one it has now.") != NULL);
    item.is_moved = SENT_PLACE_UNKNOWN;
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item), " Simple no longer knows where this message was sent: if") != NULL);
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item),
                       " Simple no longer knows where this message was sent, so it cannot change or delete the message.") != NULL);
}

static void t_resolve_words_long_text_is_cut_between_letters(ctest_t *test) {
    char text[RESOLVE_WORDS_TEXT_MAX + 3];
    resolve_words_case item = resolve_words_plain();
    memset(text, 'a', sizeof text);
    memcpy(text + RESOLVE_WORDS_TEXT_MAX - 1, "\xC3\xA9", 2);
    item.text = (core_str_t){text, sizeof text};
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item), "\"a") != NULL);
    CHECK(test, strstr(resolve_words_room, "\xC3") == NULL);
    CHECK(test, strstr(resolve_words_room, "a...\", sent") != NULL);
    item.text = (core_str_t){text, RESOLVE_WORDS_TEXT_MAX - 1};
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item), "...") == NULL);
    item.text = (core_str_t){NULL, 5};
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item), "a post without text") != NULL);
    item.is_newer = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_look, &item), "with an earlier text") != NULL);
}

static void t_resolve_words_online_says_what_works_then(ctest_t *test) {
    static const char *const CAN[4] = {" Simple cannot change or delete posts on this channel.",
                                       " Simple does not change or delete it, because its number was typed by hand or found by a look.",
                                       " Simple does not change or delete it, because its number was typed by hand or found by a look.",
                                       " Simple does not change or delete it, because its number was typed by hand or found by a look."};
    static const char *const KNOWN[4] = {" Simple cannot change or delete posts on this channel.",
                                         " Simple can change that message, but not delete it.",
                                         " Simple can delete that message, but not change it.",
                                         " Simple can change and delete that message."};
    resolve_words_case item = resolve_words_plain();
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: this post is online on channel 2. Its number is not known, so Simple cannot change or delete it. To"
                 " change or delete it, do that by hand on the channel.");
    item.is_moved = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "has another destination since then") != NULL);
    item.can_edit = 0;
    item.can_delete = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Simple cannot change or delete posts on this channel. To") != NULL);
    item.number = core_str_from_cstr("42");
    item.is_moved = 0;
    for (uint8_t flags = 0; flags < 4; flags++) {
        item.can_edit = flags & 1u;
        item.can_delete = flags >> 1;
        CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), CAN[flags]) != NULL);
        CHECK(test, strstr(resolve_words_room, " It is noted as message 42. Simple did not look whether that number is right. S") != NULL);
        item.is_edit = 1;
        CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), KNOWN[flags]) != NULL);
        item.is_edit = 0;
    }
}

static const char *resolve_words_of_typed(void) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    resolve_words_put_deletion(&buf, &(resolve_words_deletion){.is_typed = 1});
    return resolve_words_room;
}

static void t_resolve_words_online_of_a_withdrawn_post(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_withdrawn = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "delete the message by hand, then call withdraw once more.") != NULL);
    item.number = core_str_from_cstr("42");
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item),
                       "Simple does not delete a message whose number was typed by hand or found by a look") != NULL);
    CHECK(test, strstr(resolve_words_room, "Then delete it there by hand and call withdraw once more.") != NULL);
    CHECK(test, strstr(resolve_words_of_typed(), "Simple has deleted nothing: the number of this message was typed by hand or found by a look") != NULL);
    item.can_delete = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Simple cannot delete on this channel. Look first whether message 42 ") != NULL);
    item.is_edit = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Noted: the changed text is online") != NULL);
    item.can_delete = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Simple deletes message 42 now.") != NULL);
    CHECK(test, strstr(resolve_words_room, "did not look") == NULL);
}

static void t_resolve_words_again_names_the_time_only_when_it_is_ahead(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    CHECK(test, strstr(resolve_words_of(resolve_words_again, &item), "goes out once more on channel 2, at once if the channel is on. If the") != NULL);
    item.now_utc = item.due.utc;
    CHECK(test, strstr(resolve_words_of(resolve_words_again, &item), ", at once if") != NULL);
    item.now_utc = item.due.utc - 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_again, &item), "channel 2: due_utc 1800000000. If the") != NULL);
}

static void t_resolve_words_left_says_the_next_step(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item),
                 "Closed: this post is not online. Nothing is sent. To post it later, call withdraw, then edit, then approve,"
                 " then schedule.");
    item.is_withdrawn = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item), "Closed: this post is not online. Nothing is sent.");
    item.is_edit = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item),
                 "Closed: the change is not online, and this post was withdrawn. Nothing is sent.");
    item.is_withdrawn = 0;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item),
                 "Closed: the change did not arrive. The post still counts as online, with its old text. Nothing is sent.");
    item.may_edit = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item),
                 "Closed: the change did not arrive. The post still counts as online, with its old text. Nothing is sent. To send the new text"
                 " after all, call edit with it, then approve.");
}

static void t_resolve_words_after_the_start_no_plan_is_named(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_begun = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item),
                 "Closed: this post is not online. Nothing is sent. The event has already begun, so there is nothing more to do. Only if the"
                 " event is moved to a later time can this post be planned again.");
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), "send_again") == NULL);
    CHECK(test, strstr(resolve_words_room, "\"not_online\" when it is not there") != NULL);
    item.is_withdrawn = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item), "Closed: this post is not online. Nothing is sent.");
}

static const char *resolve_words_stay_says(resolve_words_old old) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    resolve_words_stays(&buf, &old);
    return buf.overflow ? "" : resolve_words_room;
}

static void t_resolve_words_an_old_message_names_its_reason_and_one_call(ctest_t *test) {
    CHECK_EQ_STR(test, resolve_words_stay_says((resolve_words_old){.why = RESOLVE_WORDS_STAY_LOST}),
                 "The channel's answer to the deletion of this message was lost. Look at the channel: if the message is still there,"
                 " delete it by hand on the channel, then call withdraw.");
    CHECK_EQ_STR(test, resolve_words_stay_says((resolve_words_old){.beside_pub_id = RESOLVE_WORDS_PUB,
                                                                     .why = RESOLVE_WORDS_STAY_REFUSED}),
                 "The channel refused to delete this message. Look at the channel: if the message is still there, delete it by hand on the"
                 " channel, then call resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\". Do not call"
                 " withdraw, it takes down the new text.");
    CHECK(test, strstr(resolve_words_stay_says((resolve_words_old){.typed_number = core_str_from_cstr("42")}),
                       "Simple has not deleted this message. Look first whether message 42 is this post") != NULL);
    CHECK(test, strstr(resolve_words_room, "Then delete it by hand on the channel, then call withdraw.") != NULL);
}

static void t_resolve_words_a_deletion_without_a_number_says_so(ctest_t *test) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    const resolve_words_deletion told = {.is_unknown = 1};
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    resolve_words_put_deletion(&buf, &told);
    CHECK_EQ_STR(test, resolve_words_room, "Simple has deleted nothing: the number of this message is not known. Delete the message there by"
                                           " hand, then call withdraw once more.");
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    buf.used = 0;
    resolve_words_deleted(&buf);
    CHECK_EQ_STR(test, resolve_words_room, "Noted, on your word: the old message is no longer online. Simple has not looked. Nothing is sent.");
}

static void t_resolve_words_ask_whether_a_text_still_fits(ctest_t *test) {
    static const char *const words[] = {
        "The event of this post changed after the post was written. Look at the text online: if it still fits,"
        " call resolve with outcome \"online\"; if not, call edit with the new text, then approve.",
        "Noted: the text online still fits its event. The post stays as it is, and Simple asks again when the event changes again.",
        "Noted: the text online still fits its event. The event is hidden and the post is still online: the alert about that stays.",
        "Nothing changed: the button online still leads to the old address. Call edit with the text, then approve: that changes the address too.",
        "Nothing changed: the button online still leads to the old address, and Simple cannot change this post here. Change it there by hand,"
        " or call withdraw to end this post. Otherwise the alert ends with the event.",
        "Nothing changed: a newer text of this post waits or is on its way. This question ends when it is online. Call show for its state."};
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x30u};
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    for (uint32_t fit = 0; fit <= RESOLVE_WORDS_FIT_NEWER; fit++) {
        memset(resolve_words_room, 0, sizeof resolve_words_room);
        buf.used = 0;
        resolve_words_text(&buf, (resolve_words_fit)fit);
        CHECK_EQ_STR(test, resolve_words_room, words[fit]);
    }
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    buf.used = 0;
    resolve_words_text_step(&buf, pub_id);
    CHECK_EQ_STR(test, resolve_words_room, "; or, if the text online still fits, call resolve with outcome \"online\" and pub_id"
                                           " 30000000000000000000000000000000");
}

static void t_resolve_words_every_refusal_has_its_own_words(ctest_t *test) {
    static char before[RESOLVE_WORDS_NO_MAX + 1][512];
    for (uint32_t why = 0; why <= RESOLVE_WORDS_NO_MAX; why++) {
        posting_view_buf buf = {.data = before[why], .cap = sizeof before[why] - 1u};
        resolve_words_refuse(&buf, (resolve_words_no)why);
        CHECK(test, buf.used > 30 && !buf.overflow);
        for (uint32_t other = 0; other < why; other++) CHECK(test, strcmp(before[why], before[other]) != 0);
    }
}

static void t_resolve_words_the_block_names_the_call(ctest_t *test) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    resolve_words_blocked(&buf, "Not changed: ", RESOLVE_WORDS_PUB);
    resolve_words_give_up(&buf);
    resolve_words_room[buf.used] = '\0';
    CHECK_EQ_STR(test, resolve_words_room,
                 "Not changed: this post may already be online, because the channel's answer was lost. Settle that first: call"
                 " resolve with pub_id=30000000000000000000000000000001; it says how to check. Settle this one"
                 " first: if it is not online, call resolve with outcome \"not_online\". To post it later, then call"
                 " withdraw, edit, approve and schedule.");
}

static void t_resolve_words_a_refused_change_is_corrected_by_hand(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_edit = 1;
    item.is_refused = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask, &item),
                 "The channel refused to change this message, so the old text is still online, unless the message is gone, on"
                 " channel 2. Either correct it there by hand, so that it is a post that begins \"Blue Party tonight\", then call resolve with"
                 " pub_id=30000000000000000000000000000001 and outcome \"online\"; or call withdraw to take it down.");
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item), "Noted: the text was corrected by hand on channel 2. Simple sends nothing.");
    item.is_changed = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: the text was corrected by hand on channel 2. Simple sends nothing. The event or its address changed since this text"
                 " was approved: look whether the text there is still right.");
    item.is_changed = 0;
    item.number = core_str_from_cstr("42");
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: the text was corrected by hand on channel 2. Simple sends nothing. It is still message 42.");
    item.is_typed = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask, &item),
                 "Simple has changed nothing, because the number of this message was typed by hand or found by a look: the old text is still online, unless the"
                 " message is gone, on channel 2. Look first whether message 42 is this post; if it is not, leave that message alone and find"
                 " this post on the channel. Then either correct it there by hand, so that it is a post that begins \"Blue Party tonight\", then call"
                 " resolve with pub_id=30000000000000000000000000000001 and outcome \"online\" (with its number as message, if it is another one);"
                 " or call withdraw, then delete it there by hand.");
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: the text was corrected by hand on channel 2. Simple sends nothing. Simple has message 42 noted for it, a number typed by hand"
                 " or found by a look.");
}

static void t_resolve_words_a_repeated_deletion_says_what_to_do_when_it_fails(ctest_t *test) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    resolve_words_put_deletion(&buf, &(resolve_words_deletion){.is_asked = 1});
    resolve_words_room[buf.used] = '\0';
    CHECK_EQ_STR(test, resolve_words_room,
                 "The channel is asked once more to delete the message. If it refuses again, `alerts` says so: then delete the message"
                 " there by hand and call withdraw again.");
}

static void t_resolve_words_every_end_of_a_deletion_is_told(ctest_t *test) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    resolve_words_put_deletion(&buf, &(resolve_words_deletion){0});
    CHECK_EQ_U64(test, buf.used, 0);
    resolve_words_put_deletion(&buf, &(resolve_words_deletion){.is_running = 1, .is_moved = 1, .is_closed = 1});
    resolve_words_room[buf.used] = '\0';
    CHECK_EQ_STR(test, resolve_words_room,
                 "Wait: the message is being deleted. `alerts` says so if that fails. Simple has deleted nothing. This channel has another"
                 " destination since the message went out, so Simple does not ask it to delete the message. Delete it there by hand,"
                 " then call withdraw again. Simple has"
                 " deleted nothing with this call. If the old message is still on the channel, delete it by hand.");
}

static void t_resolve_words_a_message_left_to_a_person_is_named(ctest_t *test) {
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    resolve_words_deletion told = {.is_left = 1, .number = core_str_from_cstr("42")};
    resolve_words_put_deletion(&buf, &told);
    resolve_words_room[buf.used] = '\0';
    CHECK_EQ_STR(test, resolve_words_room,
                 "Simple has deleted nothing, delete it there by hand: this channel can no longer delete. Then call withdraw again."
                 " The number of the message: 42");
    told = (resolve_words_deletion){.is_moved = 1, .number = told.number, .url = core_str_from_cstr("https://example.test/42")};
    buf.used = 0;
    resolve_words_put_deletion(&buf, &told);
    resolve_words_room[buf.used] = '\0';
    CHECK(test, strstr(resolve_words_room, "then call withdraw again. The message: https://example.test/42") != NULL);
    CHECK(test, strstr(resolve_words_room, "number") == NULL);
}

static void t_resolve_words_a_moved_place_promises_nothing(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_edit = 1;
    item.is_moved = 1;
    item.can_edit = 1;
    item.can_delete = 1;
    item.number = core_str_from_cstr("42");
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: the changed text is online on channel 2. It is noted as message 42. This channel has another destination since then,"
                 " so Simple cannot change or delete the message.");
    item.is_withdrawn = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_online, &item),
                 "Noted: the changed text is online on channel 2. This channel has another destination since then, so Simple cannot change"
                 " or delete the message. This post was withdrawn: delete the message by hand, then call withdraw once more.");
}

static void t_resolve_words_a_missing_number_names_both_ways(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.next = RESOLVE_WORDS_NEXT_APPROVE;
    item.is_newer = 1;
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask_number, &item),
                 "This post is online on channel 2, but its number is not known, so Simple cannot change or delete it. How to check:"
                 " open channel 2 and look for a post of this event with an earlier text, sent soon after due_utc 1800000000. Then"
                 " call resolve with pub_id=30000000000000000000000000000001 and outcome \"online\" and its message number or url."
                 " Simple does not change or delete a message whose number was typed by hand or found by a look: when the new text is approved, change"
                 " the message there by hand. Or delete it by hand and call resolve with outcome \"not_online\";"
                 " the new text goes out as a new post when it is approved and scheduled.");
    item.can_edit = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_number, &item), "number or url. Or delete it by hand") != NULL);
    item.next = RESOLVE_WORDS_NEXT_NONE;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_number, &item), "number or url. To take it down, call withdraw.") != NULL);
}

static void t_resolve_words_name_the_step_to_the_new_text(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.number = core_str_from_cstr("42");
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Then change the message there by hand") == NULL);
    item.next = RESOLVE_WORDS_NEXT_APPROVE;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item),
                        " Now approve the new text. Look first whether message 42 is this post;") != NULL);
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_gone, &item),
                 "Noted, on your word: the old post is no longer online. Simple has not looked. If it is still there, there will be two"
                 " posts. Nothing is sent now. To post the new text, approve the new text and schedule it: it goes out as a new post.");
    item.next = RESOLVE_WORDS_NEXT_EDIT;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), " Now call edit with the new text, then approve it. Look first whether") != NULL);
    CHECK(test, strstr(resolve_words_room, "Then change the message there by hand; `alerts` says") != NULL);
    CHECK(test, strstr(resolve_words_of(resolve_words_gone, &item), "call edit with the new text, then approve it and schedule it") != NULL);
    item.can_edit = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Then change the message there by hand") == NULL);
}

static void t_resolve_words_a_taken_number_names_its_post(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {0x10};
    posting_when_place owner = {.title = core_str_from_cstr("Winter Show"), .channel = 2};
    posting_when_moment start = {.utc = 1800000000, .year = 2027, .month = 1, .day = 15, .hour = 10, .is_local = 1};
    posting_view_buf buf = {.data = resolve_words_room, .cap = sizeof resolve_words_room - 1u};
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    resolve_words_taken(&buf, post_id, &owner, &start);
    CHECK(test, strstr(resolve_words_room, "belongs to another post on this channel, the post for \"Winter Show\" that starts on ") != NULL);
    CHECK(test, strstr(resolve_words_room, "(post_id=10000000000000000000000000000000). Look for this post's own message.") != NULL);
    buf.used = 0;
    memset(resolve_words_room, 0, sizeof resolve_words_room);
    resolve_words_taken(&buf, post_id, &(posting_when_place){.channel = 2}, &(posting_when_moment){0});
    CHECK_EQ_STR(test, resolve_words_room, "Refused: that message belongs to another post on this channel"
                                           " (post_id=10000000000000000000000000000000). Look for this post's own message.");
}

static void t_resolve_words_a_possible_match_is_asked(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.number = core_str_from_cstr("42");
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_ask_match, &item),
                 "The channel's answer was lost, and a look found message 42. Simple does not know whether it is this post, so it"
                 " neither changes nor deletes it, and it sends nothing again. How to check: open channel 2 and look for a post that"
                 " begins \"Blue Party tonight\", sent soon after due_utc 1800000000. If it is this post, call resolve with"
                 " pub_id=30000000000000000000000000000001 and outcome \"online\". If it is not, leave it alone and answer"
                 " \"not_online\". If it is this post and shall not stay online, delete it there by hand and answer \"not_online\".");
    item.is_newer = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_match, &item), "a post of this event with an earlier text") != NULL);
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_match, &item), " If it is this post, call resolve") != NULL);
    item.is_behind = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_match, &item), " If it is this post, correct it there by hand (also the date and time,"
                        " if the channel shows them) and call") != NULL);
    item.is_withdrawn = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask_match, &item), "\"online\"") == NULL);
}

static void t_resolve_words_a_refused_match_names_the_way_to_a_new_post(ctest_t *test) {
    static const char *const ways[] = {[RESOLVE_WORDS_NEXT_NONE] = " To post it after all, call withdraw, then edit,",
                                       [RESOLVE_WORDS_NEXT_APPROVE] = " To post the new text, approve and schedule it",
                                       [RESOLVE_WORDS_NEXT_EDIT] = " To post it, edit, approve and schedule it"};
    resolve_words_case item = resolve_words_plain();
    item.number = core_str_from_cstr("42");
    for (uint8_t next = 0; next < sizeof ways / sizeof ways[0]; next++) {
        item.next = next;
        CHECK(test, strstr(resolve_words_of(resolve_words_no_match, &item), "Simple leaves message 42 alone and says nothing") != NULL);
        CHECK(test, strstr(resolve_words_room, ways[next]) != NULL);
    }
    item.is_begun = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_no_match, &item), "The event has begun, so nothing more has to be done.") != NULL);
    item.is_withdrawn = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_no_match, &item), "Nothing is sent now.") != NULL);
    CHECK(test, strstr(resolve_words_room, "The event has begun") == NULL);
}

static void t_resolve_words_two_online_name_the_step(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x30u};
    static char room[512];
    posting_view_buf buf = {.data = room, .cap = sizeof room - 1u};
    resolve_words_two_online(&buf, pub_id, (core_str_t){NULL, 0});
    CHECK(test, strstr(room, "Two posts are online: this old one and the new one. Delete the old one by hand on the channel") != NULL);
    CHECK(test, strstr(room, "call resolve with pub_id=30000000000000000000000000000000 and outcome \"not_online\".") != NULL);
    memset(room, 0, sizeof room);
    buf.used = 0;
    resolve_words_old_gone(&buf);
    CHECK_EQ_STR(test, room, "Noted, on your word: the old post is no longer online. Simple has not looked. The new post stays online.");
}

static void t_resolve_words_find_by_what_was_sent_and_correct_to_what_is_now(ctest_t *test) {
    static const char lost[] = "\"Blue Party tonight\", sent soon after due_utc 1800000000; the post still names due_utc 1800014400 as its start.";
    sent_words_event event = {.title = core_str_from_cstr("Winter Show"), .sent = {.utc = 1800014400}, .now = {.utc = 1800014400}};
    resolve_words_case item = resolve_words_plain();
    item.event = &event;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), "tonight\", for \"Winter Show\" that starts on due_utc 1800014400, sent soon") != NULL);
    event.now.utc = 1800100800;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), lost) != NULL);
    CHECK(test, strstr(resolve_words_room, "1800100800") == NULL);
    item.is_refused = 1;
    item.is_edit = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), "tonight\", for \"Winter Show\" that starts on due_utc 1800100800, then call") != NULL);
    CHECK(test, strstr(resolve_words_room, "1800014400") == NULL);
    item.is_refused = 0;
    event.sent.utc = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_ask, &item), "begins \"Blue Party tonight\". Then") != NULL);
}

CTEST_SUITE("resolve_words",
            {"find_by_what_was_sent_and_correct_to_what_is_now", t_resolve_words_find_by_what_was_sent_and_correct_to_what_is_now},
            {"a_taken_number_names_its_post", t_resolve_words_a_taken_number_names_its_post},
            {"a_possible_match_is_asked", t_resolve_words_a_possible_match_is_asked},
            {"a_refused_match_names_the_way_to_a_new_post", t_resolve_words_a_refused_match_names_the_way_to_a_new_post},
            {"two_online_name_the_step", t_resolve_words_two_online_name_the_step},
            {"name_the_step_to_the_new_text", t_resolve_words_name_the_step_to_the_new_text},
            {"a_missing_number_names_both_ways", t_resolve_words_a_missing_number_names_both_ways},
            {"ask_whether_a_text_still_fits", t_resolve_words_ask_whether_a_text_still_fits},
            {"every_end_of_a_deletion_is_told", t_resolve_words_every_end_of_a_deletion_is_told},
            {"a_message_left_to_a_person_is_named", t_resolve_words_a_message_left_to_a_person_is_named},
            {"a_moved_place_promises_nothing", t_resolve_words_a_moved_place_promises_nothing},
            {"a_refused_change_is_corrected_by_hand", t_resolve_words_a_refused_change_is_corrected_by_hand},
            {"a_repeated_deletion_says_what_to_do_when_it_fails", t_resolve_words_a_repeated_deletion_says_what_to_do_when_it_fails},
            {"ask_names_place_text_time_and_answers", t_resolve_words_ask_names_place_text_time_and_answers},
            {"look_names_the_old_destination", t_resolve_words_look_names_the_old_destination},
            {"long_text_is_cut_between_letters", t_resolve_words_long_text_is_cut_between_letters},
            {"online_says_what_works_then", t_resolve_words_online_says_what_works_then},
            {"online_of_a_withdrawn_post", t_resolve_words_online_of_a_withdrawn_post},
            {"again_names_the_time_only_when_it_is_ahead", t_resolve_words_again_names_the_time_only_when_it_is_ahead},
            {"left_says_the_next_step", t_resolve_words_left_says_the_next_step},
            {"after_the_start_no_plan_is_named", t_resolve_words_after_the_start_no_plan_is_named},
            {"an_old_message_names_its_reason_and_one_call", t_resolve_words_an_old_message_names_its_reason_and_one_call},
            {"a_deletion_without_a_number_says_so", t_resolve_words_a_deletion_without_a_number_says_so},
            {"every_refusal_has_its_own_words", t_resolve_words_every_refusal_has_its_own_words},
            {"the_block_names_the_call", t_resolve_words_the_block_names_the_call})
