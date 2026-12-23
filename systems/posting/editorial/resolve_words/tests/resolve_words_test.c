#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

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
                 " there and may stay.");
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
    }
}

static void t_resolve_words_online_of_a_withdrawn_post(ctest_t *test) {
    resolve_words_case item = resolve_words_plain();
    item.is_withdrawn = 1;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "delete the message by hand, then call withdraw once more.") != NULL);
    item.number = core_str_from_cstr("42");
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Simple deletes message 42 now. Simple did not look whether") != NULL);
    item.can_delete = 0;
    CHECK(test, strstr(resolve_words_of(resolve_words_online, &item), "Simple cannot delete on this channel: delete") != NULL);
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
    CHECK_EQ_STR(test, resolve_words_of(resolve_words_left, &item), "Closed: the message keeps its old text. Nothing is sent.");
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
                 "Wait: the message is being deleted. `alerts` says so if that fails. This channel has another destination since the message"
                 " went out, so Simple does not ask it to delete the message. Delete it there by hand, then call withdraw again. Simple has"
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

CTEST_SUITE("resolve_words",
            {"every_end_of_a_deletion_is_told", t_resolve_words_every_end_of_a_deletion_is_told},
            {"a_message_left_to_a_person_is_named", t_resolve_words_a_message_left_to_a_person_is_named},
            {"a_moved_place_promises_nothing", t_resolve_words_a_moved_place_promises_nothing},
            {"a_refused_change_is_corrected_by_hand", t_resolve_words_a_refused_change_is_corrected_by_hand},
            {"a_repeated_deletion_says_what_to_do_when_it_fails", t_resolve_words_a_repeated_deletion_says_what_to_do_when_it_fails},
            {"ask_names_place_text_time_and_answers", t_resolve_words_ask_names_place_text_time_and_answers},
            {"long_text_is_cut_between_letters", t_resolve_words_long_text_is_cut_between_letters},
            {"online_says_what_works_then", t_resolve_words_online_says_what_works_then},
            {"online_of_a_withdrawn_post", t_resolve_words_online_of_a_withdrawn_post},
            {"again_names_the_time_only_when_it_is_ahead", t_resolve_words_again_names_the_time_only_when_it_is_ahead},
            {"left_says_the_next_step", t_resolve_words_left_says_the_next_step},
            {"every_refusal_has_its_own_words", t_resolve_words_every_refusal_has_its_own_words},
            {"the_block_names_the_call", t_resolve_words_the_block_names_the_call})
