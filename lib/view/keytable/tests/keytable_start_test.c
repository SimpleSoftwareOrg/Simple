#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum { ROWS = 3, NO_KIND = 3, NAME_ROOM = 8 };

typedef struct bad_table {
    keytable_action actions[ROWS];
    uint32_t reason;
    uint32_t which;
} bad_table;

static const bad_table bad_tables[] = {
    {{{"one", "", "J", KEYTABLE_MOVES}, {"One", "", "K", KEYTABLE_MOVES}}, KEYTABLE_NAME, 1},
    {{{"", "", "J", KEYTABLE_MOVES}}, KEYTABLE_NAME, 0},
    {{{NULL, "", "J", KEYTABLE_MOVES}}, KEYTABLE_NAME, 0},
    {{{"1st", "", "J", KEYTABLE_MOVES}}, KEYTABLE_NAME, 0},
    {{{"abcdefghijklmnopqrstuvwxy", "", "J", KEYTABLE_MOVES}}, KEYTABLE_NAME, 0},
    {{{"one", "two words", "J", KEYTABLE_MOVES}}, KEYTABLE_PLACE, 0},
    {{{"one", "", "J", NO_KIND}}, KEYTABLE_KIND, 0},
    {{{"one", "", "J", KEYTABLE_MOVES}, {"two", "", "K", KEYTABLE_MOVES}, {"one", "runs", "L", KEYTABLE_MOVES}}, KEYTABLE_TWICE, 2},
    {{{"one", "", "J", KEYTABLE_MOVES}, {"two", "", "Hyper+K", KEYTABLE_MOVES}}, KEYTABLE_KEY, 1},
    {{{"one", "", "off", KEYTABLE_MOVES}}, KEYTABLE_KEY, 0},
    {{{"one", "", "Shift+1", KEYTABLE_MOVES}}, KEYTABLE_SIGN, 0},
    {{{"one", "", "J", KEYTABLE_MOVES}, {"two", "", "Ctrl+W", KEYTABLE_MOVES}}, KEYTABLE_KEPT, 1},
    {{{"one", "", "J", KEYTABLE_MOVES}, {"two", "", "K", KEYTABLE_FINAL}}, KEYTABLE_LETTER, 1},
    {{{"one", "", "J", KEYTABLE_MOVES}, {"two", "", "K", KEYTABLE_MOVES}, {"six", NULL, "k", KEYTABLE_MOVES}}, KEYTABLE_TAKEN, 1},
};

static bool is_empty(const keytable *table) {
    static const keytable empty;
    return memcmp(table, &empty, sizeof empty) == 0;
}

static uint32_t rows_of(const bad_table *bad) {
    uint32_t rows = ROWS;
    while (rows > 1 && bad->actions[rows - 1].key == NULL) rows--;
    return rows;
}

static void t_each_fault_of_a_standard_table_has_its_reason(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof bad_tables / sizeof bad_tables[0]; row++) {
        static keytable table;
        uint32_t which = UINT32_MAX;
        memset(&table, 0xa5, sizeof table);
        CHECK_EQ_U64(test, keytable_start(&table, bad_tables[row].actions, rows_of(&bad_tables[row]), &which), bad_tables[row].reason);
        CHECK_EQ_U64(test, which, bad_tables[row].which);
        CHECK(test, is_empty(&table));
    }
}

static const keytable_action *many_actions(const char *last_key) {
    static keytable_action actions[KEYTABLE_ACTIONS_MAX + 1];
    static char names[KEYTABLE_ACTIONS_MAX + 1][NAME_ROOM];
    static char keys[KEYTABLE_PLACE_KEYS_MAX][2];
    for (uint32_t row = 0; row <= KEYTABLE_ACTIONS_MAX; row++) {
        core_buf_t name;
        if (!core_buf_init(&name, names[row], NAME_ROOM)) return NULL;
        core_buf_put_char(&name, 'n');
        core_buf_put_u64(&name, row);
        actions[row] = (keytable_action){.name = names[row], .kind = KEYTABLE_MOVES};
        if (row >= KEYTABLE_PLACE_KEYS_MAX) continue;
        keys[row][0] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345"[row];
        actions[row].key = keys[row];
    }
    actions[KEYTABLE_PLACE_KEYS_MAX].key = last_key;
    return actions;
}

static void t_a_place_has_32_keys_at_most(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK_EQ_I64(test, keytable_start(&table, many_actions("9"), KEYTABLE_PLACE_KEYS_MAX, &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_start(&table, many_actions("9"), KEYTABLE_PLACE_KEYS_MAX + 1, &which), KEYTABLE_FULL);
    CHECK_EQ_U64(test, which, KEYTABLE_PLACE_KEYS_MAX);
    CHECK_EQ_I64(test, keytable_start(&table, many_actions(NULL), KEYTABLE_PLACE_KEYS_MAX + 1, &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key n32 9", &which), KEYTABLE_FULL);
    CHECK_EQ_U64(test, which, KEYTABLE_PLACE_KEYS_MAX);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key n0 8", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key n0 off", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key n32 9", &which), KEYTABLE_OK);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key n0 standard", &which), KEYTABLE_FULL);
}

static void t_a_table_has_256_actions_at_most(ctest_t *test) {
    static keytable table;
    uint32_t which = 0;
    CHECK_EQ_I64(test, keytable_start(&table, many_actions(NULL), KEYTABLE_ACTIONS_MAX, &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, table.count, KEYTABLE_ACTIONS_MAX);
    CHECK_EQ_I64(test, keytable_start(&table, many_actions(NULL), KEYTABLE_ACTIONS_MAX + 1, &which), KEYTABLE_MANY);
    CHECK_EQ_U64(test, which, KEYTABLE_NONE);
    CHECK(test, is_empty(&table));
}

static void t_a_table_without_actions(ctest_t *test) {
    static keytable table;
    static keytable_row rows[KEYTABLE_ACTIONS_MAX];
    uint32_t which = 0;
    CHECK_EQ_I64(test, keytable_start(&table, NULL, 0, &which), KEYTABLE_OK);
    CHECK_EQ_U64(test, keytable_list(&table, rows), 0);
    CHECK_EQ_I64(test, keytable_kit_change(&table, "key find off", &which), KEYTABLE_UNKNOWN);
}

CTEST_SUITE("keytable_start", {"each_fault_of_a_standard_table_has_its_reason", t_each_fault_of_a_standard_table_has_its_reason},
            {"a_place_has_32_keys_at_most", t_a_place_has_32_keys_at_most},
            {"a_table_has_256_actions_at_most", t_a_table_has_256_actions_at_most}, {"a_table_without_actions", t_a_table_without_actions})
