#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { VC_WAITS_WORDS = 4096 };

static view_categories_scratch vc_waits_scratch;
static unsigned char vc_waits_place[ROWS_TAIL_MAX];
static uint32_t vc_waits_bytes;

static view_categories_read vc_waits_read(uint32_t before, uint8_t rows) {
    return (view_categories_read){.menu = vc_image(), .scratch = &vc_waits_scratch, .before = before, .rows = rows, .owner = true};
}

static core_str_t vc_waits_kept(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool vc_waits_write(const rows_data *data, core_buf_t *out) {
    static char cells[VC_WAITS_WORDS];
    rows_words shown = {.place = cells, .capacity = sizeof cells, .shown = vc_waits_kept, .broken = core_str_from_cstr("(broken)")};
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        json_writer_t writer;
        if (!json_w_init(&writer, out) || !rows_data_write(data, place, &shown, &writer)) return false;
        core_buf_put_char(out, '\n');
    }
    return !core_buf_overflow(out);
}

static const char *vc_waits_says(uint32_t before, uint8_t rows) {
    static char words[VC_WAITS_WORDS];
    view_categories_read read = vc_waits_read(before, rows);
    rows_data data;
    core_buf_t out;
    memset(words, 0, sizeof words);
    if (!view_categories_waiting_collect(&read, vc_waits_place, sizeof vc_waits_place, &vc_waits_bytes)) return "no answer";
    if (vc_waits_bytes == 0) return "";
    if (!rows_data_open(&data, vc_waits_place, vc_waits_bytes, &view_categories_waiting_table)) return "not open";
    if (!core_buf_init(&out, words, sizeof words - 1u)) return "no room";
    return vc_waits_write(&data, &out) ? words : "not written";
}

static void vc_waits_test_a_new_group_waits_or_is_refused(ctest_t *test) {
    CHECK(test, vc_listed_menu());
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "");
    CHECK(test, vc_local_category(3, 1, "Ciders"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"to_group\":\"group:new-1\",\"name\":\"Ciders\",\"kind\":\"new\",\"state\":\"waiting\","
                 "\"in_till\":false,\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,"
                 "\"old_name\":null,\"new_place_number\":null}\n");
    CHECK(test, vc_category_failed(3, "Too many groups"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"to_group\":\"group:new-1\",\"name\":\"Ciders\",\"kind\":\"new\",\"state\":\"refused\","
                 "\"till_words\":\"Too many groups\",\"till_words_cut\":false,\"in_till\":false,\"server_words\":null,"
                 "\"new_name\":null,\"old_name\":null,\"new_place_number\":null}\n");
}

static void vc_waits_test_a_till_that_did_not_answer_is_told(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_local_category(3, 1, "Ciders") && vc_category_held(3, "No answer"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"to_group\":\"group:new-1\",\"name\":\"Ciders\",\"kind\":\"new\",\"state\":\"waiting\","
                 "\"server_words\":\"No answer\",\"in_till\":false,\"till_words\":null,\"till_words_cut\":null,\"new_name\":null,"
                 "\"old_name\":null,\"new_place_number\":null}\n");
}

static void vc_waits_test_our_words_and_a_cut_answer_are_told_apart(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_local_category(3, 1, "Ciders"));
    CHECK(test, vc_category_failed(3, "the POS gave it a number another category has"));
    CHECK(test, strstr(vc_waits_says(0, 40), "\"state\":\"refused\",\"server_words\":\"the POS gave it a number another category has\"") != NULL);
    CHECK(test, strstr(vc_waits_says(0, 40), "\"till_words\":null,\"till_words_cut\":null") != NULL);
    CHECK(test, vc_listed_menu() && vc_local_category(3, 1, "Ciders"));
    CHECK(test, vc_category_failed(3, "Sixty-four letters fill the place that is kept for the answer it"));
    CHECK(test, strstr(vc_waits_says(0, 40), "for the answer it\",\"till_words_cut\":true") != NULL);
}

static bool vc_waits_ask(uint8_t mask, uint16_t order, const char *name) {
    const vc_category_spec asked = {.change = 4, .rev = 1, .group = VC_HOT, .order = order, .kind = POS_CHANGE_UPDATE, .mask = mask, .name = name};
    return vc_category_update(&asked);
}

static void vc_waits_test_a_new_name_waits_or_is_refused(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_ask(POS_CATEGORY_FIELD_NAME, 0, "Hot things"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"to_group\":\"group:7\",\"name\":\"Hot things\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"new_name\":\"Hot things\",\"old_name\":\"Hot drinks\",\"in_till\":true,\"till_words\":null,"
                 "\"till_words_cut\":null,\"server_words\":null,"
                 "\"new_place_number\":null}\n");
    CHECK(test, vc_category_failed(4, "This name is taken"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"to_group\":\"group:7\",\"name\":\"Hot drinks\",\"kind\":\"change\",\"state\":\"refused\","
                 "\"till_words\":\"This name is taken\",\"till_words_cut\":false,\"new_name\":\"Hot things\","
                 "\"old_name\":\"Hot drinks\",\"in_till\":true,"
                 "\"server_words\":null,\"new_place_number\":null}\n");
}

static void vc_waits_test_a_place_is_told_and_a_missing_reason_is_not_known(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_ask(POS_CATEGORY_FIELD_ORDER, 12, ""));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"to_group\":\"group:7\",\"name\":\"Hot drinks\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"old_name\":\"Hot drinks\",\"in_till\":true,\"new_place_number\":12,\"till_words\":null,"
                 "\"till_words_cut\":null,\"server_words\":null,\"new_name\":null}\n");
    CHECK(test, vc_category_failed(4, ""));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"to_group\":\"group:7\",\"name\":\"Hot drinks\",\"kind\":\"change\",\"state\":\"refused\","
                 "\"old_name\":\"Hot drinks\",\"in_till\":true,\"new_place_number\":12,\"till_words\":null,"
                 "\"till_words_cut\":null,\"server_words\":null,\"new_name\":null}\n");
}

static bool vc_waits_three(void) {
    return vc_listed_menu() && vc_local_category(3, 1, "Ales") && vc_local_category(5, 2, "Berries") && vc_local_category(6, 3, "Ciders");
}

static bool vc_waits_holds(uint32_t before, const char *wanted, const char *other) {
    const char *said = vc_waits_says(before, 2);
    return strstr(said, wanted) != NULL && strstr(said, other) == NULL;
}

static void vc_waits_test_the_list_goes_on_after_a_group(ctest_t *test) {
    uint32_t before = 0;
    view_categories_read read = vc_waits_read(0, 2);
    rows_data data;
    CHECK(test, vc_waits_three() && vc_waits_holds(0, "Berries", "Ciders"));
    CHECK(test, rows_data_open(&data, vc_waits_place, vc_waits_bytes, &view_categories_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, vc_waits_bytes}, VIEW_CATEGORIES_SHAPE_WAITING), 1);
    CHECK(test, view_categories_waiting_before(&read, core_str_from_cstr("new-2"), &before));
    CHECK_EQ_U64(test, before, 2);
    CHECK(test, vc_waits_holds(before, "Ciders", "Berries"));
    CHECK(test, !view_categories_waiting_before(&read, core_str_from_cstr("new-3"), &before) && before == 0);
    CHECK(test, !view_categories_waiting_before(&read, core_str_from_cstr("5"), &before) && before == 0);
}

static void vc_waits_test_only_an_owner_is_answered(ctest_t *test) {
    uint32_t before = 9;
    uint32_t bytes = 9;
    CHECK(test, vc_waits_three());
    view_categories_read read = vc_waits_read(0, 40);
    read.owner = false;
    CHECK(test, !view_categories_waiting_collect(&read, vc_waits_place, sizeof vc_waits_place, &bytes) && bytes == 0);
    CHECK(test, !view_categories_waiting_before(&read, core_str_from_cstr("new-1"), &before) && before == 0);
}

static void vc_waits_check_short(ctest_t *test, view_categories_read read) {
    uint32_t bytes = 9;
    CHECK(test, !view_categories_waiting_collect(&read, vc_waits_place, vc_waits_bytes - 1u, &bytes) && bytes == 0);
    CHECK(test, view_categories_waiting_collect(&read, vc_waits_place, vc_waits_bytes, &bytes) && bytes == vc_waits_bytes);
    CHECK(test, !view_categories_waiting_collect(&read, NULL, sizeof vc_waits_place, &bytes));
    CHECK(test, !view_categories_waiting_collect(&read, vc_waits_place, sizeof vc_waits_place, NULL));
    CHECK(test, !view_categories_waiting_collect(NULL, vc_waits_place, sizeof vc_waits_place, &bytes));
    read.rows = 0;
    CHECK(test, !view_categories_waiting_collect(&read, vc_waits_place, sizeof vc_waits_place, &bytes));
    read.rows = 41;
    CHECK(test, !view_categories_waiting_collect(&read, vc_waits_place, sizeof vc_waits_place, &bytes));
}

static void vc_waits_test_a_short_place_is_no_answer(ctest_t *test) {
    uint32_t before = 0;
    CHECK(test, vc_waits_three() && strstr(vc_waits_says(0, 40), "Ciders") != NULL);
    vc_waits_check_short(test, vc_waits_read(0, 40));
    view_categories_read read = vc_waits_read(0, 40);
    CHECK(test, !view_categories_waiting_before(&read, core_str_from_cstr("new-1"), NULL));
    CHECK(test, !view_categories_waiting_before(NULL, core_str_from_cstr("new-1"), &before));
    CHECK(test, rows_table_sound(&view_categories_waiting_table) && rows_table_facts(&view_categories_waiting_table));
}

static bool vc_waits_bound_waiting(uint32_t change, uint32_t local_key, uint32_t pos_group) {
    pos_category_applied applied = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + local_key,
                                    .pos_group = pos_group, .outcome = POS_APPLIED_STILL_WAITING};
    return vc_fold(POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

static bool vc_waits_add_rename(uint32_t change, uint32_t local_key, const char *first, const char *second) {
    vc_category_spec rename = {.change = change, .rev = 2, .group = POS_GROUP_LOCAL + local_key,
                               .kind = POS_CHANGE_ADD, .mask = POS_CATEGORY_FIELD_NAME, .name = second};
    return vc_local_category(change, local_key, first) && vc_category_update(&rename);
}

static bool vc_waits_failed_rev(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure failed = {.change = change, .rev = rev};
    vc_copy(failed.reason, sizeof failed.reason, reason);
    return vc_fold(POS_CATEGORY_FAILED, &failed, sizeof failed);
}

static bool vc_waits_said(const char *said, const char *name, const char *words) {
    char wanted[POS_NAME_BYTES + 32];
    (void)snprintf(wanted, sizeof wanted, "\"%s\":%s%s%s", name, words == NULL ? "" : "\"", words == NULL ? "null" : words, words == NULL ? "" : "\"");
    return strstr(said, wanted) != NULL;
}

static bool vc_waits_names(const char *new_name, const char *old_name, bool in_till) {
    const char *said = vc_waits_says(0, 40);
    return vc_waits_said(said, "new_name", new_name) && vc_waits_said(said, "old_name", old_name) &&
           strstr(said, in_till ? "\"in_till\":true" : "\"in_till\":false") != NULL;
}

static void vc_waits_test_a_group_the_till_has_without_a_name(ctest_t *test) {
    vc_category_spec rename = {.change = 4, .rev = 1, .group = 22, .kind = POS_CHANGE_UPDATE, .mask = POS_CATEGORY_FIELD_NAME, .name = "Named"};
    CHECK(test, vc_listed_menu() && vc_group(22, "") && vc_category_update(&rename));
    CHECK(test, vc_waits_names("Named", NULL, true));
}

static void vc_waits_test_a_new_group_the_till_has_without_a_name(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_add_rename(3, 1, "Summer", "Winter") && vc_waits_bound_waiting(3, 1, 42));
    CHECK(test, vc_group(42, "") && vc_category_listed(42, 6));
    CHECK(test, vc_waits_names("Winter", NULL, true));
}

static void vc_waits_test_the_name_in_the_till_is_not_known_until_it_is_read(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_add_rename(3, 1, "Summer", "Winter") && vc_waits_bound_waiting(3, 1, 42));
    CHECK(test, vc_waits_names("Winter", NULL, false));
    CHECK(test, vc_waits_failed_rev(3, 2, "This name is taken") && vc_waits_names("Winter", NULL, false));
    CHECK(test, strstr(vc_waits_says(0, 40), "\"state\":\"refused\",\"till_words\":\"This name is taken\"") != NULL);
    CHECK(test, vc_group(42, "Summer") && vc_waits_names("Winter", "Summer", true));
}

static void vc_waits_test_long_names_stand_whole(ctest_t *test) {
    char old_name[POS_NAME_BYTES] = {0};
    char new_name[POS_NAME_BYTES] = {0};
    memset(old_name, 'o', sizeof old_name - 1u);
    memset(new_name, 'n', sizeof new_name - 1u);
    vc_category_spec rename = {.change = 4, .rev = 1, .group = 21, .kind = POS_CHANGE_UPDATE, .mask = POS_CATEGORY_FIELD_NAME, .name = new_name};
    CHECK(test, vc_listed_menu() && vc_group(21, old_name) && vc_category_update(&rename));
    CHECK(test, vc_waits_names(new_name, old_name, true));
}

CTEST_SUITE("view_categories_waits",
            {"a_group_the_till_has_without_a_name", vc_waits_test_a_group_the_till_has_without_a_name},
            {"a_new_group_the_till_has_without_a_name", vc_waits_test_a_new_group_the_till_has_without_a_name},
            {"the_name_in_the_till_is_not_known_until_it_is_read", vc_waits_test_the_name_in_the_till_is_not_known_until_it_is_read},
            {"long_names_stand_whole", vc_waits_test_long_names_stand_whole},
            {"a_new_group_waits_or_is_refused", vc_waits_test_a_new_group_waits_or_is_refused},
            {"a_till_that_did_not_answer_is_told", vc_waits_test_a_till_that_did_not_answer_is_told},
            {"our_words_and_a_cut_answer_are_told_apart", vc_waits_test_our_words_and_a_cut_answer_are_told_apart},
            {"a_new_name_waits_or_is_refused", vc_waits_test_a_new_name_waits_or_is_refused},
            {"a_place_is_told_and_a_missing_reason_is_not_known", vc_waits_test_a_place_is_told_and_a_missing_reason_is_not_known},
            {"the_list_goes_on_after_a_group", vc_waits_test_the_list_goes_on_after_a_group},
            {"only_an_owner_is_answered", vc_waits_test_only_an_owner_is_answered},
            {"a_short_place_is_no_answer", vc_waits_test_a_short_place_is_no_answer})
