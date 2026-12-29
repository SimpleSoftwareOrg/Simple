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
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"open\":\"group:new-1\",\"name\":\"Ciders\","
                 "\"end_words\":\"New group\",\"asked\":[{\"words\":\"New group\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}\n");
    CHECK(test, vc_category_failed(3, "Too many groups"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"open\":\"group:new-1\",\"name\":\"Ciders\","
                 "\"end_words\":\"Refused by the till, Ask for it again or drop it, Too many groups, New group\","
                 "\"asked\":[{\"words\":\"New group\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Too many groups\"},"
                 "{\"words\":\"Ask for it again or drop it\"}]}\n");
}

static void vc_waits_test_a_till_that_did_not_answer_is_told(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_local_category(3, 1, "Ciders") && vc_category_held(3, "No answer"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"new-1\",\"open\":\"group:new-1\",\"name\":\"Ciders\","
                 "\"end_words\":\"No answer, New group\",\"asked\":[{\"words\":\"New group\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"},{\"words\":\"No answer\"}]}\n");
}

static bool vc_waits_ask(uint8_t mask, uint16_t order, const char *name) {
    const vc_category_spec asked = {.change = 4, .rev = 1, .group = VC_HOT, .order = order, .kind = POS_CHANGE_UPDATE, .mask = mask, .name = name};
    return vc_category_update(&asked);
}

static void vc_waits_test_a_new_name_waits_or_is_refused(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_ask(POS_CATEGORY_FIELD_NAME, 0, "Hot things"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"open\":\"group:7\",\"name\":\"Hot things\","
                 "\"end_words\":\"New name Hot things (now Hot drinks)\","
                 "\"asked\":[{\"words\":\"New name: Hot things (now Hot drinks)\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}\n");
    CHECK(test, vc_category_failed(4, "This name is taken"));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"open\":\"group:7\",\"name\":\"Hot drinks\","
                 "\"end_words\":\"Refused by the till, Ask again or ask for the old value, This name is taken, New name Hot things (now Hot drinks)\","
                 "\"asked\":[{\"words\":\"New name: Hot things (now Hot drinks)\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"This name is taken\"},"
                 "{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]}\n");
}

static void vc_waits_test_a_place_is_told_and_a_missing_reason_is_no_line(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_ask(POS_CATEGORY_FIELD_ORDER, 12, ""));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"open\":\"group:7\",\"name\":\"Hot drinks\","
                 "\"asked\":[{\"words\":\"Place in the till: 12\"}],\"notes\":[{\"words\":\"Not in the till yet\"}]}\n");
    CHECK(test, vc_category_failed(4, ""));
    CHECK_EQ_STR(test, vc_waits_says(0, 40), "{\"id\":\"7\",\"open\":\"group:7\",\"name\":\"Hot drinks\","
                 "\"end_words\":\"Refused by the till, Ask again or ask for the old value\",\"asked\":[{\"words\":\"Place in the till: 12\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"},"
                 "{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]}\n");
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
    CHECK(test, rows_table_sound(&view_categories_waiting_table) && rows_table_told(&view_categories_waiting_table));
}

static bool vc_waits_utf8_sound(core_str_t text) {
    size_t place = 0u;
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    while (place < text.len) {
        unsigned char lead = bytes[place];
        if (lead < 0x80u) {
            place++;
            continue;
        }
        if (lead < 0xC2u || lead > 0xDFu || place + 2u > text.len) return (lead >= 0xE0u && lead <= 0xEFu && place + 3u <= text.len);
        if ((bytes[place + 1u] & 0xC0u) != 0x80u) return false;
        place += 2u;
    }
    return true;
}

static bool vc_waits_end_valid(core_str_t end) {
    if (end.len > 120u || end.len < 22u) return false;
    if (memcmp(end.ptr, "Refused by the till", 19u) != 0) return false;
    return memcmp(end.ptr + end.len - 3u, "\xE2\x80\xA6", 3u) == 0 && vc_waits_utf8_sound(end);
}

static void vc_waits_test_end_words_cut_and_state_first(ctest_t *test) {
    const rows_field *col = rows_table_column(&view_categories_waiting_table, VIEW_CATEGORIES_SHAPE_WAITING,
                                              core_str_from_cstr("end_words"));
    char name[POS_NAME_BYTES] = {0};
    char reason[POS_REASON_BYTES] = {0};
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    CHECK(test, col != NULL);
    CHECK(test, col->class == ROWS_CLASS_OPEN);
    memset(name, 'a', 55u);
    name[21] = '\xC3';
    name[22] = '\xA9';
    memset(reason, 'r', 63u);
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_waits_ask(POS_CATEGORY_FIELD_NAME, 0, name));
    CHECK(test, vc_category_failed(4, reason));
    (void)vc_waits_says(0, 40);
    CHECK(test, rows_data_open(&data, vc_waits_place, vc_waits_bytes, &view_categories_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    CHECK(test, vc_waits_end_valid(rows_data_text(&data, place, core_str_from_cstr("end_words"), digits)));
}

static bool vc_waits_setup_rename(const char *old_name, const char *new_name) {
    vc_category_spec rename = {.change = 4, .rev = 1, .group = 21, .kind = POS_CHANGE_UPDATE,
                               .mask = POS_CATEGORY_FIELD_NAME, .name = new_name};
    return vc_listed_menu() && vc_group(21, old_name) && vc_category_update(&rename);
}

static void vc_waits_test_long_names_and_bracket_edge(ctest_t *test) {
    char old_name[POS_NAME_BYTES] = {0};
    char new_name[POS_NAME_BYTES] = {0};
    char expected[200] = {0};
    memset(old_name, 'o', 52u);
    memset(new_name, 'n', 52u);
    CHECK(test, vc_waits_setup_rename(old_name, new_name));
    (void)snprintf(expected, sizeof expected, "New name %s (now %s)", new_name, old_name);
    CHECK_EQ_U64(test, strlen(expected), 120u);
    CHECK(test, strstr(vc_waits_says(0, 40), expected) != NULL);
    new_name[52] = 'n';
    CHECK(test, vc_waits_setup_rename(old_name, new_name));
    (void)snprintf(expected, sizeof expected, "\"end_words\":\"New name %s\"", new_name);
    CHECK(test, strstr(vc_waits_says(0, 40), expected) != NULL);
    memset(old_name, 'o', 55u);
    memset(new_name, 'n', 55u);
    CHECK(test, vc_waits_setup_rename(old_name, new_name));
    (void)snprintf(expected, sizeof expected, "New name: %s (now %s)", new_name, old_name);
    CHECK_EQ_U64(test, strlen(expected), 127u);
    CHECK(test, strstr(vc_waits_says(0, 40), expected) != NULL);
}

static void vc_waits_test_empty_old_name(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_group(22, ""));
    vc_category_spec rename = {.change = 4, .rev = 1, .group = 22, .kind = POS_CHANGE_UPDATE,
                               .mask = POS_CATEGORY_FIELD_NAME, .name = "Named"};
    CHECK(test, vc_category_update(&rename));
    CHECK(test, strstr(vc_waits_says(0, 40), "\"end_words\":\"New name Named (now (no name))\"") != NULL);
    CHECK(test, strstr(vc_waits_says(0, 40), "\"asked\":[{\"words\":\"New name: Named (now (no name))\"}]") != NULL);
}

static bool vc_waits_has_pair(const char *end, const char *notes) {
    const char *said = vc_waits_says(0, 40);
    return strstr(said, end) != NULL && strstr(said, notes) != NULL;
}

static bool vc_waits_check_place_edge(void) {
    static const char ask_short[] = "Ask again or ask for the old value";
    static const char ask_change[] = "Ask for the change again, or ask for the old value to leave it as it is";
    char reason[POS_REASON_BYTES] = {0};
    char end[160];
    char notes[180];
    memset(reason, 'r', 63u);
    if (!vc_listed_menu() || !vc_waits_ask(POS_CATEGORY_FIELD_ORDER, 12, "")) return false;
    if (!vc_category_failed(4, reason)) return false;
    (void)snprintf(end, sizeof end, "\"end_words\":\"Refused by the till, %s, %s\"", ask_short, reason);
    (void)snprintf(notes, sizeof notes, "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"%s\"},{\"words\":\"%s\"}]", reason, ask_change);
    return strlen("Refused by the till, ") + strlen(ask_short) + 2u + strlen(reason) == 120u &&
           vc_waits_has_pair(end, notes) && strstr(vc_waits_says(0, 40), "\xE2\x80\xA6") == NULL;
}

static bool vc_waits_check_new_group_refusal(void) {
    static const char drop_end[] = "\"end_words\":\"Refused by the till, Ask for it again or drop it, Too many groups, New group\"";
    static const char drop_notes[] = "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Too many groups\"},"
                                     "{\"words\":\"Ask for it again or drop it\"}]";
    if (!vc_listed_menu() || !vc_local_category(3, 1, "Ciders")) return false;
    if (strstr(vc_waits_says(0, 40), "Ask for it again") != NULL || !vc_category_held(3, "No answer")) return false;
    if (strstr(vc_waits_says(0, 40), "Ask for it again") != NULL || !vc_category_failed(3, "Too many groups")) return false;
    return vc_waits_has_pair(drop_end, drop_notes);
}

static bool vc_waits_check_rename_refusal(void) {
    static const char ren_end[] = "\"end_words\":\"Refused by the till, Ask again or ask for the old value, This name is taken, "
                                  "New name Hot things (now Hot drinks)\"";
    static const char ren_notes[] = "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"This name is taken\"},"
                                    "{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]";
    if (!vc_listed_menu() || !vc_waits_ask(POS_CATEGORY_FIELD_NAME, 0, "Hot things")) return false;
    return vc_category_failed(4, "This name is taken") && vc_waits_has_pair(ren_end, ren_notes);
}

static void vc_waits_test_a_refusal_says_what_a_person_can_do(ctest_t *test) {
    const vc_category_spec retry = {.change = 4, .rev = 2, .group = VC_HOT, .order = 12,
                                    .kind = POS_CHANGE_UPDATE, .mask = POS_CATEGORY_FIELD_ORDER, .name = ""};
    CHECK(test, vc_waits_check_new_group_refusal());
    CHECK(test, vc_waits_check_rename_refusal());
    CHECK(test, vc_waits_check_place_edge());
    CHECK(test, strstr(vc_waits_says(0, 40), "Ask for it again or drop it") == NULL);
    CHECK(test, vc_category_update(&retry));
    CHECK(test, strstr(vc_waits_says(0, 40), "Ask again or ask for the old value") == NULL);
    CHECK(test, strstr(vc_waits_says(0, 40), "Not in the till yet") != NULL);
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

static bool vc_waits_has_line(const char *said, const char *end, const char *asked) {
    return strstr(said, end) != NULL && strstr(said, asked) != NULL;
}

static bool vc_waits_without_bracket(const char *said, const char *end, const char *asked) {
    return vc_waits_has_line(said, end, asked) && strstr(said, "(now ") == NULL;
}

static void vc_waits_test_unread_bound_group_omits_bracket_until_read(ctest_t *test) {
    static const char waiting_end[] = "\"end_words\":\"New name Winter\"";
    static const char refused_end[] = "\"end_words\":\"Refused by the till, Ask again or ask for the old value, "
                                      "This name is taken, New name Winter\"";
    static const char read_end[] = "\"end_words\":\"Refused by the till, Ask again or ask for the old value, "
                                   "This name is taken, New name Winter (now Summer)\"";
    static const char asked_plain[] = "\"asked\":[{\"words\":\"New name: Winter\"}]";
    static const char asked_read[] = "\"asked\":[{\"words\":\"New name: Winter (now Summer)\"}]";
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_waits_add_rename(3, 1, "Summer", "Winter"));
    CHECK(test, vc_waits_bound_waiting(3, 1, 42));
    CHECK(test, vc_waits_without_bracket(vc_waits_says(0, 40), waiting_end, asked_plain));
    CHECK(test, vc_waits_failed_rev(3, 2, "This name is taken"));
    CHECK(test, vc_waits_without_bracket(vc_waits_says(0, 40), refused_end, asked_plain));
    CHECK(test, vc_group(42, "Summer"));
    CHECK(test, vc_waits_has_line(vc_waits_says(0, 40), read_end, asked_read));
}

static void vc_waits_test_unread_twice_renamed_and_mixed_groups(ctest_t *test) {
    const vc_category_spec third = {.change = 3, .rev = 3, .group = POS_GROUP_LOCAL + 1,
                                    .kind = POS_CHANGE_ADD, .mask = POS_CATEGORY_FIELD_NAME, .name = "Winter"};
    const char *said;
    CHECK(test, vc_listed_menu() && vc_waits_add_rename(3, 1, "Summer", "Autumn"));
    CHECK(test, vc_category_update(&third) && vc_waits_bound_waiting(3, 1, 42));
    CHECK(test, vc_waits_ask(POS_CATEGORY_FIELD_NAME, 0, "Hot things"));
    said = vc_waits_says(0, 40);
    CHECK(test, strstr(said, "\"id\":\"42\",\"open\":\"group:42\",\"name\":\"Winter\","
                             "\"end_words\":\"New name Winter\",\"asked\":[{\"words\":\"New name: Winter\"}]") != NULL);
    CHECK(test, strstr(said, "\"id\":\"7\",\"open\":\"group:7\",\"name\":\"Hot things\","
                             "\"end_words\":\"New name Hot things (now Hot drinks)\","
                             "\"asked\":[{\"words\":\"New name: Hot things (now Hot drinks)\"}]") != NULL);
}

static void vc_waits_test_bound_group_read_without_a_name(ctest_t *test) {
    CHECK(test, vc_listed_menu() && vc_waits_add_rename(3, 1, "Summer", "Winter") && vc_waits_bound_waiting(3, 1, 42));
    CHECK(test, vc_group(42, "") && vc_category_listed(42, 6));
    CHECK(test, vc_waits_has_line(vc_waits_says(0, 40), "\"end_words\":\"New name Winter (now (no name))\"",
                                  "\"asked\":[{\"words\":\"New name: Winter (now (no name))\"}]"));
}

CTEST_SUITE("view_categories_waits",
            {"a_refusal_says_what_a_person_can_do", vc_waits_test_a_refusal_says_what_a_person_can_do},
            {"end_words_cut_and_state_first", vc_waits_test_end_words_cut_and_state_first},
            {"long_names_and_bracket_edge", vc_waits_test_long_names_and_bracket_edge},
            {"empty_old_name", vc_waits_test_empty_old_name},
            {"unread_bound_group_omits_bracket_until_read", vc_waits_test_unread_bound_group_omits_bracket_until_read},
            {"unread_twice_renamed_and_mixed_groups", vc_waits_test_unread_twice_renamed_and_mixed_groups},
            {"bound_group_read_without_a_name", vc_waits_test_bound_group_read_without_a_name},
            {"a_new_group_waits_or_is_refused", vc_waits_test_a_new_group_waits_or_is_refused},
            {"a_till_that_did_not_answer_is_told", vc_waits_test_a_till_that_did_not_answer_is_told},
            {"a_new_name_waits_or_is_refused", vc_waits_test_a_new_name_waits_or_is_refused},
            {"a_place_is_told_and_a_missing_reason_is_no_line", vc_waits_test_a_place_is_told_and_a_missing_reason_is_no_line},
            {"the_list_goes_on_after_a_group", vc_waits_test_the_list_goes_on_after_a_group},
            {"only_an_owner_is_answered", vc_waits_test_only_an_owner_is_answered},
            {"a_short_place_is_no_answer", vc_waits_test_a_short_place_is_no_answer})
