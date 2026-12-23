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

CTEST_SUITE("pub_follow_book", {"the_old_publication_has_the_word_of_its_edit", t_the_old_publication_has_the_word_of_its_edit},
            {"a_deletion_is_not_the_edit_of_an_old_publication", t_a_deletion_is_not_the_edit_of_an_old_publication},
            {"a_replaced_message_says_so_and_a_withdrawn_one_says_nothing", t_a_replaced_message_says_so_and_a_withdrawn_one_says_nothing},
            {"a_mark_keeps_the_time_it_was_set", t_a_mark_keeps_the_time_it_was_set},
            {"what_finds_no_room_is_counted", t_what_finds_no_room_is_counted})
