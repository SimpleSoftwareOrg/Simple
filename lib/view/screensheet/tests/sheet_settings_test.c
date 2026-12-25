#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct settings_row {
    const char *present;
    const char *instruction;
    uint16_t reason;
    const char *after;
} settings_row;

static void settings_rows_hold(ctest_t *test, const settings_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        sheet_kit_try how = {.compiled = "a b w", .present = rows[index].present, .instruction = rows[index].instruction};
        CHECK_EQ_U64(test, sheet_kit_apply(&how), rows[index].reason);
        CHECK_EQ_STR(test, sheet_kit_text(), rows[index].after);
    }
}

static void t_a_setting_is_kept_once_and_sorted(ctest_t *test) {
    static const settings_row rows[] = {
        {"", "set b rows 8", 0, "set b rows 8"},
        {"set b rows 8", "set b rows 9", 0, "set b rows 9"},
        {"set b rows 8", "set a show line", 0, "set a show line\nset b rows 8"},
        {"set b show line", "set b rows 8", 0, "set b rows 8\nset b show line"},
        {"set b rows 8", "set b shelf 12", 0, "set b rows 8\nset b shelf 12"},
        {"set b rows 8", "set b rows 8", SCREENREASON_SAME, ""},
        {"set a rows 8;set b rows 8", "set a rows standard", 0, "set b rows 8"},
        {"set b rows 8", "set b rows standard", 0, ""},
        {"", "set b rows standard", SCREENREASON_SAME, ""},
        {"set b old 8", "set b old standard", 0, ""},
        {"", "set . order standard", SCREENREASON_SAME, ""},
    };
    settings_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_key_or_value_the_block_does_not_have_is_refused(ctest_t *test) {
    static const settings_row rows[] = {
        {"", "set a rows 3", 0, "set a rows 3"},
        {"", "set a rows 2", SCREENREASON_VALUE, ""},
        {"", "set a rows 40", 0, "set a rows 40"},
        {"", "set a rows 41", SCREENREASON_VALUE, ""},
        {"", "set a rows 08", SCREENREASON_VALUE, ""},
        {"", "set a rows many", SCREENREASON_VALUE, ""},
        {"", "set a span 30", 0, "set a span 30"},
        {"", "set a span 31", SCREENREASON_VALUE, ""},
        {"", "set a show never", SCREENREASON_VALUE, ""},
        {"", "set a colour red", SCREENREASON_KEY, ""},
        {"", "set a colour standard", SCREENREASON_KEY, ""},
        {"", "set w rows 8", SCREENREASON_KEY, ""},
    };
    settings_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_width_is_kept_once_and_sorted(ctest_t *test) {
    static const settings_row rows[] = {
        {"", "size b half", 0, "size b half"},
        {"size b half", "size a full", 0, "size a full\nsize b half"},
        {"size b half", "size b third", 0, "size b third"},
        {"size b half", "size b half", SCREENREASON_SAME, ""},
        {"size a full;size b half", "size a standard", 0, "size b half"},
        {"", "size a standard", SCREENREASON_SAME, ""},
        {"", "size a wide", SCREENREASON_FORM, ""},
    };
    settings_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_only_a_page_of_ones_own_has_a_title_of_ones_own(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b", .present = "", .instruction = "title Friday"};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_CLUB_TITLE);
    how = (sheet_kit_try){.is_own_page = true, .present = "title Thursday;order a;added a", .instruction = "title Friday"};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "title Friday\norder a\nadded a");
}

CTEST_SUITE("screensheet_settings",
    { "a_setting_is_kept_once_and_sorted", t_a_setting_is_kept_once_and_sorted },
    { "a_key_or_value_the_block_does_not_have_is_refused", t_a_key_or_value_the_block_does_not_have_is_refused },
    { "a_width_is_kept_once_and_sorted", t_a_width_is_kept_once_and_sorted },
    { "only_a_page_of_ones_own_has_a_title_of_ones_own", t_only_a_page_of_ones_own_has_a_title_of_ones_own })
