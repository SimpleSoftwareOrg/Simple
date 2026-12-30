#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "lib/mod/resilience/catalog/resilience_warnings.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

enum { WARNINGS = 22, LIST = 1, MACHINE = 2, SET = 4, ABOUT = 8, KEYS = 16 };

typedef struct warning_row {
    core_str_t number;
    core_str_t name;
    core_str_t key;
    core_str_t module;
    core_str_t begins;
    core_str_t ends;
    core_str_t since;
} warning_row;

static const char *const names[WARNINGS + 1] = {
    [RESILIENCE_WARNS_MACHINE_AWAY] = "machine_away",
    [RESILIENCE_WARNS_VOTE_MISSING] = "vote_missing",
    [RESILIENCE_WARNS_VOTE_FORGOTTEN] = "vote_forgotten",
    [RESILIENCE_WARNS_ONE_COPY] = "one_copy",
    [RESILIENCE_WARNS_NOBODY_WRITES] = "nobody_writes",
    [RESILIENCE_WARNS_COPY_DIFFERS] = "copy_differs",
    [RESILIENCE_WARNS_COPY_LATE] = "copy_late",
    [RESILIENCE_WARNS_RESTART_LATE] = "restart_late",
    [RESILIENCE_WARNS_NOT_BACK] = "not_back",
    [RESILIENCE_WARNS_OUTSIDE_LATE] = "outside_late",
    [RESILIENCE_WARNS_OUTSIDE_FAILED] = "outside_failed",
    [RESILIENCE_WARNS_RESTORE_LATE] = "restore_late",
    [RESILIENCE_WARNS_RESTORE_DIFFERS] = "restore_differs",
    [RESILIENCE_WARNS_SET_SMALLER] = "set_smaller",
    [RESILIENCE_WARNS_ONE_PLACE] = "one_place",
    [RESILIENCE_WARNS_FILES_LATE] = "files_late",
    [RESILIENCE_WARNS_DROP_WAITS] = "drop_waits",
    [RESILIENCE_WARNS_FILES_LEFT_OUT] = "files_left_out",
    [RESILIENCE_WARNS_FILE_MISSING] = "file_missing",
    [RESILIENCE_WARNS_WAY_LOST] = "way_lost",
    [RESILIENCE_WARNS_NO_ROOM] = "no_room",
    [RESILIENCE_WARNS_HISTORY_SHORT] = "history_short",
};

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static warning_row next_row(core_str_t *rest) {
    core_str_t line = resilience_kit_next(rest, "\n");
    warning_row row;
    row.number = resilience_kit_next(&line, "\t");
    row.name = resilience_kit_next(&line, "\t");
    row.key = resilience_kit_next(&line, "\t");
    row.module = resilience_kit_next(&line, "\t");
    row.begins = resilience_kit_next(&line, "\t");
    row.ends = resilience_kit_next(&line, "\t");
    row.since = line;
    return row;
}

static bool values_fit(const resilience_kit_field *field, core_str_t values) {
    while (values.len > 0) {
        uint64_t value = 0;
        if (!core_parse_u64(resilience_kit_next(&values, "/"), &value) || value < field->low || value > field->high) return false;
    }
    return true;
}

static bool event_fits(core_str_t event) {
    uint32_t entry = 0;
    core_str_t name = resilience_kit_next(&event, ".");
    if (!resilience_kit_entry(name, &entry)) return false;
    if (event.len == 0) return true;
    const resilience_kit_field *field = resilience_kit_find(entry, resilience_kit_next(&event, "="));
    return field != NULL && values_fit(field, event);
}

static uint32_t count_events(core_str_t events) {
    uint32_t count = 0;
    while (events.len > 0) {
        if (!event_fits(resilience_kit_next(&events, " "))) return 0;
        count++;
    }
    return count;
}

static bool is_time(core_str_t event) {
    core_str_t field = event;
    (void)resilience_kit_next(&field, ".");
    return field.len == 0 || (field.len > 3 && memcmp(field.ptr + field.len - 3, "_us", 3) == 0);
}

static bool since_fits(core_str_t since) {
    if (count_events(since) == 0) return false;
    while (since.len > 0) {
        if (!is_time(resilience_kit_next(&since, " "))) return false;
    }
    return true;
}

static bool is_module(core_str_t module) {
    return core_str_eq(module, word("sight")) || core_str_eq(module, word("restarts")) || core_str_eq(module, word("outside"));
}

static void t_every_warning_has_an_end(ctest_t *test) {
    core_str_t rest = {(const char *)resilience_warnings, resilience_warnings_len};
    uint32_t count = 0;
    while (rest.len > 0) {
        warning_row row = next_row(&rest);
        uint64_t number = 0;
        CHECK(test, core_parse_u64(row.number, &number));
        CHECK_EQ_U64(test, number, ++count);
        CHECK(test, count <= WARNINGS && core_str_eq(row.name, word(names[count <= WARNINGS ? count : 1])));
        CHECK(test, is_module(row.module));
        CHECK(test, count_events(row.begins) > 0);
        CHECK(test, count_events(row.ends) > 0);
        CHECK(test, since_fits(row.since));
    }
    CHECK_EQ_U64(test, count, WARNINGS);
}

static uint32_t key_of(core_str_t text) {
    uint32_t key = 0;
    while (text.len > 0) {
        core_str_t part = resilience_kit_next(&text, " ");
        if (core_str_eq(part, word("list"))) key |= LIST;
        if (core_str_eq(part, word("machine"))) key |= MACHINE;
        if (core_str_eq(part, word("set"))) key |= SET;
        if (core_str_eq(part, word("about"))) key |= ABOUT;
    }
    return key;
}

static bool wanted(uint8_t what, uint32_t row_key, uint32_t given) {
    if (what > WARNINGS) return true;
    if (what != RESILIENCE_WARNS_NO_ROOM) return given == row_key;
    return given != 0 && (given & ~row_key) == 0 && (given == LIST + MACHINE || (given & (given - 1)) == 0);
}

static void expect_key(ctest_t *test, uint8_t what, uint32_t row_key) {
    for (uint32_t given = 0; given < KEYS; given++) {
        resilience_warned warned = {.what = what};
        resilience_over over = {.what = what, .how = RESILIENCE_OVER_WELL_AGAIN};
        warned.list = (given & LIST) != 0 ? 7 : 0;
        warned.machine = (given & MACHINE) != 0 ? 3 : 0;
        warned.about = (given & ABOUT) != 0 ? 9 : 0;
        if ((given & SET) != 0) memcpy(warned.set, "keys", 4);
        over.list = warned.list;
        over.machine = warned.machine;
        over.about = warned.about;
        memcpy(over.set, warned.set, sizeof over.set);
        CHECK_EQ_I64(test, resilience_warned_sound(&warned), wanted(what, row_key, given));
        CHECK_EQ_I64(test, resilience_over_sound(&over), wanted(what, row_key, given));
    }
}

static void t_the_check_takes_the_key_of_the_row_and_no_other(ctest_t *test) {
    core_str_t rest = {(const char *)resilience_warnings, resilience_warnings_len};
    uint8_t what = 0;
    while (rest.len > 0 && what < WARNINGS) {
        warning_row row = next_row(&rest);
        CHECK(test, key_of(row.key) != 0);
        expect_key(test, ++what, key_of(row.key));
    }
    CHECK_EQ_U64(test, what, WARNINGS);
    expect_key(test, WARNINGS + 1, 0);
}

CTEST_SUITE("resilience_warnings",
            {"every_warning_has_an_end", t_every_warning_has_an_end},
            {"the_check_takes_the_key_of_the_row_and_no_other", t_the_check_takes_the_key_of_the_row_and_no_other})
