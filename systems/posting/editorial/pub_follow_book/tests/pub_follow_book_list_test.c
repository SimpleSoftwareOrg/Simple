#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"

enum { LIST_CHANNEL = 1, LIST_OTHER_CHANNEL = 2, LIST_SENT = 0, LIST_CHANGED = 1, LIST_NEWEST = 2, LIST_RECORDS = 3 };

static publications_record records[LIST_RECORDS];
static publications_book list_book;
static pub_follow_state follow;
static const pub_follow_list LIST = {.records = records, .count = LIST_RECORDS};

static void list_starts(void) {
    memset(records, 0, sizeof records);
    memset(&follow, 0, sizeof follow);
    for (uint32_t index = 0; index < LIST_RECORDS; index++) {
        records[index] = (publications_record){.pub_id = {(uint8_t)(index + 1u)}, .post_id = {9}, .revision = index + 1u,
                                               .channel = LIST_CHANNEL, .state = EDITORIAL_PUB_LIVE_STATE};
    }
    records[LIST_SENT].due_utc = 5;
    records[LIST_SENT].remote_id_bytes = 2;
}

static void t_a_change_has_the_number_of_the_message_it_changed(ctest_t *test) {
    list_starts();
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_SENT]) == &records[LIST_SENT]);
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_NEWEST]) == &records[LIST_SENT]);
    CHECK(test, pub_follow_list_before(&LIST, &records[LIST_SENT]) == NULL);
    records[LIST_CHANGED].remote_id_bytes = 2;
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_NEWEST]) == &records[LIST_CHANGED]);
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_CHANGED]) == &records[LIST_CHANGED]);
    CHECK(test, pub_follow_list_before(&LIST, &records[LIST_CHANGED]) == &records[LIST_SENT]);
}

static void t_the_number_of_another_post_or_channel_is_not_taken(ctest_t *test) {
    list_starts();
    records[LIST_SENT].channel = LIST_OTHER_CHANNEL;
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_CHANGED]) == NULL && !pub_follow_list_is_typed(&LIST, &records[LIST_CHANGED]));
    list_starts();
    records[LIST_SENT].post_id[0] = 8;
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_CHANGED]) == NULL);
    list_starts();
    records[LIST_SENT].state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, pub_follow_list_source(&LIST, &records[LIST_CHANGED]) == NULL);
}

static void t_a_change_is_typed_when_its_message_is(ctest_t *test) {
    list_starts();
    CHECK(test, !pub_follow_list_is_typed(&LIST, &records[LIST_SENT]) && !pub_follow_list_is_typed(&LIST, &records[LIST_NEWEST]));
    records[LIST_SENT].is_number_typed = 1;
    CHECK(test, pub_follow_list_is_typed(&LIST, &records[LIST_SENT]) && pub_follow_list_is_typed(&LIST, &records[LIST_NEWEST]));
    records[LIST_SENT].remote_id_bytes = 0;
    CHECK(test, !pub_follow_list_is_typed(&LIST, &records[LIST_SENT]));
}

static void t_a_newer_text_is_out_when_it_was_sent_as_a_post(ctest_t *test) {
    list_starts();
    CHECK(test, !pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
    records[LIST_NEWEST].due_utc = 6;
    CHECK(test, pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
    CHECK(test, !pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_NEWEST]));
    records[LIST_NEWEST].state = EDITORIAL_PUB_UNKNOWN_STATE;
    CHECK(test, pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
    records[LIST_NEWEST].state = EDITORIAL_PUB_DUE_STATE;
    CHECK(test, !pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
}

static void t_a_newer_text_that_was_taken_down_is_not_out(ctest_t *test) {
    const pub_follow_mark_value taken = {.changed_us = 5, .state = PUB_FOLLOW_MARK_WITHDRAWN};
    list_starts();
    records[LIST_NEWEST].due_utc = 6;
    pub_follow_set_mark(&follow, records[LIST_NEWEST].pub_id, LIST_CHANNEL, taken);
    CHECK(test, !pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
    list_starts();
    records[LIST_NEWEST].due_utc = 6;
    records[LIST_NEWEST].channel = LIST_OTHER_CHANNEL;
    CHECK(test, !pub_follow_list_newer_is_out(&LIST, &follow, &records[LIST_SENT]));
}

static void t_a_list_without_records_has_none(ctest_t *test) {
    const pub_follow_list none = {.records = NULL, .count = 0};
    list_starts();
    CHECK(test, pub_follow_list_at(&none, 0) == NULL && pub_follow_list_at(&LIST, LIST_RECORDS) == NULL);
    CHECK(test, pub_follow_list_at(&LIST, LIST_NEWEST) == &records[LIST_NEWEST]);
    CHECK(test, !pub_follow_list_newer_is_out(&none, &follow, &records[LIST_SENT]));
}

static void pub_follow_book_list_test_book_starts(void) {
    memset(&list_book, 0, sizeof list_book);
    memset(&follow, 0, sizeof follow);
    list_starts();
    memcpy(list_book.records, records, sizeof records);
    list_book.count = LIST_RECORDS;
}

static void pub_follow_book_list_test_moved_null_tables(ctest_t *test) {
    pub_follow_book_list_test_book_starts();
    list_book.records[LIST_SENT].state = EDITORIAL_PUB_UNKNOWN_STATE;
    list_book.records[LIST_SENT].is_number_typed = 1u;
    memcpy(list_book.remote_ids[LIST_SENT], "42", 2u);
    list_book.records[LIST_NEWEST].due_utc = 6;
    CHECK(test, !pub_follow_lost_is_moot(NULL, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_lost_is_moot(&follow, NULL));
    CHECK(test, pub_follow_is_unclear(NULL, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_is_unclear(&follow, NULL));
    CHECK(test, !pub_follow_newer_is_out(&follow, NULL, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_newer_is_out(&follow, &list_book, NULL));
    CHECK(test, pub_follow_newer_is_out(NULL, &list_book, &list_book.records[LIST_SENT]));
    CHECK_EQ_U64(test, pub_follow_typed_number_of(NULL, &list_book.records[LIST_SENT]).len, 0u);
    CHECK_EQ_U64(test, pub_follow_typed_number_of(&list_book, NULL).len, 0u);
}

static void pub_follow_book_list_test_lost_and_unclear(ctest_t *test) {
    const pub_follow_mark_value taken = {.changed_us = 5, .state = PUB_FOLLOW_MARK_WITHDRAWN};
    pub_follow_book_list_test_book_starts();
    list_book.records[LIST_SENT].state = EDITORIAL_PUB_UNKNOWN_STATE;
    CHECK(test, !pub_follow_lost_is_moot(&follow, &list_book.records[LIST_SENT]));
    CHECK(test, pub_follow_is_unclear(&follow, &list_book.records[LIST_SENT]));
    pub_follow_set_mark(&follow, list_book.records[LIST_SENT].pub_id, LIST_CHANNEL, taken);
    CHECK(test, pub_follow_lost_is_moot(&follow, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_is_unclear(&follow, &list_book.records[LIST_SENT]));
    list_book.records[LIST_SENT].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, !pub_follow_lost_is_moot(&follow, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_is_unclear(&follow, &list_book.records[LIST_SENT]));
}

static void pub_follow_book_list_test_newer_and_typed(ctest_t *test) {
    const pub_follow_mark_value taken = {.changed_us = 5, .state = PUB_FOLLOW_MARK_WITHDRAWN};
    core_str_t number;
    pub_follow_book_list_test_book_starts();
    CHECK(test, !pub_follow_newer_is_out(&follow, &list_book, &list_book.records[LIST_SENT]));
    list_book.records[LIST_NEWEST].due_utc = 6;
    CHECK(test, pub_follow_newer_is_out(&follow, &list_book, &list_book.records[LIST_SENT]));
    CHECK(test, !pub_follow_newer_is_out(&follow, &list_book, &list_book.records[LIST_NEWEST]));
    pub_follow_set_mark(&follow, list_book.records[LIST_NEWEST].pub_id, LIST_CHANNEL, taken);
    CHECK(test, !pub_follow_newer_is_out(&follow, &list_book, &list_book.records[LIST_SENT]));
    memcpy(list_book.remote_ids[LIST_SENT], "42", 2u);
    CHECK_EQ_U64(test, pub_follow_typed_number_of(&list_book, &list_book.records[LIST_SENT]).len, 0u);
    list_book.records[LIST_SENT].is_number_typed = 1u;
    number = pub_follow_typed_number_of(&list_book, &list_book.records[LIST_SENT]);
    CHECK_EQ_MEM(test, number.ptr, number.len, "42", 2u);
    number = pub_follow_typed_number_of(&list_book, &list_book.records[LIST_CHANGED]);
    CHECK_EQ_MEM(test, number.ptr, number.len, "42", 2u);
}

CTEST_SUITE("pub_follow_book_list", {"a_change_has_the_number_of_the_message_it_changed", t_a_change_has_the_number_of_the_message_it_changed},
            {"the_number_of_another_post_or_channel_is_not_taken", t_the_number_of_another_post_or_channel_is_not_taken},
            {"a_change_is_typed_when_its_message_is", t_a_change_is_typed_when_its_message_is},
            {"a_newer_text_is_out_when_it_was_sent_as_a_post", t_a_newer_text_is_out_when_it_was_sent_as_a_post},
            {"a_newer_text_that_was_taken_down_is_not_out", t_a_newer_text_that_was_taken_down_is_not_out},
            {"a_list_without_records_has_none", t_a_list_without_records_has_none},
            {"moved_null_tables", pub_follow_book_list_test_moved_null_tables},
            {"lost_and_unclear", pub_follow_book_list_test_lost_and_unclear},
            {"newer_and_typed", pub_follow_book_list_test_newer_and_typed})
