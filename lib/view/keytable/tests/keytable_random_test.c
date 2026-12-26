#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum {
    CHANGES = 10000,
    SEED = 1592,
    ACTIONS = 40,
    IN_PANEL = 4,
    WITH_KEY = 30,
    POOL = 52,
    LETTERS = 26,
    FIRST_ALT = 39,
    KEPT_FROM = 50,
    NO_KEY = POOL,
    WISHES = 64,
    WISH_OFF = POOL,
    WISH_STANDARD = POOL + 2,
    NAME_ROOM = 8,
    LINE_ROOM = 64,
    REASONS = KEYTABLE_TWICE + 1,
    LEAST_OF_EACH = 50
};

static const char *const pool[POOL] = {
    "A",      "B",      "C",      "D",      "E",      "F",      "G",      "H",      "I",      "J",      "K",      "L",      "M",
    "N",      "O",      "P",      "Q",      "R",      "S",      "T",      "U",      "V",      "W",      "X",      "Y",      "Z",
    "Ctrl+A", "Ctrl+B", "Ctrl+C", "Ctrl+D", "Ctrl+E", "Ctrl+F", "Ctrl+G", "Ctrl+H", "Ctrl+I", "Ctrl+J", "Ctrl+K", "Ctrl+L", "Ctrl+M",
    "Alt+1",  "Alt+2",  "Alt+3",  "Alt+4",  "Alt+5",  "Alt+6",  "F1",     "F2",     "F3",     "F4",     "Enter",  "Ctrl+W", "Ctrl+T"};

typedef struct model {
    keytable_action actions[ACTIONS];
    char names[ACTIONS][NAME_ROOM];
    uint32_t standard[ACTIONS];
    uint32_t keys[ACTIONS];
} model;

typedef struct wish {
    char line[LINE_ROOM];
    uint32_t action;
    uint32_t key;
} wish;

static bool is_final(uint32_t action) {
    return action % 4 == 3;
}

static bool make_model(model *expected) {
    for (uint32_t action = 0; action < ACTIONS; action++) {
        core_buf_t name;
        uint32_t key = action < WITH_KEY ? action : (uint32_t)NO_KEY;
        if (is_final(action) && key != NO_KEY) key = FIRST_ALT + action / 4;
        if (!core_buf_init(&name, expected->names[action], NAME_ROOM)) return false;
        core_buf_put_char(&name, 'n');
        core_buf_put_u64(&name, action);
        expected->standard[action] = key;
        expected->keys[action] = key;
        expected->actions[action] = (keytable_action){.name = expected->names[action],
                                                      .place = action < ACTIONS - IN_PANEL ? "" : "runs",
                                                      .key = key == NO_KEY ? "" : pool[key],
                                                      .kind = is_final(action) ? KEYTABLE_FINAL : KEYTABLE_MOVES};
    }
    return true;
}

static bool make_wish(wish *next, const model *expected, simrng_t *random) {
    core_buf_t line;
    uint32_t kind = (uint32_t)simrng_below(random, WISHES);
    next->action = (uint32_t)simrng_below(random, ACTIONS);
    next->key = kind < POOL ? kind : expected->standard[next->action];
    if (kind == WISH_OFF || kind == WISH_OFF + 1) next->key = NO_KEY;
    if (!core_buf_init(&line, next->line, sizeof next->line)) return false;
    core_buf_put_str(&line, core_str_from_cstr("key "));
    core_buf_put_str(&line, core_str_from_cstr(expected->names[next->action]));
    core_buf_put_char(&line, ' ');
    if (kind < POOL) core_buf_put_str(&line, core_str_from_cstr(pool[kind]));
    if (kind >= POOL) core_buf_put_str(&line, core_str_from_cstr(kind < WISH_STANDARD ? "off" : "standard"));
    return !core_buf_overflow(&line);
}

static bool in_panel(uint32_t action) {
    return action >= ACTIONS - IN_PANEL;
}

static keytable_rc expected_at_place(const model *expected, const wish *next) {
    uint32_t others = 0;
    for (uint32_t other = 0; other < ACTIONS; other++) {
        if (other == next->action || in_panel(other) != in_panel(next->action)) continue;
        if (expected->keys[other] == next->key) return KEYTABLE_TAKEN;
        others += expected->keys[other] == NO_KEY ? 0u : 1u;
    }
    return others == KEYTABLE_PLACE_KEYS_MAX ? KEYTABLE_FULL : KEYTABLE_OK;
}

static keytable_rc expected_reason(const model *expected, const wish *next) {
    if (next->key == NO_KEY) return KEYTABLE_OK;
    if (next->key >= KEPT_FROM) return KEYTABLE_KEPT;
    if (is_final(next->action) && next->key < LETTERS) return KEYTABLE_LETTER;
    return expected_at_place(expected, next);
}

static bool same_key(keytable_key left, keytable_key right) {
    return left.hold == right.hold && left.code == right.code;
}

static bool nobody_shares(const keytable *table, uint32_t action) {
    for (uint32_t other = 0; other < action; other++) {
        if (in_panel(other) != in_panel(action) || table->keys[action].code == 0) continue;
        if (same_key(table->keys[other], table->keys[action])) return false;
    }
    return true;
}

static bool is_as_expected(const keytable *table, const model *expected) {
    for (uint32_t action = 0; action < ACTIONS; action++) {
        uint32_t key = expected->keys[action];
        keytable_key wanted = key == NO_KEY ? (keytable_key){0} : keytable_kit_key(pool[key]);
        if (!same_key(table->keys[action], wanted) || !nobody_shares(table, action)) return false;
    }
    return true;
}

static void check_standard(ctest_t *test, const keytable *table) {
    static keytable copy;
    uint32_t which = 0;
    copy = *table;
    CHECK_EQ_I64(test, keytable_kit_change(&copy, "key standard", &which), KEYTABLE_OK);
    CHECK(test, keytable_kit_is_standard(&copy));
}

static void t_10000_changes_never_give_two_actions_one_key(ctest_t *test) {
    static keytable table;
    static model expected;
    uint32_t seen[REASONS] = {0};
    uint32_t which = 0;
    simrng_t random;
    wish next;
    simrng_seed(&random, SEED);
    CHECK(test, make_model(&expected));
    CHECK_EQ_I64(test, keytable_start(&table, expected.actions, ACTIONS, &which), KEYTABLE_OK);
    for (uint32_t change = 0; change < CHANGES && make_wish(&next, &expected, &random); change++) {
        keytable_rc reason = expected_reason(&expected, &next);
        if (reason == KEYTABLE_OK) expected.keys[next.action] = next.key;
        seen[reason]++;
        CHECK_EQ_I64(test, keytable_kit_change(&table, next.line, &which), reason);
        CHECK(test, is_as_expected(&table, &expected));
        check_standard(test, &table);
    }
    CHECK_EQ_U64(test, seen[KEYTABLE_OK] + seen[KEYTABLE_KEPT] + seen[KEYTABLE_LETTER] + seen[KEYTABLE_TAKEN] + seen[KEYTABLE_FULL], CHANGES);
    for (uint32_t reason = KEYTABLE_KEPT; reason <= KEYTABLE_FULL; reason++) CHECK(test, seen[reason] >= LEAST_OF_EACH);
    CHECK(test, seen[KEYTABLE_OK] >= LEAST_OF_EACH);
}

CTEST_SUITE("keytable_random", {"10000_changes_never_give_two_actions_one_key", t_10000_changes_never_give_two_actions_one_key})
