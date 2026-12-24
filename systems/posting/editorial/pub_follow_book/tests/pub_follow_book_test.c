#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"

enum { BOOK_CHANNEL = 1, BOOK_OTHER_CHANNEL = 2 };

static const uint8_t NEW_PUB[EDITORIAL_ID_BYTES] = {0x30, 2};
static const uint8_t OLD_PUB[EDITORIAL_ID_BYTES] = {0x30, 1};

static pub_follow_state book;

static pub_follow_action *put_action(uint8_t operation, uint8_t status) {
    pub_follow_action *action = pub_follow_alloc_action(&book, NEW_PUB, BOOK_CHANNEL);
    memcpy(action->old_pub_id, OLD_PUB, EDITORIAL_ID_BYTES);
    action->operation = operation;
    action->status = status;
    return action;
}

static void t_the_old_publication_has_the_word_of_its_edit(ctest_t *test) {
    memset(&book, 0, sizeof book);
    (void)put_action(EDITORIAL_FOLLOW_OP_EDIT, PUB_FOLLOW_STATUS_PENDING);
    CHECK_EQ_STR(test, pub_follow_word(&book, OLD_PUB, BOOK_CHANNEL), "follow=edit_pending");
    CHECK(test, pub_follow_action_for_old(&book, OLD_PUB, BOOK_CHANNEL) == &book.actions[0]);
    CHECK(test, pub_follow_action_for_old(&book, OLD_PUB, BOOK_OTHER_CHANNEL) == NULL);
    CHECK(test, pub_follow_word(&book, OLD_PUB, BOOK_OTHER_CHANNEL) == NULL);
}

static void t_a_deletion_is_not_the_edit_of_an_old_publication(ctest_t *test) {
    memset(&book, 0, sizeof book);
    (void)put_action(EDITORIAL_FOLLOW_OP_DELETE, PUB_FOLLOW_STATUS_PENDING);
    CHECK(test, pub_follow_action_for_old(&book, OLD_PUB, BOOK_CHANNEL) == NULL);
    CHECK(test, pub_follow_word(&book, OLD_PUB, BOOK_CHANNEL) == NULL);
}

static void t_a_replaced_message_says_so_and_a_withdrawn_one_says_nothing(ctest_t *test) {
    memset(&book, 0, sizeof book);
    pub_follow_set_mark(&book, OLD_PUB, BOOK_CHANNEL, (pub_follow_mark_value){.changed_us = 5, .state = PUB_FOLLOW_MARK_SUPERSEDED});
    pub_follow_set_mark(&book, NEW_PUB, BOOK_CHANNEL, (pub_follow_mark_value){.changed_us = 6, .state = PUB_FOLLOW_MARK_WITHDRAWN});
    CHECK_EQ_STR(test, pub_follow_word(&book, OLD_PUB, BOOK_CHANNEL), "superseded=1");
    CHECK(test, pub_follow_word(&book, NEW_PUB, BOOK_CHANNEL) == NULL);
    CHECK(test, pub_follow_mark_for(&book, OLD_PUB, BOOK_OTHER_CHANNEL) == NULL);
}

static void t_a_mark_keeps_the_time_it_was_set(ctest_t *test) {
    memset(&book, 0, sizeof book);
    pub_follow_set_mark(&book, OLD_PUB, BOOK_CHANNEL, (pub_follow_mark_value){.changed_us = 5, .state = PUB_FOLLOW_MARK_SUPERSEDED});
    pub_follow_set_mark(&book, OLD_PUB, BOOK_CHANNEL, (pub_follow_mark_value){.changed_us = 9, .state = PUB_FOLLOW_MARK_WITHDRAWN});
    CHECK_EQ_U64(test, pub_follow_mark_count(&book), 1);
    CHECK(test, pub_follow_mark_for(&book, OLD_PUB, BOOK_CHANNEL)->changed_us == 9);
}

static void t_what_finds_no_room_is_counted(ctest_t *test) {
    const pub_follow_mark_value value = {.changed_us = 5, .state = PUB_FOLLOW_MARK_WITHDRAWN};
    memset(&book, 0, sizeof book);
    book.action_count = PUB_FOLLOW_ACTION_CAP;
    book.mark_count = PUB_FOLLOW_MARK_CAP;
    CHECK(test, pub_follow_alloc_action(&book, NEW_PUB, BOOK_CHANNEL) == NULL);
    CHECK_EQ_U64(test, pub_follow_dropped(&book), 1);
    pub_follow_set_mark(&book, NEW_PUB, BOOK_CHANNEL, value);
    CHECK_EQ_U64(test, pub_follow_dropped(&book), 2);
}

static void t_only_a_call_that_has_not_left_waits_to_leave(ctest_t *test) {
    pub_follow_action action = {.status = PUB_FOLLOW_STATUS_PENDING};
    CHECK(test, !pub_follow_waits_to_leave(NULL));
    CHECK(test, pub_follow_waits_to_leave(&action));
    action.status = PUB_FOLLOW_STATUS_IN_FLIGHT;
    CHECK(test, !pub_follow_waits_to_leave(&action));
    action.reason = 1;
    CHECK(test, pub_follow_waits_to_leave(&action));
    action.status = PUB_FOLLOW_STATUS_FAILED;
    CHECK(test, !pub_follow_waits_to_leave(&action));
}

static void t_an_approval_takes_a_withdrawal_back(ctest_t *test) {
    pub_follow_action *action;
    memset(&book, 0, sizeof book);
    CHECK(test, !pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    action = put_action(EDITORIAL_FOLLOW_OP_EDIT, PUB_FOLLOW_STATUS_APPLIED);
    CHECK(test, !pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    action->withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK(test, pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    CHECK_EQ_I64(test, pub_follow_wanted_since_us(&book, NEW_PUB, BOOK_CHANNEL), 0);
    action->wanted_again = 1;
    action->changed_us = 77;
    CHECK(test, !pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    CHECK_EQ_I64(test, pub_follow_wanted_since_us(&book, NEW_PUB, BOOK_CHANNEL), 77);
}

static void t_a_withdrawal_ends_with_its_message(ctest_t *test) {
    pub_follow_action *action;
    memset(&book, 0, sizeof book);
    action = put_action(EDITORIAL_FOLLOW_OP_DELETE, PUB_FOLLOW_STATUS_PENDING);
    action->withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK(test, !pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    action->operation = EDITORIAL_FOLLOW_OP_EDIT;
    CHECK(test, pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
    pub_follow_set_mark(&book, NEW_PUB, BOOK_CHANNEL, (pub_follow_mark_value){.changed_us = 6, .state = PUB_FOLLOW_MARK_WITHDRAWN});
    CHECK(test, !pub_follow_withdrawal_stands(&book, NEW_PUB, BOOK_CHANNEL));
}

static void t_a_correction_knows_since_when_its_message_is_wanted_again(ctest_t *test) {
    pub_follow_action *old;
    pub_follow_action *action;
    memset(&book, 0, sizeof book);
    action = put_action(EDITORIAL_FOLLOW_OP_EDIT, PUB_FOLLOW_STATUS_PENDING);
    old = pub_follow_alloc_action(&book, OLD_PUB, BOOK_CHANNEL);
    old->status = PUB_FOLLOW_STATUS_MANUAL;
    old->reason = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK(test, pub_follow_left_to_person(old));
    CHECK_EQ_STR(test, pub_follow_word(&book, OLD_PUB, BOOK_CHANNEL), "follow=manual_remove");
    old->wanted_again = 1;
    old->changed_us = 78;
    CHECK(test, !pub_follow_left_to_person(old));
    CHECK_EQ_STR(test, pub_follow_word(&book, OLD_PUB, BOOK_CHANNEL), "follow=edit_pending");
    CHECK_EQ_I64(test, pub_follow_wanted_since_us(&book, NEW_PUB, BOOK_CHANNEL), 78);
    action->withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    CHECK_EQ_I64(test, pub_follow_wanted_since_us(&book, NEW_PUB, BOOK_CHANNEL), 0);
}

static void t_a_deletion_that_ended_is_not_given_up_again(ctest_t *test) {
    static const uint8_t STATUSES[] = {PUB_FOLLOW_STATUS_IN_FLIGHT, PUB_FOLLOW_STATUS_UNKNOWN, PUB_FOLLOW_STATUS_WITHDRAWN};
    pub_follow_action item = {.status = PUB_FOLLOW_STATUS_PENDING};
    pub_follow_give_up_deletion(&item, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, 7);
    CHECK(test, item.status == PUB_FOLLOW_STATUS_FAILED && item.reason == EDITORIAL_FOLLOW_ALERT_PLACE_MOVED && item.changed_us == 7);
    for (size_t index = 0; index < sizeof STATUSES; index++) {
        item = (pub_follow_action){.status = STATUSES[index]};
        pub_follow_give_up_deletion(&item, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, 7);
        CHECK(test, item.status == STATUSES[index] && item.reason == 0);
    }
}

static void t_a_message_left_to_a_person_keeps_why(ctest_t *test) {
    const editorial_pub_follow_alert alert = {.pub_id = {3}, .post_id = {1}, .event_id = {5}, .revision = 2, .reason = EDITORIAL_FOLLOW_ALERT_PERSON};
    pub_follow_action item = {.status = PUB_FOLLOW_STATUS_PENDING};
    pub_follow_leave_to_person(&item, &alert, 9);
    CHECK(test, item.status == PUB_FOLLOW_STATUS_MANUAL && item.reason == EDITORIAL_FOLLOW_ALERT_PERSON && item.changed_us == 9);
    CHECK(test, item.old_pub_id[0] == 3 && item.post_id[0] == 1 && item.event_id[0] == 5 && item.revision == 2);
}

CTEST_SUITE("pub_follow_book", {"a_deletion_that_ended_is_not_given_up_again", t_a_deletion_that_ended_is_not_given_up_again},
            {"a_message_left_to_a_person_keeps_why", t_a_message_left_to_a_person_keeps_why},
            {"an_approval_takes_a_withdrawal_back", t_an_approval_takes_a_withdrawal_back},
            {"a_withdrawal_ends_with_its_message", t_a_withdrawal_ends_with_its_message},
            {"a_correction_knows_since_when_its_message_is_wanted_again", t_a_correction_knows_since_when_its_message_is_wanted_again},
            {"only_a_call_that_has_not_left_waits_to_leave", t_only_a_call_that_has_not_left_waits_to_leave},
            {"the_old_publication_has_the_word_of_its_edit", t_the_old_publication_has_the_word_of_its_edit},
            {"a_deletion_is_not_the_edit_of_an_old_publication", t_a_deletion_is_not_the_edit_of_an_old_publication},
            {"a_replaced_message_says_so_and_a_withdrawn_one_says_nothing", t_a_replaced_message_says_so_and_a_withdrawn_one_says_nothing},
            {"a_mark_keeps_the_time_it_was_set", t_a_mark_keeps_the_time_it_was_set},
            {"what_finds_no_room_is_counted", t_what_finds_no_room_is_counted})
