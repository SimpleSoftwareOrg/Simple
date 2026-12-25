#include <stdlib.h>
#include <string.h>

#include "lib/ds/testsgone/tests/testsgone_kit.h"

enum { ALL = 12, HEAD = 10, EACH = 3, BYTES = HEAD + ALL * EACH, FOLDERS = 7, KINDS = 5, MODELS = 3, ROOMS = 14, BYTE = 256, HIGH = 16 };

static const char *const g_texts[ALL] = {
    "lib/a/b:p_test#one", "lib/a/b:p_test#two", "lib/a/b:q_test#one", "lib/a/b:q_test#two", "lib/a:p_test#one",  "lib/a:p_test#two",
    "lib/a:q_test#one",   "lib/a:q_test#two",   "lib/ab:p_test#one",  "lib/ab:p_test#two",  "lib/ab:q_test#one", "lib/ab:q_test#two",
};
static const char *const g_folders[FOLDERS] = {"lib/a", "lib/a/b", "lib/ab", "lib", "", "lib/a/", "lib/a:p_test"};
static const uint32_t g_inside[FOLDERS] = {0x0FF, 0x00F, 0xF00, 0xFFF, 0, 0, 0};

typedef struct choice {
    uint32_t kind;
    uint32_t count;
    uint32_t names[2];
    uint32_t folder;
    uint32_t reader;
    bool folder_is_gone;
    bool agrees;
} choice;

typedef struct fuzz_state {
    uint8_t bytes[BYTES];
    uint32_t before_set;
    uint32_t after_set;
    uint32_t word_set;
    uint32_t writer;
    uint32_t room;
    choice choices[ALL];
    testsgone_test before[ALL];
    testsgone_test after[ALL];
    testsgone_test names[ALL][2];
    testsgone_word words[ALL];
    testsgone_finding findings[ROOMS];
    testsgone_change change;
} fuzz_state;

static fuzz_state g_state;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_in(uint32_t set, uint32_t number) {
    return (set >> number) % 2 == 1;
}

static uint32_t read_set(uint32_t place) {
    return g_state.bytes[place] + (uint32_t)BYTE * (g_state.bytes[place + 1] % HIGH);
}

static choice read_choice(uint32_t number) {
    const uint8_t *bytes = &g_state.bytes[HEAD + number * EACH];
    uint32_t rest = bytes[2] / FOLDERS;
    return (choice){
        .kind = bytes[0] % KINDS,
        .count = bytes[0] / KINDS % 3,
        .names = {bytes[1] % ALL, bytes[1] / ALL % ALL},
        .folder = bytes[2] % FOLDERS,
        .reader = rest / 4 % MODELS,
        .folder_is_gone = rest % 2 == 1,
        .agrees = rest / 2 % 2 == 1,
    };
}

static void read_input(const uint8_t *data, size_t size) {
    memset(&g_state, 0, sizeof g_state);
    if (size > 0) memcpy(g_state.bytes, data, size < BYTES ? size : BYTES);
    g_state.before_set = read_set(0);
    g_state.after_set = read_set(2);
    g_state.word_set = read_set(4);
    g_state.writer = g_state.bytes[6] % MODELS;
    g_state.room = g_state.bytes[7] % ROOMS;
    for (uint32_t number = 0; number < ALL; number++) g_state.choices[number] = read_choice(number);
}

static testsgone_list fill_list(testsgone_test *into, uint32_t set) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < ALL; number++) {
        if (!is_in(set, number)) continue;
        into[count] = testsgone_kit_test(g_texts[number]);
        count++;
    }
    return (testsgone_list){into, count};
}

static void add_word(uint32_t number) {
    const choice *said = &g_state.choices[number];
    testsgone_test *names = g_state.names[number];
    for (uint32_t index = 0; index < 2; index++) names[index] = testsgone_kit_test(g_texts[said->names[index]]);
    g_state.words[g_state.change.word_count] = (testsgone_word){
        .test = testsgone_kit_test(g_texts[number]),
        .names = {names, said->count},
        .folder = core_str_from_cstr(g_folders[said->folder]),
        .kind = (testsgone_kind)said->kind,
        .reader_model = said->reader,
        .folder_is_gone = said->folder_is_gone,
        .reader_agrees = said->agrees,
    };
    g_state.change.word_count++;
}

static void build_change(void) {
    g_state.change.before = fill_list(g_state.before, g_state.before_set);
    g_state.change.after = fill_list(g_state.after, g_state.after_set);
    g_state.change.words = g_state.words;
    g_state.change.writer_model = g_state.writer;
    for (uint32_t number = 0; number < ALL; number++) {
        if (is_in(g_state.word_set, number)) add_word(number);
    }
}

static testsgone_reason wanted_moved(const choice *said) {
    if (said->count != 1) return TESTSGONE_WRONG_COUNT;
    if (!is_in(g_state.after_set, said->names[0])) return TESTSGONE_NEW_MISSING;
    return is_in(g_state.before_set, said->names[0]) ? TESTSGONE_NEW_IS_OLD : TESTSGONE_EXPLAINED;
}

static testsgone_reason wanted_replaced(const choice *said) {
    if (said->count == 0) return TESTSGONE_WRONG_COUNT;
    bool both = is_in(g_state.after_set, said->names[0]) && (said->count == 1 || is_in(g_state.after_set, said->names[1]));
    return both ? TESTSGONE_EXPLAINED : TESTSGONE_NEW_MISSING;
}

static testsgone_reason wanted_gone(const choice *said, uint32_t number) {
    uint32_t inside = g_inside[said->folder];
    if (!is_in(inside, number)) return TESTSGONE_OTHER_FOLDER;
    return said->folder_is_gone && (inside & g_state.after_set) == 0 ? TESTSGONE_EXPLAINED : TESTSGONE_FOLDER_STANDS;
}

static testsgone_reason wanted_reader(const choice *said) {
    if (!said->agrees) return TESTSGONE_NOT_AGREED;
    if (said->reader * g_state.writer == 0) return TESTSGONE_MODEL_UNKNOWN;
    return said->reader + g_state.writer == 3 ? TESTSGONE_EXPLAINED : TESTSGONE_SAME_MODEL;
}

static testsgone_reason wanted_reason(uint32_t number) {
    const choice *said = &g_state.choices[number];
    testsgone_reason reason = TESTSGONE_UNKNOWN_KIND;
    if (!is_in(g_state.word_set, number)) return TESTSGONE_NO_WORD;
    if (said->kind == 1) reason = wanted_moved(said);
    if (said->kind == 2) reason = wanted_replaced(said);
    if (said->kind == 3) reason = wanted_gone(said, number);
    return reason == TESTSGONE_EXPLAINED ? wanted_reader(said) : reason;
}

static void check_look(void) {
    testsgone_report report = testsgone_look(&g_state.change, g_state.findings, g_state.room);
    uint32_t gone = 0;
    uint32_t refused = 0;
    uint32_t place = 0;
    for (uint32_t number = 0; number < ALL; number++) {
        if (!is_in(g_state.before_set, number)) continue;
        uint32_t here = place++;
        if (is_in(g_state.after_set, number)) continue;
        testsgone_reason reason = wanted_reason(number);
        gone++;
        if (reason == TESTSGONE_EXPLAINED) continue;
        if (refused < g_state.room) require(g_state.findings[refused].test == here && g_state.findings[refused].reason == reason);
        refused++;
    }
    require(report.rc == TESTSGONE_LOOKED && report.place == 0);
    require(report.gone == gone && report.refused == refused);
}

static void check_swapped(void) {
    uint32_t count = g_state.change.before.count;
    if (g_state.bytes[8] % 2 == 0 || count < 2) return;
    uint32_t place = 1 + g_state.bytes[9] % (count - 1);
    testsgone_test held = g_state.before[place];
    g_state.before[place] = g_state.before[place - 1];
    g_state.before[place - 1] = held;
    testsgone_report report = testsgone_look(&g_state.change, g_state.findings, g_state.room);
    require(report.rc == TESTSGONE_BEFORE_NOT_SORTED && report.place == place);
    require(report.gone == 0 && report.refused == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    read_input(data, size);
    build_change();
    check_look();
    check_swapped();
    return 0;
}
