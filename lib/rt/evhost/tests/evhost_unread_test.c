#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/unread.h"

enum {
    FILE_CAP = 1024 * 1024,
    FIRST_NOTES = 900,
    SECOND_NOTES = 150,
    THIRD_NOTES = 11,
    TORN_BYTES = 24,
    LONG_BYTES = KIT_GROUP_BYTES + 4096
};

typedef struct wanted_row {
    const char *name;
    uint16_t system;
    uint16_t kind;
    uint64_t count;
} wanted_row;

static evhost_config config;
static evhost_report report;
static unsigned char g_before[FILE_CAP];
static unsigned char g_after[FILE_CAP];
static unsigned char g_garbage[LONG_BYTES];
static uint64_t g_size;
static uint64_t g_steps;

static uint32_t next_share(uint32_t *left) {
    uint32_t share = *left > UNREAD_MOST ? UNREAD_MOST : *left;
    *left -= share;
    return share;
}

static evhost_rc start_newer(const ev_application *application) {
    evhost_rc result = kit_open_app(application);
    evhost_close(&kit_host);
    return result;
}

static void begin(void) {
    evhost_kit_reset();
    memset(evhost_unread_wanted, 0, sizeof evhost_unread_wanted);
}

static void newer_notes(ctest_t *test, uint32_t first, uint32_t second, uint32_t third) {
    begin();
    while (first + second + third > 0) {
        evhost_unread_wanted[0] = next_share(&first);
        evhost_unread_wanted[1] = next_share(&second);
        evhost_unread_wanted[2] = next_share(&third);
        CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
    }
}

static void newer_kinds(ctest_t *test, uint32_t kinds) {
    begin();
    for (uint32_t index = 0; index < kinds; index++) evhost_unread_wanted[index] = 1;
    CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
}

static evhost_rc open_older(evhost_skip_rule rule, const evhost_skip_kind *listed, uint16_t count) {
    config = evhost_kit_config(&pair_application);
    config.skip_rule = rule;
    config.skip_kinds = listed;
    config.skip_kind_count = count;
    memset(&report, 0xFF, sizeof report);
    return evhost_kit_open(&config, &report);
}

static void check_row(ctest_t *test, uint16_t index, const wanted_row *wanted) {
    const evhost_skipped *row = &report.skipped_kinds[index];
    CHECK_EQ_I64(test, strcmp(row->system_name, wanted->name), 0);
    CHECK_EQ_U64(test, row->system, wanted->system);
    CHECK_EQ_U64(test, row->kind, wanted->kind);
    CHECK_EQ_U64(test, row->count, wanted->count);
}

static void check_rows(ctest_t *test, const wanted_row *rows, uint16_t count) {
    CHECK_EQ_U64(test, report.skipped_kind_count, count);
    CHECK(test, !report.more_skipped_kinds);
    for (uint16_t index = 0; index < count && index < report.skipped_kind_count; index++) {
        check_row(test, index, &rows[index]);
    }
}

static bool append_garbage(size_t bytes) {
    ports_kfs_t files = simfs_port(&kit_fs);
    memset(g_garbage, 0x5A, sizeof g_garbage);
    return files.ops->append_sync(files.ctx, core_str_from_cstr("events"), g_garbage, bytes) == PORTS_KFS_OK;
}

static bool side_file_exists(void) {
    ports_kfs_t files = simfs_port(&kit_fs);
    size_t size = 0;
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.cut"), NULL, 0, &size) != PORTS_KFS_E_NOT_FOUND;
}

static void remember_file(ctest_t *test) {
    CHECK(test, kit_read_file(g_before, sizeof g_before, &g_size));
    g_steps = simfs_steps(&kit_fs);
}

static void check_untouched(ctest_t *test) {
    uint64_t size = 0;
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), g_steps);
    CHECK(test, kit_read_file(g_after, sizeof g_after, &size));
    CHECK_EQ_U64(test, size, g_size);
    CHECK_EQ_I64(test, memcmp(g_before, g_after, (size_t)g_size), 0);
    CHECK(test, !side_file_exists());
    CHECK(test, !kit_lock_held());
    CHECK(test, !evhost_is_open(&kit_host));
}

static const wanted_row three_rows[] = {
    {"front", FRONT, UNREAD_NOTE, FIRST_NOTES},
    {"front", FRONT, UNREAD_NOTE + 1, SECOND_NOTES},
    {"front", FRONT, UNREAD_NOTE + 2, THIRD_NOTES},
};

static void t_skipped_kinds_are_named(ctest_t *test) {
    newer_notes(test, FIRST_NOTES, SECOND_NOTES, THIRD_NOTES);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, 1061);
    check_rows(test, three_rows, 3);
}

static void t_rows_stand_in_the_order_first_seen(ctest_t *test) {
    static const wanted_row rows[] = {{"front", FRONT, UNREAD_NOTE + 7, 3}, {"front", FRONT, UNREAD_NOTE + 2, 1}};
    begin();
    evhost_unread_wanted[7] = 1;
    CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
    evhost_unread_wanted[7] = 2;
    evhost_unread_wanted[2] = 1;
    CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    check_row(test, 0, &rows[0]);
    check_row(test, 1, &rows[1]);
    CHECK_EQ_U64(test, report.skipped_kind_count, 2);
}

static void t_a_system_the_build_lacks_is_named(ctest_t *test) {
    static const wanted_row rows[] = {{"annex", UNREAD_ANNEX, EV_KIND_STARTED, 1},
                                      {"annex", UNREAD_ANNEX, UNREAD_NOTE, 2},
                                      {"attic", UNREAD_ATTIC, EV_KIND_STARTED, 1},
                                      {"attic", UNREAD_ATTIC, UNREAD_NOTE, 2}};
    begin();
    evhost_unread_wanted[0] = 2;
    CHECK_EQ_I64(test, start_newer(evhost_unread_wider()), EVHOST_OK);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.future_systems, 2);
    check_rows(test, rows, 4);
}

static void t_sixteen_kinds_fit_and_one_more_sets_the_flag(ctest_t *test) {
    wanted_row last = {"front", FRONT, UNREAD_NOTE + EVHOST_MAX_SKIPPED_KINDS - 1, 1};
    newer_kinds(test, EVHOST_MAX_SKIPPED_KINDS);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped_kind_count, EVHOST_MAX_SKIPPED_KINDS);
    CHECK(test, !report.more_skipped_kinds);
    check_row(test, EVHOST_MAX_SKIPPED_KINDS - 1, &last);
    newer_kinds(test, EVHOST_MAX_SKIPPED_KINDS + 1);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, EVHOST_MAX_SKIPPED_KINDS + 1);
    CHECK_EQ_U64(test, report.skipped_kind_count, EVHOST_MAX_SKIPPED_KINDS);
    CHECK(test, report.more_skipped_kinds);
    check_row(test, EVHOST_MAX_SKIPPED_KINDS - 1, &last);
}

static void t_a_strict_open_refuses_and_changes_no_byte(ctest_t *test) {
    newer_notes(test, FIRST_NOTES, SECOND_NOTES, THIRD_NOTES);
    CHECK(test, append_garbage(TORN_BYTES));
    remember_file(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_UNREAD);
    CHECK_EQ_I64(test, report.result, EVHOST_UNREAD);
    CHECK_EQ_U64(test, report.skipped, 1061);
    check_rows(test, three_rows, 3);
    CHECK_EQ_U64(test, report.torn_bytes, TORN_BYTES);
    CHECK(test, !report.saved);
    check_untouched(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, TORN_BYTES);
    CHECK(test, report.saved);
    CHECK_EQ_U64(test, report.skipped, 1061);
}

static void t_a_refusal_counts_each_record_once(ctest_t *test) {
    uint32_t count;
    newer_notes(test, 2, 1, 0);
    count = kit_walk();
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_ALL, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.records, 2 + 3);
    evhost_close(&kit_host);
    newer_notes(test, 2, 1, 0);
    CHECK_EQ_U64(test, kit_walk(), count);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_UNREAD);
    CHECK_EQ_U64(test, report.records, 2 + 3);
    CHECK_EQ_U64(test, report.skipped, 3);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.seq, 2);
}

static void t_the_second_reading_folds_nothing(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, kit_open_app(evhost_unread_newer()), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(3, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    evhost_unread_wanted[0] = 1;
    CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_UNREAD);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
}

static void t_a_strict_open_of_a_file_it_can_read_is_ok(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, start_newer(evhost_unread_newer()), EVHOST_OK);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_OK);
    CHECK_EQ_U64(test, report.ahead_catalogs, 1);
    CHECK_EQ_U64(test, report.skipped_kind_count, 0);
    CHECK(test, kit_states_match());
}

static void t_a_listed_kind_opens_and_an_unlisted_one_refuses(ctest_t *test) {
    static const evhost_skip_kind listed[] = {{FRONT, UNREAD_NOTE}, {FRONT, UNREAD_NOTE + 1}};
    static const evhost_skip_kind elsewhere[] = {{BACK, UNREAD_NOTE}, {FRONT, UNREAD_NOTE + 1}};
    newer_notes(test, 3, 2, 0);
    remember_file(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, listed, 1), EVHOST_UNREAD);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.seq, 5);
    CHECK_EQ_U64(test, report.skipped_kind_count, 2);
    check_untouched(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, elsewhere, 2), EVHOST_UNREAD);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, NULL, 0), EVHOST_UNREAD);
    check_untouched(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, listed, 2), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, 5);
    CHECK(test, kit_states_match());
    CHECK_EQ_I64(test, evhost_kit_ask(4, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, kit_states_match());
}

static void t_an_unlisted_kind_past_the_rows_refuses(ctest_t *test) {
    static evhost_skip_kind listed[UNREAD_KINDS];
    uint16_t kind = UNREAD_NOTE;
    for (uint16_t index = 0; index < UNREAD_KINDS; index++) {
        listed[index] = (evhost_skip_kind){FRONT, kind};
        kind++;
    }
    newer_kinds(test, UNREAD_KINDS);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, listed, UNREAD_KINDS - 1), EVHOST_UNREAD);
    CHECK(test, report.more_skipped_kinds);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, listed, UNREAD_KINDS), EVHOST_OK);
}

static void t_damage_after_an_unread_record_is_told_first(ctest_t *test) {
    newer_notes(test, 1, 0, 0);
    CHECK_EQ_I64(test, kit_craft_event(BACK + 1, WORK_JOB, 9, 1), RAWFILE_OK);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_SEQUENCE);
    CHECK_EQ_U64(test, report.system, BACK);
    CHECK_EQ_U64(test, report.seq, 9);
    newer_notes(test, 1, 0, 0);
    CHECK(test, append_garbage(LONG_BYTES));
    remember_file(test);
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_NONE, NULL, 0), EVHOST_CORRUPT);
    CHECK_EQ_U64(test, report.system, EVHOST_NONE);
    CHECK_EQ_U64(test, report.seq, 0);
    CHECK_EQ_U64(test, report.offset, 0);
    CHECK_EQ_U64(test, report.skipped, 1);
    check_untouched(test);
}

static void t_a_rule_the_host_cannot_keep_is_refused(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, open_older(EVHOST_SKIP_LISTED, NULL, 1), EVHOST_ARG);
    CHECK(test, report.skipped_kinds == NULL && report.skipped_kind_count == 0);
    CHECK_EQ_I64(test, open_older((evhost_skip_rule)(EVHOST_SKIP_NONE + 1), NULL, 0), EVHOST_ARG);
    CHECK_EQ_U64(test, kit_file_size(), 0);
}

CTEST_SUITE("evhost_unread",
            {"skipped_kinds_are_named", t_skipped_kinds_are_named},
            {"rows_stand_in_the_order_first_seen", t_rows_stand_in_the_order_first_seen},
            {"a_system_the_build_lacks_is_named", t_a_system_the_build_lacks_is_named},
            {"sixteen_kinds_fit_and_one_more_sets_the_flag", t_sixteen_kinds_fit_and_one_more_sets_the_flag},
            {"a_strict_open_refuses_and_changes_no_byte", t_a_strict_open_refuses_and_changes_no_byte},
            {"a_refusal_counts_each_record_once", t_a_refusal_counts_each_record_once},
            {"the_second_reading_folds_nothing", t_the_second_reading_folds_nothing},
            {"a_strict_open_of_a_file_it_can_read_is_ok", t_a_strict_open_of_a_file_it_can_read_is_ok},
            {"a_listed_kind_opens_and_an_unlisted_one_refuses", t_a_listed_kind_opens_and_an_unlisted_one_refuses},
            {"an_unlisted_kind_past_the_rows_refuses", t_an_unlisted_kind_past_the_rows_refuses},
            {"damage_after_an_unread_record_is_told_first", t_damage_after_an_unread_record_is_told_first},
            {"a_rule_the_host_cannot_keep_is_refused", t_a_rule_the_host_cannot_keep_is_refused})
