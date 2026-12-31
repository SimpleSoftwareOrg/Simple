#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

enum { ACTS = 5, MANY_LINES = 30, LONG_TAIL = 600 };

static verbench bench;

static bool begin(void) {
    return verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK && verbench_put(&bench, 1) == VERSTORE_OK &&
           verbench_change(&bench, 0, VERBENCH_NONE) == VERSTORE_OK;
}

static verstore_rc act_on(verstore_act act, size_t current) {
    const verstore_note note = verbench_note(&bench, act, current);
    verstore_version version = {.role = VERSTORE_CURRENT};
    const verstore_table table = {core_str_from_cstr("text"), &version, 1};
    memcpy(version.digest, bench.digests[current], sizeof version.digest);
    return verstore_change(&bench.store, &note, &table);
}

static const char *last_line(void) {
    const char *text = verbench_journal(&bench);
    const char *line = text;
    for (const char *next = strchr(text, '\n'); next != NULL && next[1] != '\0'; next = strchr(line, '\n')) line = next + 1;
    return line;
}

static void t_every_change_has_its_line_in_the_journal(ctest_t *test) {
    static const char *const done[ACTS] = {" order done 7 ", " change done 7 ", " back done 7 ", " bar done 7 ", " freeze done 7 "};
    static const char *const refused[ACTS] = {" order refused 7 ", " change refused 7 ", " back refused 7 ", " bar refused 7 ",
                                              " freeze refused 7 "};
    static const char *const missing[ACTS] = {" order not_whole 7 ", " change not_whole 7 ", " back not_whole 7 ",
                                              " bar not_whole 7 ", " freeze not_whole 7 "};
    static const verstore_act acts[ACTS] = {VERSTORE_ORDER, VERSTORE_CHANGE, VERSTORE_BACK, VERSTORE_BAR, VERSTORE_FREEZE};
    CHECK(test, verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK);
    for (size_t index = 0; index < ACTS; index++) {
        const verstore_act act = acts[index];
        const verstore_note note = verbench_note(&bench, act, 1);
        CHECK_EQ_I64(test, act_on(act, 0), VERSTORE_OK);
        CHECK_EQ_I64(test, verstore_refuse(&bench.store, &note), VERSTORE_OK);
        CHECK_EQ_I64(test, act_on(act, 1), VERSTORE_NOT_WHOLE);
        CHECK(test, verbench_lines(&bench, done[index]) == 1u && verbench_lines(&bench, refused[index]) == 1u);
        CHECK(test, verbench_lines(&bench, missing[index]) == 1u && verbench_lines(&bench, "") == (index + 1u) * 3u);
    }
}

static void t_a_line_says_when_what_who_which_and_why(ctest_t *test) {
    CHECK(test, begin());
    CHECK_EQ_I64(test, act_on(VERSTORE_BACK, 1), VERSTORE_OK);
    CHECK(test, core_str_starts_with(core_str_from_cstr(last_line()), core_str_from_cstr("2 1002 back done 7 ")));
    CHECK_EQ_STR(test, last_line() + 19 + 2 * SHA256_BYTES, " asked for\n");
    CHECK(test, core_str_eq((core_str_t){last_line() + 19, 2 * SHA256_BYTES}, verbench_name(&bench, 1, bench.bytes)));
    CHECK_EQ_I64(test, act_on(VERSTORE_BACK, 2), VERSTORE_NOT_WHOLE);
    CHECK(test, core_str_starts_with(core_str_from_cstr(last_line()), core_str_from_cstr("2 1003 back not_whole 7 ")));
}

static void t_each_refusal_says_its_reason(ctest_t *test) {
    const verstore_note note = verbench_note(&bench, VERSTORE_CHANGE, VERBENCH_NONE);
    const verstore_version loose = {.role = VERSTORE_LOOSE};
    CHECK(test, begin());
    CHECK_EQ_I64(test, verstore_change(&bench.store, &note, &(verstore_table){{0}, NULL, 0}), VERSTORE_NO_CURRENT);
    CHECK_EQ_U64(test, verbench_lines(&bench, " change no_current 7 - asked for"), 1);
    CHECK_EQ_I64(test, verstore_change(&bench.store, &note, &(verstore_table){{0}, &loose, VERSTORE_VERSIONS + 1}), VERSTORE_TOO_LARGE);
    CHECK_EQ_U64(test, verbench_lines(&bench, " change too_large 7 - "), 1);
    CHECK(test, verbench_open(&bench));
    CHECK_EQ_I64(test, verstore_change(&bench.store, &note, &(verstore_table){{0}, &loose, 1}), VERSTORE_ARGUMENT);
    CHECK_EQ_U64(test, verbench_lines(&bench, " change argument 7 - "), 1);
}

static void t_a_failed_write_has_its_line(ctest_t *test) {
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 1), VERSTORE_FAILED);
    CHECK_EQ_U64(test, verbench_lines(&bench, " change failed 7 "), 1);
}

static void t_an_unknown_act_changes_nothing(ctest_t *test) {
    const verstore_note low = {.act = 0};
    const verstore_note high = {.act = VERSTORE_FREEZE + 1};
    uint64_t before;
    CHECK(test, begin());
    before = simfs_steps(&bench.disk);
    CHECK_EQ_I64(test, verstore_refuse(&bench.store, &low), VERSTORE_ARGUMENT);
    CHECK_EQ_I64(test, verstore_refuse(&bench.store, &high), VERSTORE_ARGUMENT);
    CHECK_EQ_I64(test, verstore_change(&bench.store, &high, &(verstore_table){{0}, NULL, 0}), VERSTORE_ARGUMENT);
    CHECK_EQ_U64(test, simfs_steps(&bench.disk), before);
}

static void t_a_reason_cannot_make_a_second_line(ctest_t *test) {
    verstore_note note = verbench_note(&bench, VERSTORE_BAR, VERBENCH_NONE);
    char reason[VERSTORE_REASON_BYTES + 1];
    note.reason = core_str_from_cstr("a\nb\x7f\x1f\xc3~ ");
    CHECK(test, begin() && verstore_refuse(&bench.store, &note) == VERSTORE_OK);
    CHECK_EQ_U64(test, verbench_lines(&bench, " bar refused 7 - a?b???~ "), 1);
    memset(reason, 'r', sizeof reason);
    note = (verstore_note){.time_ms = UINT64_MAX, .who = UINT64_MAX, .digest = bench.digests[0], .reason = {reason, sizeof reason}, .act = VERSTORE_FREEZE};
    CHECK_EQ_I64(test, verstore_refuse(&bench.store, &note), VERSTORE_OK);
    CHECK_EQ_U64(test, strspn(strchr(last_line(), 'r') + strlen("reeze refused 18446744073709551615 ") + 2 * SHA256_BYTES + 1, "r"), VERSTORE_REASON_BYTES);
    CHECK(test, strlen(last_line()) < VERSTORE_LINE_BYTES && last_line()[strlen(last_line()) - 1u] == '\n');
}

static bool tear_at(size_t torn) {
    if (!begin() || !verbench_fault(&bench, SIMFS_FAULT_TORN_APPEND, torn) || act_on(VERSTORE_CHANGE, 1) != VERSTORE_OK) return false;
    return verstore_line_waits(&bench.store) && verbench_lines(&bench, " change done ") == 1u;
}

static bool has_lines(const char *expected, size_t count) {
    if (verstore_line_waits(&bench.store) || verbench_lines(&bench, "") != count) return false;
    return core_str_starts_with(core_str_from_cstr(verbench_journal(&bench)), core_str_from_cstr(expected));
}

static bool refuse(void) {
    const verstore_note note = {.act = VERSTORE_BAR};
    return verstore_refuse(&bench.store, &note) == VERSTORE_OK;
}

static void t_a_torn_line_is_written_again_whole(ctest_t *test) {
    static char expected[2 * VERSTORE_LINE_BYTES];
    size_t line;
    CHECK(test, begin() && act_on(VERSTORE_CHANGE, 1) == VERSTORE_OK);
    line = strlen(last_line());
    memcpy(expected, bench.journal, strlen(bench.journal) + 1u);
    for (size_t torn = 0; torn < line; torn++) {
        CHECK(test, tear_at(torn) && verbench_again(&bench) && has_lines(expected, 2));
        CHECK(test, tear_at(torn) && refuse() && has_lines(expected, 3));
    }
}

static void t_nothing_changes_while_a_line_waits(ctest_t *test) {
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_TORN_APPEND, 3));
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 1), VERSTORE_OK);
    CHECK(test, bench.store.unsettled && verstore_line_waits(&bench.store));
    CHECK(test, verbench_fault(&bench, SIMFS_FAULT_FSYNC_IO, 2));
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 0), VERSTORE_FAILED);
    CHECK(test, verstore_line_waits(&bench.store) && verbench_current(&bench) == 1u);
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 0), VERSTORE_OK);
    CHECK(test, !bench.store.unsettled && !verstore_line_waits(&bench.store));
    CHECK_EQ_U64(test, verbench_lines(&bench, " change done "), 3);
}

static void t_a_lost_line_of_a_refusal_is_said(ctest_t *test) {
    const verstore_note note = {.act = VERSTORE_BAR};
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, verstore_refuse(&bench.store, &note), VERSTORE_FAILED);
    CHECK(test, verbench_fault(&bench, SIMFS_FAULT_TORN_APPEND, 5));
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 2), VERSTORE_FAILED);
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 2), VERSTORE_NOT_WHOLE);
    CHECK_EQ_U64(test, verbench_lines(&bench, ""), 2);
}

static void t_a_long_journal_is_read_at_its_end(ctest_t *test) {
    CHECK(test, begin());
    for (size_t index = 0; index < MANY_LINES; index++) CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, index % 2u), VERSTORE_OK);
    CHECK(test, verbench_again(&bench) && !verstore_line_waits(&bench.store));
    CHECK_EQ_U64(test, verbench_lines(&bench, " change done "), MANY_LINES + 1);
}

static void t_a_damaged_journal_stops_changes_and_no_start(ctest_t *test) {
    static const char *const bad[] = {"x 1 change done\n", "\n", "12\n", " 1\n"};
    static char tail[LONG_TAIL];
    for (size_t index = 0; index <= sizeof bad / sizeof bad[0]; index++) {
        const bool is_long = index == sizeof bad / sizeof bad[0];
        CHECK(test, begin());
        CHECK(test, verbench_write(&bench, "journal", is_long ? (core_str_t){tail, sizeof tail} : core_str_from_cstr(bad[index])));
        CHECK(test, verbench_again(&bench) && verbench_starts(&bench, 0) && verstore_line_waits(&bench.store));
        CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 1), VERSTORE_DAMAGED_JOURNAL);
        CHECK(test, verbench_starts(&bench, 0));
    }
}

static void t_a_last_line_that_is_too_long_is_damage(ctest_t *test) {
    static char text[LONG_TAIL];
    memset(text, ' ', sizeof text);
    for (size_t place = 0; place < sizeof text; place += 2u) text[place] = '1';
    text[3] = '\n';
    text[LONG_TAIL - 1] = '\n';
    CHECK(test, begin() && verbench_write(&bench, "journal", (core_str_t){text, sizeof text}) && verbench_again(&bench));
    CHECK_EQ_I64(test, act_on(VERSTORE_CHANGE, 1), VERSTORE_DAMAGED_JOURNAL);
}

CTEST_SUITE("verstore_journal", {"every_change_has_its_line_in_the_journal", t_every_change_has_its_line_in_the_journal},
            {"a_line_says_when_what_who_which_and_why", t_a_line_says_when_what_who_which_and_why},
            {"each_refusal_says_its_reason", t_each_refusal_says_its_reason},
            {"a_failed_write_has_its_line", t_a_failed_write_has_its_line},
            {"an_unknown_act_changes_nothing", t_an_unknown_act_changes_nothing},
            {"a_reason_cannot_make_a_second_line", t_a_reason_cannot_make_a_second_line},
            {"a_torn_line_is_written_again_whole", t_a_torn_line_is_written_again_whole},
            {"nothing_changes_while_a_line_waits", t_nothing_changes_while_a_line_waits},
            {"a_lost_line_of_a_refusal_is_said", t_a_lost_line_of_a_refusal_is_said},
            {"a_long_journal_is_read_at_its_end", t_a_long_journal_is_read_at_its_end},
            {"a_damaged_journal_stops_changes_and_no_start", t_a_damaged_journal_stops_changes_and_no_start},
            {"a_last_line_that_is_too_long_is_damage", t_a_last_line_that_is_too_long_is_damage})
