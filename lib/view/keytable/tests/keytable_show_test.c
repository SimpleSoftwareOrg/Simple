#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum { SMALL_ROOM = 7 };

static uint32_t found_at(const keytable *table, const char *panel, const char *key) {
    keytable_row row;
    bool found = keytable_find(table, core_str_from_cstr(panel), keytable_kit_key(key), &row);
    return found == (row.action != KEYTABLE_NONE) ? row.action : UINT32_MAX;
}

static void t_the_panel_in_focus_comes_first(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key next N", &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, found_at(&table, "runs", "N"), NEXT);
    CHECK_EQ_U64(test, found_at(&table, "asks", "N"), FRESH);
    CHECK_EQ_U64(test, found_at(&table, "", "N"), FRESH);
    CHECK_EQ_U64(test, found_at(&table, "runs", "Ctrl+K"), FIND);
    CHECK_EQ_U64(test, found_at(&table, "asks", "J"), KEYTABLE_NONE);
    CHECK_EQ_U64(test, found_at(&table, "asks", "O"), OPEN_IT);
    CHECK_EQ_U64(test, found_at(&table, "", "O"), KEYTABLE_NONE);
    CHECK_EQ_U64(test, found_at(&table, "runs", "Shift+N"), KEYTABLE_NONE);
    CHECK_EQ_U64(test, found_at(&table, "", "no key"), KEYTABLE_NONE);
}

static void t_the_page_lists_every_action_by_place(ctest_t *test) {
    static const uint32_t order[KEYTABLE_KIT_ACTIONS] = {FIND, FRESH, STOP, NEXT, DISCARD, OPEN_IT, APPROVE, SEND_BACK};
    static keytable table;
    static keytable_row rows[KEYTABLE_ACTIONS_MAX];
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key approve Alt+Y", &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, keytable_list(&table, rows), KEYTABLE_KIT_ACTIONS);
    for (uint32_t row = 0; row < KEYTABLE_KIT_ACTIONS; row++) CHECK_EQ_U64(test, rows[row].action, order[row]);
    CHECK_EQ_STR(test, keytable_kit_write(rows[6].key), "Alt+Y");
    CHECK_EQ_STR(test, keytable_kit_write(rows[6].standard), "Enter");
    CHECK(test, rows[6].again && rows[7].again);
    CHECK_EQ_STR(test, keytable_kit_write(rows[2].key), "none");
    CHECK(test, !rows[2].again);
}

static void t_the_text_in_a_menu_is_the_key_that_works_there(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", FIND), "Ctrl+K");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", FRESH), "N twice");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "asks", APPROVE), "Enter");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", APPROVE), "none");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", STOP), "none");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", KEYTABLE_KIT_ACTIONS), "none");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", UINT32_MAX), "none");
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key next N", &which), KEYTABLE_OK);
    CHECK_EQ_STR(test, keytable_kit_text(&table, "runs", FRESH), "none");
    CHECK_EQ_STR(test, keytable_kit_text(&table, "asks", FRESH), "N twice");
}

static void t_a_text_without_room_is_no_text(ctest_t *test) {
    static keytable table;
    char bytes[SMALL_ROOM];
    core_buf_t text;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, keytable_text(&table, (core_str_t){0}, FIND, &text));
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, !keytable_text(&table, (core_str_t){0}, FRESH, &text));
}

CTEST_SUITE("keytable_show", {"the_panel_in_focus_comes_first", t_the_panel_in_focus_comes_first},
            {"the_page_lists_every_action_by_place", t_the_page_lists_every_action_by_place},
            {"the_text_in_a_menu_is_the_key_that_works_there", t_the_text_in_a_menu_is_the_key_that_works_there},
            {"a_text_without_room_is_no_text", t_a_text_without_room_is_no_text})
