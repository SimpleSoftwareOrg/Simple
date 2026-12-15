#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

static cases_keep_state state;
static char long_text[CASES_DESCRIPTION_MAX + 2];

static void reset(void) {
    memset(&state, 0, sizeof state);
    cases_kit_at(cases_kit_time_us);
}

static bool texts_are(uint32_t case_id, const char *title, const char *description) {
    cases_keep_texts texts;
    const cases_keep_case *found = cases_keep_find(&state.book, case_id);
    if (!cases_keep_text_of(&state.text, found, &texts)) return false;
    if (texts.title.len != strlen(title) || memcmp(texts.title.ptr, title, texts.title.len) != 0) return false;
    return texts.description.len == strlen(description) && memcmp(texts.description.ptr, description, texts.description.len) == 0;
}

static void t_the_selectors_are_pinned_by_size(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(cases_book), 73752);
    CHECK_EQ_U64(test, sizeof(cases_text), 278544);
    CHECK_EQ_U64(test, cases_keep_module.state_bytes, 352296);
    CHECK_EQ_U64(test, cases_keep_module.selector_count, 2);
    CHECK_EQ_STR(test, cases_keep_module.selectors[0].name, "cases.book");
    CHECK_EQ_STR(test, cases_keep_module.selectors[1].name, "cases.text");
    CHECK_EQ_U64(test, cases_keep_module.selectors[0].fold_count, 6);
    CHECK_EQ_U64(test, cases_keep_module.selectors[1].fold_count, 2);
}

static void t_a_case_set_opens_a_case_with_its_texts(ctest_t *test) {
    const cases_keep_case *found = NULL;
    reset();
    cases_kit_at(cases_kit_time_us + 5);
    cases_kit_open(&state, 77, "Broken glass", "At the bar, guest-a.");
    found = cases_keep_find(&state.book, 77);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_U64(test, found->number, 2026078);
    CHECK_EQ_U64(test, found->opener, KIT_EDITOR);
    CHECK_EQ_I64(test, found->opened_us, cases_kit_time_us + 5);
    CHECK_EQ_U64(test, found->status, CASES_STATUS_OPEN);
    CHECK(test, texts_are(77, "Broken glass", "At the bar, guest-a."));
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.text.used, 32);
    CHECK(test, cases_kit_sound(&state));
}

static bool changed_as_glass(const cases_keep_case *found) {
    if (found == NULL || found->editor != 4u || found->opener != KIT_EDITOR || found->assignee != 2u) return false;
    if (found->night != 20800 || found->status != 2u || found->place != 2u || found->reason != 2u) return false;
    return found->changed_us == cases_kit_time_us + 9 && found->opened_us == cases_kit_time_us;
}

static void t_a_second_case_set_changes_the_case_and_cuts_the_old_text(ctest_t *test) {
    cases_kit_case spec = {.case_id = 77, .number = 2026078, .editor = 4, .assignee = 2, .night = 20800, .status = 2, .place = 2,
                           .reason = 2, .title = "Glass", .description = "Swept."};
    const cases_keep_case *found = NULL;
    reset();
    cases_kit_open(&state, 77, "Broken glass", "At the bar, guest-a.");
    cases_kit_open(&state, 78, "Second", "");
    cases_kit_at(cases_kit_time_us + 9);
    cases_kit_set(&state, &spec);
    found = cases_keep_find(&state.book, 77);
    CHECK(test, changed_as_glass(found));
    CHECK(test, texts_are(77, "Glass", "Swept."));
    CHECK(test, texts_are(78, "Second", ""));
    CHECK_EQ_U64(test, state.text.used, 17);
    CHECK(test, cases_kit_sound(&state));
}

static void t_a_case_set_with_another_number_is_unapplied(ctest_t *test) {
    cases_kit_case spec = {.case_id = 77, .number = 2026001, .editor = 4, .status = 1, .place = 1, .reason = 1, .title = "Other"};
    reset();
    cases_kit_open(&state, 77, "Broken glass", "");
    cases_kit_set(&state, &spec);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK_EQ_U64(test, cases_keep_find(&state.book, 77)->number, 2026078);
}

static void t_stored_case_sets_with_values_out_of_range_change_nothing(ctest_t *test) {
    cases_kit_case bad[] = {
        {.case_id = 0, .number = 2026001, .editor = 1, .status = 1, .place = 1, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026000, .editor = 1, .status = 1, .place = 1, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 1, .status = 5, .place = 1, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 1, .status = 1, .place = 3, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 1, .status = 1, .place = 1, .reason = 3, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 1, .night = 10956, .status = 1, .place = 1, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 0, .status = 1, .place = 1, .reason = 1, .title = "A"},
        {.case_id = 5, .number = 2026001, .editor = 1, .status = 1, .place = 1, .reason = 1, .title = ""},
    };
    reset();
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) cases_kit_set(&state, &bad[index]);
    CHECK_EQ_U64(test, state.book.count, 0);
    CHECK_EQ_U64(test, state.book.unapplied, 8);
    CHECK_EQ_U64(test, state.text.dropped, 8);
    CHECK_EQ_U64(test, state.text.used, 0);
}

static void t_the_description_holds_16000_bytes_and_a_title_160(ctest_t *test) {
    static char title[CASES_TITLE_MAX + 1];
    reset();
    memset(title, 't', CASES_TITLE_MAX);
    memset(long_text, 'd', CASES_DESCRIPTION_MAX);
    long_text[CASES_DESCRIPTION_MAX] = 0;
    cases_kit_open(&state, 5, title, long_text);
    CHECK(test, cases_keep_find(&state.book, 5) != NULL);
    CHECK_EQ_U64(test, state.text.used, 16160);
    long_text[CASES_DESCRIPTION_MAX] = 'd';
    long_text[CASES_DESCRIPTION_MAX + 1] = 0;
    cases_kit_open(&state, 6, "x", long_text);
    CHECK(test, cases_keep_find(&state.book, 6) == NULL);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
}

static void t_the_book_holds_1024_cases_and_refuses_the_next(ctest_t *test) {
    reset();
    for (uint32_t index = 1; index <= CASES_KEEP_CASES + 1u; index++) cases_kit_open(&state, index, "T", "");
    CHECK_EQ_U64(test, state.book.count, 1024);
    CHECK(test, cases_keep_find(&state.book, 1024) != NULL);
    CHECK(test, cases_keep_find(&state.book, 1025) == NULL);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK_EQ_U64(test, state.text.count, 1024);
    CHECK_EQ_U64(test, state.text.dropped, 1);
    CHECK_EQ_U64(test, cases_keep_room(&state.text, 1025), 0);
    CHECK(test, cases_keep_room(&state.text, 1024) > 0u);
    CHECK(test, texts_are(1, "T", "") && texts_are(1024, "T", ""));
    CHECK(test, cases_kit_sound(&state));
}

static void t_a_new_text_that_does_not_fit_keeps_the_old_one(ctest_t *test) {
    reset();
    memset(long_text, 'd', CASES_DESCRIPTION_MAX);
    long_text[CASES_DESCRIPTION_MAX] = 0;
    for (uint32_t index = 1; index <= 16; index++) cases_kit_open(&state, index, "T", long_text);
    long_text[262144 - 256016 - 1] = 0;
    cases_kit_open(&state, 17, "T", long_text);
    CHECK_EQ_U64(test, state.text.used, 262144);
    memset(long_text, 'e', CASES_DESCRIPTION_MAX);
    long_text[CASES_DESCRIPTION_MAX] = 0;
    cases_kit_open(&state, 3, "Longer title", long_text);
    CHECK_EQ_U64(test, state.text.dropped, 1);
    memset(long_text, 'd', CASES_DESCRIPTION_MAX);
    CHECK(test, texts_are(3, "T", long_text));
    CHECK_EQ_U64(test, state.text.count, 17);
    CHECK_EQ_U64(test, state.text.used, 262144);
    cases_kit_open(&state, 18, "T", "");
    CHECK_EQ_U64(test, state.text.count, 17);
    CHECK_EQ_U64(test, state.text.dropped, 2);
    CHECK(test, cases_kit_sound(&state));
}

static void t_a_full_pool_drops_the_text_and_room_says_so(ctest_t *test) {
    reset();
    memset(long_text, 'd', CASES_DESCRIPTION_MAX);
    long_text[CASES_DESCRIPTION_MAX] = 0;
    for (uint32_t index = 1; index <= 16; index++) cases_kit_open(&state, index, "T", long_text);
    CHECK_EQ_U64(test, state.text.used, 256016);
    CHECK_EQ_U64(test, cases_keep_room(&state.text, 99), 262144 - 256016);
    CHECK_EQ_U64(test, cases_keep_room(&state.text, 3), 262144 - 256016 + 16001);
    cases_kit_open(&state, 17, "T", long_text);
    CHECK_EQ_U64(test, state.text.dropped, 1);
    CHECK(test, !texts_are(17, "T", long_text));
    CHECK(test, cases_keep_find(&state.book, 17) != NULL);
    CHECK(test, cases_kit_sound(&state));
}

static void t_an_erased_case_keeps_its_row_loses_its_text_and_takes_no_change(ctest_t *test) {
    reset();
    cases_kit_open(&state, 7, "Seven", "kept");
    cases_kit_open(&state, 8, "Eight", "");
    cases_kit_erase(&state, 7);
    CHECK(test, cases_keep_find(&state.book, 7) != NULL && cases_keep_find(&state.book, 7)->erased == 1u);
    CHECK(test, !texts_are(7, "Seven", "kept"));
    CHECK(test, texts_are(8, "Eight", ""));
    cases_kit_open(&state, 7, "Again", "");
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK_EQ_U64(test, state.text.dropped, 1);
    cases_kit_erase(&state, 7);
    cases_kit_erase(&state, 99);
    CHECK_EQ_U64(test, state.book.unapplied, 3);
    CHECK(test, cases_kit_sound(&state));
}

static void t_numbers_count_up_within_a_year_and_stop_at_999(ctest_t *test) {
    cases_kit_case spec = {.case_id = 1, .number = 2026998, .editor = 1, .status = 1, .place = 1, .reason = 1, .title = "A"};
    reset();
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2026), 2026001);
    cases_kit_set(&state, &spec);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2026), 2026999);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2027), 2027001);
    spec = (cases_kit_case){.case_id = 2, .number = 2026999, .editor = 1, .status = 1, .place = 1, .reason = 1, .title = "B"};
    cases_kit_set(&state, &spec);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2026), 0);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 1999), 0);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2100), 0);
    CHECK_EQ_U64(test, cases_keep_next_number(&state.book, 2099), 2099001);
}

static void t_new_ids_are_random_unused_and_follow_the_log(ctest_t *test) {
    uint32_t first = 0;
    uint32_t again = 0;
    reset();
    first = cases_keep_new_id(&state.book, 5);
    CHECK(test, first != 0u && first != 1u);
    cases_kit_open(&state, first, "A", "");
    CHECK(test, cases_keep_new_id(&state.book, 5) != first);
    again = cases_keep_new_id(&state.book, 5);
    cases_kit_started(&state, 2);
    CHECK(test, cases_keep_new_id(&state.book, 5) != again);
    CHECK_EQ_U64(test, cases_keep_mix(0), 0xe220a8397b1dcdafu);
}

CTEST_SUITE("cases_keep", {"the_selectors_are_pinned_by_size", t_the_selectors_are_pinned_by_size},
            {"a_case_set_opens_a_case_with_its_texts", t_a_case_set_opens_a_case_with_its_texts},
            {"a_second_case_set_changes_the_case_and_cuts_the_old_text", t_a_second_case_set_changes_the_case_and_cuts_the_old_text},
            {"a_case_set_with_another_number_is_unapplied", t_a_case_set_with_another_number_is_unapplied},
            {"stored_case_sets_with_values_out_of_range_change_nothing", t_stored_case_sets_with_values_out_of_range_change_nothing},
            {"the_description_holds_16000_bytes_and_a_title_160", t_the_description_holds_16000_bytes_and_a_title_160},
            {"the_book_holds_1024_cases_and_refuses_the_next", t_the_book_holds_1024_cases_and_refuses_the_next},
            {"a_full_pool_drops_the_text_and_room_says_so", t_a_full_pool_drops_the_text_and_room_says_so},
            {"a_new_text_that_does_not_fit_keeps_the_old_one", t_a_new_text_that_does_not_fit_keeps_the_old_one},
            {"an_erased_case_keeps_its_row_loses_its_text_and_takes_no_change",
             t_an_erased_case_keeps_its_row_loses_its_text_and_takes_no_change},
            {"numbers_count_up_within_a_year_and_stop_at_999", t_numbers_count_up_within_a_year_and_stop_at_999},
            {"new_ids_are_random_unused_and_follow_the_log", t_new_ids_are_random_unused_and_follow_the_log})
