#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum { LINE_ROOM = 128 };

typedef struct refusal {
    const char *line;
    uint32_t reason;
    uint32_t which;
} refusal;

static const refusal refusals[] = {
    {"", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key find", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key find ", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key  off", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key find F2 ", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key find Ctrl + F", KEYTABLE_WORD, KEYTABLE_NONE},
    {"keys find F2", KEYTABLE_WORD, KEYTABLE_NONE},
    {"key search F2", KEYTABLE_UNKNOWN, KEYTABLE_NONE},
    {"key Find F2", KEYTABLE_UNKNOWN, KEYTABLE_NONE},
    {"key find Hyper+F", KEYTABLE_KEY, FIND},
    {"key find Off", KEYTABLE_KEY, FIND},
    {"key find Shift+?", KEYTABLE_SIGN, FIND},
    {"key find Ctrl+W", KEYTABLE_KEPT, FIND},
    {"key approve Y", KEYTABLE_LETTER, APPROVE},
    {"key find n", KEYTABLE_TAKEN, FRESH},
    {"key send_back O", KEYTABLE_TAKEN, OPEN_IT},
};

static void t_each_refusal_has_its_reason_and_changes_nothing(ctest_t *test) {
    static keytable table;
    CHECK(test, keytable_kit_start(&table) != NULL);
    for (uint32_t row = 0; row < sizeof refusals / sizeof refusals[0]; row++) {
        uint32_t which = 0;
        CHECK_EQ_U64(test, keytable_kit_change(&table, refusals[row].line, &which), refusals[row].reason);
        CHECK_EQ_U64(test, which, refusals[row].which);
        CHECK(test, keytable_kit_is_standard(&table));
    }
}

static void t_a_line_has_96_bytes_at_most(ctest_t *test) {
    static keytable table;
    char line[LINE_ROOM] = "key find ";
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    memset(line + strlen("key find "), 'x', KEYTABLE_CHANGE_MAX - strlen("key find "));
    CHECK_EQ_I64(test, keytable_kit_change(&table, line, &which), KEYTABLE_KEY);
    line[KEYTABLE_CHANGE_MAX] = 'x';
    CHECK_EQ_I64(test, keytable_kit_change(&table, line, &which), KEYTABLE_LONG);
    CHECK_EQ_U64(test, which, KEYTABLE_NONE);
}

static void t_a_key_is_set_put_off_and_put_back(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key approve Command+Enter", &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, which, APPROVE);
    CHECK_EQ_STR(test, keytable_kit_write(table.keys[APPROVE]), "Ctrl+Enter");
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key approve Ctrl+Enter", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key approve off", &which), KEYTABLE_OK);
    CHECK_EQ_STR(test, keytable_kit_write(table.keys[APPROVE]), "none");
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key stop off", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key approve standard", &which), KEYTABLE_OK);
    CHECK_EQ_STR(test, keytable_kit_write(table.keys[APPROVE]), "Enter");
    CHECK(test, keytable_kit_is_standard(&table));
}

static void t_the_same_key_at_another_place_is_free(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key next O", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key find O", &which), KEYTABLE_OK);
}

static void t_standard_after_two_actions_changed_keys(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK(test, keytable_kit_start(&table) != NULL);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key open_it off", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key send_back O", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key open_it B", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key open_it standard", &which), KEYTABLE_TAKEN);
    CHECK_EQ_U64(test, which, SEND_BACK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key standard", &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, which, KEYTABLE_NONE);
    CHECK(test, keytable_kit_is_standard(&table));
}

CTEST_SUITE("keytable_change", {"each_refusal_has_its_reason_and_changes_nothing", t_each_refusal_has_its_reason_and_changes_nothing},
            {"a_line_has_96_bytes_at_most", t_a_line_has_96_bytes_at_most},
            {"a_key_is_set_put_off_and_put_back", t_a_key_is_set_put_off_and_put_back},
            {"the_same_key_at_another_place_is_free", t_the_same_key_at_another_place_is_free},
            {"standard_after_two_actions_changed_keys", t_standard_after_two_actions_changed_keys})
