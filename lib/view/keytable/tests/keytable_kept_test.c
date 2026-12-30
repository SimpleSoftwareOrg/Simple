#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

static const char *const kept[] = {
    "Ctrl+W",      "Ctrl+Shift+W", "Ctrl+Alt+W",   "Ctrl+T",        "Ctrl+Shift+T",  "Ctrl+N", "Ctrl+Shift+N", "Ctrl+Shift+P",
    "Ctrl+Q",      "Ctrl+Shift+Q", "Ctrl+Shift+F", "Ctrl+Tab",      "Ctrl+Shift+Tab", "Ctrl+PageUp", "Ctrl+PageDown", "Ctrl+{",
    "Ctrl+}",      "Ctrl+Alt+Left", "Ctrl+Alt+Right", "Ctrl+F4",    "Alt+F4",        "F11",    "Tab",          "Shift+Tab",
    "Command+W",   "cmd+t",
};

static const char *const left_free[] = {"Ctrl+Enter", "Alt+1", "Alt+8",  "F6",     "Shift+F10", "Ctrl+Shift+Left", "Ctrl+Shift+Up",
                                        "Alt+W",      "Alt+T", "Escape", "Ctrl+F", "Ctrl+P",    "Shift+PageUp",    "F4"};

static keytable_rc start_with(const char *key) {
    static keytable table;
    static keytable_action action;
    uint32_t which = 0;
    action = (keytable_action){"one", "", key, KEYTABLE_MOVES};
    return keytable_start(&table, &action, 1, &which);
}

static keytable_rc change_to(const char *key) {
    static keytable table;
    char bytes[KEYTABLE_CHANGE_MAX];
    core_buf_t line;
    uint32_t which = 0;
    if (keytable_kit_start(&table) == NULL || !core_buf_init(&line, bytes, sizeof bytes)) return KEYTABLE_NAME;
    core_buf_put_str(&line, core_str_from_cstr("key stop "));
    core_buf_put_str(&line, core_str_from_cstr(key));
    return keytable_kit_change(&table, core_buf_cstr(&line), &which);
}

static void t_a_key_of_the_browser_is_refused(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof kept / sizeof kept[0]; row++) {
        CHECK_EQ_I64(test, start_with(kept[row]), KEYTABLE_KEPT);
        CHECK_EQ_I64(test, change_to(kept[row]), KEYTABLE_KEPT);
    }
}

static void t_the_keys_beside_them_are_free(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof left_free / sizeof left_free[0]; row++) {
        CHECK_EQ_I64(test, start_with(left_free[row]), KEYTABLE_OK);
        CHECK_EQ_I64(test, change_to(left_free[row]), KEYTABLE_OK);
    }
}

CTEST_SUITE("keytable_kept", {"a_key_of_the_browser_is_refused", t_a_key_of_the_browser_is_refused},
            {"the_keys_beside_them_are_free", t_the_keys_beside_them_are_free})
