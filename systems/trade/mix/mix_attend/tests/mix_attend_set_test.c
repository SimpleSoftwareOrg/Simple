#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static attend_answer set_with(uint8_t caller, const char *args) {
    if (!attend_reset(attend_night(entry_word))) return (attend_answer){.text = ""};
    return attend_ask(MIX_TOOL_ENTRIES, caller, args);
}

static void t_the_book_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mix_attend_book), 48);
    CHECK_EQ_U64(test, offsetof(mix_attend_book, set_us), 0);
    CHECK_EQ_U64(test, offsetof(mix_attend_book, pos_ids), 8);
    CHECK_EQ_U64(test, offsetof(mix_attend_book, sets), 40);
    CHECK_EQ_U64(test, offsetof(mix_attend_book, count), 44);
}

static void t_a_list_is_sent_named_and_folded(ctest_t *test) {
    attend_answer answer = set_with(CALL_CALLER_PERSON, "{\"products\":[702,501,999]}");
    const mix_attend_book *book = NULL;
    CHECK_EQ_U64(test, answer.outputs, 2);
    CHECK(test, answer.entries_sent);
    CHECK_EQ_U64(test, answer.entries.count, 3);
    CHECK_EQ_U64(test, answer.entries.pos_ids[0], LATE);
    CHECK_EQ_U64(test, answer.entries.pos_ids[2], 999);
    CHECK_EQ_U64(test, answer.entries.pos_ids[3], 0);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text, "Entry products set: 702 Entry late, 501 Lager, 999 (not in the menu). "
                                    "The attendance views count them with the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4.\n");
    book = attend_entries_after();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->count, 3);
    CHECK_EQ_U64(test, book->sets, 1);
    CHECK_EQ_U64(test, book->pos_ids[1], LAGER);
    CHECK_EQ_I64(test, book->set_us, 1767988800000000);
}

static void t_the_folded_list_drives_the_next_answer(ctest_t *test) {
    attend_answer answer = set_with(CALL_CALLER_PERSON, "{\"products\":[702,501]}");
    CHECK(test, answer.entries_sent);
    CHECK(test, attend_entries_after() != NULL);
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, ": 12 visitors (9 paid, 3 comps)\nEntry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 plus 2 set "
                                    "with set_sales_entries: 4 products.\n")
                    != NULL);
}

static void t_an_empty_list_goes_back_to_the_category(ctest_t *test) {
    attend_answer answer = set_with(CALL_CALLER_PERSON, "{\"products\":[703]}");
    const mix_attend_book *book = attend_entries_after();
    CHECK(test, book != NULL && book->count == 1u);
    answer = attend_ask(MIX_TOOL_ENTRIES, CALL_CALLER_PERSON, "{\"products\":[]}");
    CHECK(test, answer.entries_sent);
    CHECK_EQ_U64(test, answer.entries.count, 0);
    CHECK_EQ_STR(test, answer.text, "Entry products: the list is empty; the attendance views count the category "
                                    "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 alone.\n");
    book = attend_entries_after();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->count, 0);
    CHECK_EQ_U64(test, book->sets, 2);
    CHECK_EQ_U64(test, book->pos_ids[0], 0);
}

static void t_only_a_person_may_set_the_list(ctest_t *test) {
    static const uint8_t callers[] = {CALL_CALLER_READER, CALL_CALLER_LOGGED};
    for (uint32_t index = 0; index < sizeof callers; index++) {
        attend_answer answer = set_with(callers[index], "{\"products\":[702]}");
        CHECK_EQ_U64(test, answer.outputs, 1);
        CHECK(test, !answer.entries_sent);
        CHECK(test, answer.is_error);
        CHECK_EQ_STR(test, answer.text, "Failed: only a person may set the entry products.");
    }
}

typedef struct set_refusal {
    const char *args;
    const char *text;
} set_refusal;

static const set_refusal refusals[] = {
    {"{\"products\":[1,2,3,4,5,6,7,8,9]}", "Failed: products: give a list of at most 8 product numbers."},
    {"{\"products\":[702,501,702]}", "Failed: products: give each product once."},
    {"{\"products\":[0]}", "Failed: products: each must be a whole number from 1 to 4294967295."},
    {"{\"products\":[-3]}", "Failed: products: each must be a whole number from 1 to 4294967295."},
    {"{\"products\":[1.5]}", "Failed: products: each must be a whole number from 1 to 4294967295."},
    {"{\"products\":[4294967296]}", "Failed: products: each must be a whole number from 1 to 4294967295."},
    {"{\"products\":[\"702\"]}", "Failed: products: each must be a whole number from 1 to 4294967295."},
    {"{\"products\":702}", "Failed: products: give a list of at most 8 product numbers."},
    {"{}", "Failed: products: required."},
    {"{\"products\":[702],\"date\":\"2026-01-09\"}", "Failed: unknown argument: date."},
};

static void t_a_bad_list_is_refused_without_a_set(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        attend_answer answer = set_with(CALL_CALLER_PERSON, refusals[index].args);
        CHECK_EQ_U64(test, answer.outputs, 1);
        CHECK(test, !answer.entries_sent);
        CHECK(test, answer.is_error);
        CHECK_EQ_STR(test, answer.text, refusals[index].text);
    }
    CHECK(test, set_with(CALL_CALLER_PERSON, "{\"products\":[1,2,3,4,5,6,7,8]}").entries_sent);
}

static void t_a_malformed_list_is_left_out_of_the_fold(ctest_t *test) {
    static const mix_entries_set bad[] = {{.pos_ids = {702, 0}, .count = 2}, {.pos_ids = {702, 501, 702}, .count = 3},
                                          {.pos_ids = {1, 2, 3, 4, 5, 6, 7, 8}, .count = 9}};
    const ev_fold *fold = &mix_attend_module.selectors[0].folds[0];
    ev_head head = {.len = sizeof(mix_entries_set), .kind = MIX_ENTRIES_SET, .seq = 1, .time_us = 7};
    mix_attend_state state = {.book = {.pos_ids = {LATE}, .count = 1, .sets = 1}};
    unsigned char payload[sizeof(mix_entries_set)];
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        memcpy(payload, &bad[index], sizeof payload);
        fold->fold(&state, &head, payload);
    }
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.book.sets, 1);
    CHECK_EQ_U64(test, state.book.pos_ids[0], LATE);
    CHECK_EQ_I64(test, state.book.set_us, 0);
    CHECK(test, attend_reset(attend_menu(entry_word)));
    CHECK(test, attend_fold_entries(&bad[0], 9));
    CHECK(test, attend_fold_entries(&bad[1], 9));
    CHECK(test, attend_entries() != NULL && attend_entries()->sets == 0u);
}

CTEST_SUITE("mix_attend_set", {"the_book_layout_is_pinned", t_the_book_layout_is_pinned},
            {"a_list_is_sent_named_and_folded", t_a_list_is_sent_named_and_folded},
            {"the_folded_list_drives_the_next_answer", t_the_folded_list_drives_the_next_answer},
            {"an_empty_list_goes_back_to_the_category", t_an_empty_list_goes_back_to_the_category},
            {"only_a_person_may_set_the_list", t_only_a_person_may_set_the_list},
            {"a_bad_list_is_refused_without_a_set", t_a_bad_list_is_refused_without_a_set},
            {"a_malformed_list_is_left_out_of_the_fold", t_a_malformed_list_is_left_out_of_the_fold})
