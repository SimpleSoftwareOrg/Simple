#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum { OUT_CHANNEL = 3, OUT_OTHER_CHANNEL = 4, OUT_DUE = 1000 };

static posting_book_pub out_pubs[POSTING_BOOK_PUBS];
static const uint8_t out_post[POSTING_BOOK_ID_BYTES] = {7};
static const uint8_t out_other_post[POSTING_BOOK_ID_BYTES] = {8};

static posting_book_pub *out_row(uint8_t number, uint8_t state) {
    posting_book_pub *pub = &out_pubs[number];
    memset(pub, 0, sizeof *pub);
    pub->pub_id[0] = number;
    pub->pub_id[1] = 1;
    memcpy(pub->post_id, out_post, sizeof out_post);
    pub->channel = OUT_CHANNEL;
    pub->revision = number;
    pub->mode = POSTING_BOOK_MODE_API;
    pub->due_utc = OUT_DUE;
    pub->state = state;
    pub->used = 1;
    return pub;
}

static posting_book_answer out_ask(const uint8_t *own) {
    return posting_book_out_of(out_pubs, &(posting_book_question){.post_id = out_post, .own_pub_id = own, .channel = OUT_CHANNEL});
}

static posting_book_pub *out_only(uint8_t state) {
    memset(out_pubs, 0, sizeof out_pubs);
    return out_row(1, state);
}

static void t_out_a_live_message_is_online(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
    CHECK(test, out_ask(NULL).pub == pub);
    CHECK_EQ_U64(test, out_ask(NULL).has_room, 1);
    out_row(2, POSTING_BOOK_PUB_DUE)->due_utc = 0;
    CHECK(test, out_ask(NULL).pub == pub);
    out_pubs[2].state = POSTING_BOOK_PUB_FAILED;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
}

static void t_out_a_message_with_a_deletion_leaves(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_RUNS);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_LEAVING);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_LOST);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_LEAVING);
    pub->is_closed = 1;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_a_refused_deletion_stays_wanted_after_any_approval(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_REFUSED);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, out_ask(NULL).is_unwanted, 1);
    posting_book_note_approved(out_pubs, out_post, false);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_REFUSED);
    CHECK_EQ_U64(test, out_ask(NULL).is_unwanted, 1);
    posting_book_note_approved(out_pubs, out_post, false);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, out_ask(NULL).is_unwanted, 1);
}

static void t_out_a_message_that_cannot_be_deleted_is_wanted_after_a_change(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    posting_book_note_unwanted(out_pubs, out_post, false);
    CHECK_EQ_U64(test, pub->deletion, POSTING_BOOK_DELETION_NOT_POSSIBLE);
    CHECK_EQ_U64(test, out_ask(NULL).is_unwanted, 1);
    posting_book_note_approved(out_pubs, out_post, false);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_REFUSED);
    CHECK_EQ_U64(test, pub->deletion, POSTING_BOOK_DELETION_NOT_POSSIBLE);
    posting_book_note_approved(out_pubs, out_post, true);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, out_ask(NULL).is_unwanted, 0);
}

static void t_out_a_refusal_stands_when_the_channel_loses_the_deletion(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    posting_book_note_deletion(pub, POSTING_BOOK_DELETION_REFUSED);
    posting_book_note_approved(out_pubs, out_post, false);
    posting_book_note_unwanted(out_pubs, out_post, false);
    CHECK_EQ_U64(test, pub->deletion, POSTING_BOOK_DELETION_REFUSED);
    posting_book_note_unwanted(out_pubs, out_post, true);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_LEAVING);
}

static void t_out_a_late_change_keeps_what_was_decided_about_the_deletion(ctest_t *test) {
    for (uint32_t deletion = POSTING_BOOK_DELETION_NONE; deletion <= POSTING_BOOK_DELETION_KEPT; deletion++) {
        const bool is_taken = deletion != POSTING_BOOK_DELETION_NONE && deletion != POSTING_BOOK_DELETION_KEPT;
        posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
        posting_book_pub *change = out_row(2, POSTING_BOOK_PUB_LIVE);
        change->due_utc = 0;
        change->remote_id_bytes = 1;
        pub->deletion = deletion & UINT8_MAX;
        posting_book_note_late_change(out_pubs, change);
        CHECK_EQ_U64(test, change->deletion, is_taken ? deletion : POSTING_BOOK_DELETION_NONE);
        change->deletion = POSTING_BOOK_DELETION_NONE;
        pub->is_closed = 1;
        posting_book_note_late_change(out_pubs, change);
        CHECK_EQ_U64(test, change->deletion, POSTING_BOOK_DELETION_NONE);
    }
}

static void t_out_a_replaced_message_counts_only_without_its_heir(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    posting_book_note_replaced(out_pubs, pub->pub_id);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_ONLINE);
    out_row(2, POSTING_BOOK_PUB_LIVE)->due_utc = 0;
    posting_book_note_replaced(out_pubs, pub->pub_id);
    CHECK(test, out_ask(NULL).pub == &out_pubs[2]);
    out_pubs[2].is_closed = 1;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_a_call_that_is_out_or_lost_is_maybe(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_DUE);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
    posting_book_note_call(pub);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
    posting_book_note_call_ended(pub, POSTING_BOOK_CALL_ANSWERED_LIVE);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
    posting_book_note_call_ended(pub, POSTING_BOOK_CALL_LEFT_NOTHING);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
    pub->state = POSTING_BOOK_PUB_IN_FLIGHT;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
    pub->mode = POSTING_BOOK_MODE_DESK;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
}

static void t_out_a_lost_call_stays_lost_after_a_refused_one(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_IN_FLIGHT);
    posting_book_note_call(pub);
    posting_book_note_call_ended(pub, POSTING_BOOK_CALL_LOST);
    posting_book_note_call(pub);
    posting_book_note_call_ended(pub, POSTING_BOOK_CALL_LEFT_NOTHING);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
    posting_book_note_settled(pub);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_a_wait_for_a_person_is_maybe_but_for_the_desk_text(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_WAITS);
    for (uint8_t reason = POSTING_BOOK_WAIT_MANUAL; reason <= POSTING_BOOK_WAIT_DESK_CONTENT; reason++) {
        pub->wait_reason = reason;
        CHECK_EQ_U64(test, out_ask(NULL).out, reason == POSTING_BOOK_WAIT_DESK_CONTENT ? POSTING_BOOK_OUT_NONE : POSTING_BOOK_OUT_MAYBE);
    }
    pub->state = POSTING_BOOK_PUB_UNKNOWN;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
    pub->state = POSTING_BOOK_PUB_FAILED;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_a_change_never_counts_by_itself(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_UNKNOWN);
    pub->due_utc = 0;
    posting_book_note_call(pub);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_the_strongest_answer_wins_in_any_order(ctest_t *test) {
    memset(out_pubs, 0, sizeof out_pubs);
    out_row(3, POSTING_BOOK_PUB_UNKNOWN);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_MAYBE);
    out_row(2, POSTING_BOOK_PUB_LIVE)->deletion = POSTING_BOOK_DELETION_RUNS;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_LEAVING);
    out_row(1, POSTING_BOOK_PUB_LIVE);
    CHECK(test, out_ask(NULL).pub == &out_pubs[1]);
    out_row(4, POSTING_BOOK_PUB_LIVE);
    CHECK(test, out_ask(NULL).pub == &out_pubs[4]);
}

static void t_out_own_row_other_posts_and_channels_do_not_count(ctest_t *test) {
    posting_book_pub *pub = out_only(POSTING_BOOK_PUB_LIVE);
    CHECK_EQ_U64(test, out_ask(pub->pub_id).out, POSTING_BOOK_OUT_NONE);
    CHECK_EQ_U64(test, out_ask(pub->pub_id).has_own_row, 1);
    CHECK_EQ_U64(test, out_ask(out_other_post).has_own_row, 0);
    pub->channel = OUT_OTHER_CHANNEL;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
    pub->channel = OUT_CHANNEL;
    memcpy(pub->post_id, out_other_post, sizeof out_other_post);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
}

static void t_out_a_full_book_still_names_the_message(ctest_t *test) {
    posting_book_pub *pub;
    memset(out_pubs, 0, sizeof out_pubs);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) out_pubs[slot].used = 1;
    CHECK_EQ_U64(test, out_ask(NULL).has_room, 0);
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_NONE);
    pub = out_row(200, POSTING_BOOK_PUB_LIVE);
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    CHECK_EQ_U64(test, out_ask(NULL).out, POSTING_BOOK_OUT_LEAVING);
    CHECK_EQ_U64(test, out_ask(NULL).has_room, 0);
}

static void t_out_a_message_is_out_until_it_is_gone_or_replaced(ctest_t *test) {
    posting_book_pub *pub = out_row(1, POSTING_BOOK_PUB_DUE);
    CHECK(test, !posting_book_is_out(pub));
    pub->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, posting_book_is_out(pub));
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    CHECK(test, posting_book_is_out(pub));
    pub->is_closed = 1;
    CHECK(test, !posting_book_is_out(pub));
    pub = out_row(1, POSTING_BOOK_PUB_LIVE);
    pub->is_replaced = 1;
    CHECK(test, !posting_book_is_out(pub));
    pub->is_replaced = 0;
    pub->used = 0;
    CHECK(test, !posting_book_is_out(pub));
}

CTEST_SUITE("posting_book_out",
            {"a_message_is_out_until_it_is_gone_or_replaced", t_out_a_message_is_out_until_it_is_gone_or_replaced},
            {"a_live_message_is_online", t_out_a_live_message_is_online},
            {"a_message_with_a_deletion_leaves", t_out_a_message_with_a_deletion_leaves},
            {"a_refused_deletion_stays_wanted_after_any_approval", t_out_a_refused_deletion_stays_wanted_after_any_approval},
            {"a_message_that_cannot_be_deleted_is_wanted_after_a_change", t_out_a_message_that_cannot_be_deleted_is_wanted_after_a_change},
            {"a_refusal_stands_when_the_channel_loses_the_deletion", t_out_a_refusal_stands_when_the_channel_loses_the_deletion},
            {"a_late_change_keeps_what_was_decided_about_the_deletion", t_out_a_late_change_keeps_what_was_decided_about_the_deletion},
            {"a_replaced_message_counts_only_without_its_heir", t_out_a_replaced_message_counts_only_without_its_heir},
            {"a_call_that_is_out_or_lost_is_maybe", t_out_a_call_that_is_out_or_lost_is_maybe},
            {"a_lost_call_stays_lost_after_a_refused_one", t_out_a_lost_call_stays_lost_after_a_refused_one},
            {"a_wait_for_a_person_is_maybe_but_for_the_desk_text", t_out_a_wait_for_a_person_is_maybe_but_for_the_desk_text},
            {"a_change_never_counts_by_itself", t_out_a_change_never_counts_by_itself},
            {"the_strongest_answer_wins_in_any_order", t_out_the_strongest_answer_wins_in_any_order},
            {"own_row_other_posts_and_channels_do_not_count", t_out_own_row_other_posts_and_channels_do_not_count},
            {"a_full_book_still_names_the_message", t_out_a_full_book_still_names_the_message})
