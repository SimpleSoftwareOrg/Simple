#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/attemptfile/attemptfile.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    size_t row_count;
    uint32_t fixed_bytes;
} entry_expect;

static const row_expect seen_rows[] = {
    {"key.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"key.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"code", EV_I32, EV_PLAIN, 16, 1, false, 0, 0},
    {"cpu_ms", EV_U32, EV_PLAIN, 20, 1, false, 0, 0},
    {"peak_kib", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"phase", EV_U8, EV_PLAIN, 28, 1, true, 1, 3},
    {"cause", EV_U8, EV_PLAIN, 29, 1, true, 0, 7},
    {"reserved", EV_U8, EV_RESERVED, 30, 2, false, 0, 0},
    {"spec_digest", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"result_digest", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
};

static const row_expect report_rows[] = {
    {"boot", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"starts", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"number", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"size.memory_bytes", EV_U64, EV_PLAIN, 24, 1, true, 0, 9007199254740991},
    {"size.disk_bytes", EV_U64, EV_PLAIN, 32, 1, true, 0, 9007199254740991},
    {"size.network_bytes", EV_U64, EV_PLAIN, 40, 1, true, 0, 9007199254740991},
    {"size.cpu_milli", EV_U32, EV_PLAIN, 48, 1, true, 0, 4194303},
    {"size.disk_operations", EV_U32, EV_PLAIN, 52, 1, true, 0, 4194303},
    {"node", EV_U16, EV_PLAIN, 56, 1, true, 0, 23},
    {"no_new_work", EV_U8, EV_PLAIN, 58, 1, true, 0, 1},
    {"count", EV_U8, EV_TAIL_COUNT, 59, 1, true, 0, 32},
    {"reserved", EV_U8, EV_RESERVED, 60, 4, false, 0, 0},
};

static const row_expect want_rows[] = {
    {"key.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"key.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"job", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"demand.memory_bytes", EV_U64, EV_PLAIN, 24, 1, true, 0, 9007199254740991},
    {"demand.disk_bytes", EV_U64, EV_PLAIN, 32, 1, true, 0, 9007199254740991},
    {"demand.network_bytes", EV_U64, EV_PLAIN, 40, 1, true, 0, 9007199254740991},
    {"demand.cpu_milli", EV_U32, EV_PLAIN, 48, 1, true, 0, 4194303},
    {"demand.disk_operations", EV_U32, EV_PLAIN, 52, 1, true, 0, 4194303},
    {"wall_limit_ms", EV_U32, EV_PLAIN, 56, 1, true, 0, 604800000},
    {"node", EV_U16, EV_PLAIN, 60, 1, true, 0, 23},
    {"verb", EV_U8, EV_PLAIN, 62, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 63, 1, false, 0, 0},
    {"spec_digest", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
};

static const row_expect refused_rows[] = {
    {"key.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"key.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"node", EV_U16, EV_PLAIN, 16, 1, true, 0, 23},
    {"reason", EV_U8, EV_PLAIN, 18, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 19, 5, false, 0, 0},
};

static const row_expect beat_rows[] = {
    {"boot", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"starts", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"own_ms", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"heard_ms", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"heard_starts", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"node", EV_U16, EV_PLAIN, 40, 1, true, 0, 23},
    {"reserved", EV_U8, EV_RESERVED, 42, 6, false, 0, 0},
};

static const row_expect job_wanted_rows[] = {
    {"kind", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"forecast", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"demand.memory_bytes", EV_U64, EV_PLAIN, 16, 1, true, 0, 9007199254740991},
    {"demand.disk_bytes", EV_U64, EV_PLAIN, 24, 1, true, 0, 9007199254740991},
    {"demand.network_bytes", EV_U64, EV_PLAIN, 32, 1, true, 0, 9007199254740991},
    {"demand.cpu_milli", EV_U32, EV_PLAIN, 40, 1, true, 0, 4194303},
    {"demand.disk_operations", EV_U32, EV_PLAIN, 44, 1, true, 0, 4194303},
    {"wall_limit_ms", EV_U32, EV_PLAIN, 48, 1, true, 1, 604800000},
    {"run_ms", EV_U32, EV_PLAIN, 52, 1, false, 0, 0},
    {"processor_ms", EV_U32, EV_PLAIN, 56, 1, false, 0, 0},
    {"work_class", EV_U8, EV_PLAIN, 60, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 61, 3, false, 0, 0},
    {"spec_digest", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
};

static const row_expect node_changed_rows[] = {
    {"node", EV_U16, EV_PLAIN, 0, 1, true, 0, 23},
    {"health", EV_U8, EV_PLAIN, 2, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 3, 5, false, 0, 0},
};

static const row_expect look_rows[] = {
    {"reserved", EV_U8, EV_RESERVED, 0, 8, false, 0, 0},
};

static const row_expect placed_rows[] = {
    {"job", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"node", EV_U16, EV_PLAIN, 16, 1, true, 0, 23},
    {"reserved", EV_U8, EV_RESERVED, 18, 6, false, 0, 0},
};

static const row_expect ended_rows[] = {
    {"key.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"key.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"job", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"code", EV_I32, EV_PLAIN, 24, 1, false, 0, 0},
    {"cpu_ms", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"peak_kib", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"cause", EV_U8, EV_PLAIN, 36, 1, true, 1, 7},
    {"is_result", EV_U8, EV_PLAIN, 37, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 38, 2, false, 0, 0},
    {"result_digest", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
};

static const row_expect not_started_rows[] = {
    {"key.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"key.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"key.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"job", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 24, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const row_expect job_dropped_rows[] = {
    {"job", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 8, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 9, 7, false, 0, 0},
};

static const entry_expect entries[] = {
    {&nodework_report_entry, "nodework.report", report_rows, sizeof report_rows / sizeof report_rows[0], 64},
    {&nodework_want_entry, "nodework.want", want_rows, sizeof want_rows / sizeof want_rows[0], 96},
    {&nodework_refused_entry, "nodework.refused", refused_rows, sizeof refused_rows / sizeof refused_rows[0], 24},
    {&nodework_beat_entry, "nodework.beat", beat_rows, sizeof beat_rows / sizeof beat_rows[0], 48},
    {&nodework_job_wanted_entry, "nodework.job_wanted", job_wanted_rows, sizeof job_wanted_rows / sizeof job_wanted_rows[0], 96},
    {&nodework_node_changed_entry, "nodework.node_changed", node_changed_rows, sizeof node_changed_rows / sizeof node_changed_rows[0], 8},
    {&nodework_look_entry, "nodework.look", look_rows, sizeof look_rows / sizeof look_rows[0], 8},
    {&nodework_placed_entry, "nodework.placed", placed_rows, sizeof placed_rows / sizeof placed_rows[0], 24},
    {&nodework_ended_entry, "nodework.ended", ended_rows, sizeof ended_rows / sizeof ended_rows[0], 72},
    {&nodework_not_started_entry, "nodework.not_started", not_started_rows, sizeof not_started_rows / sizeof not_started_rows[0], 32},
    {&nodework_job_dropped_entry, "nodework.job_dropped", job_dropped_rows, sizeof job_dropped_rows / sizeof job_dropped_rows[0], 16},
};

static void expect_rows(ctest_t *test, const ev_field *fields, const row_expect *want, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, fields[index].name, want[index].name);
        CHECK_EQ_I64(test, fields[index].scalar, want[index].scalar);
        CHECK_EQ_I64(test, fields[index].role, want[index].role);
        CHECK_EQ_U64(test, fields[index].offset, want[index].offset);
        CHECK_EQ_U64(test, fields[index].count, want[index].count);
        CHECK_EQ_I64(test, fields[index].bounded, want[index].bounded);
        CHECK_EQ_I64(test, fields[index].low, want[index].low);
        CHECK_EQ_I64(test, fields[index].high, want[index].high);
    }
}

static void t_the_rows_of_every_entry_equal_the_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        if (want->entry->field_count == want->row_count) {
            expect_rows(test, want->entry->fields, want->rows, want->row_count);
        }
    }
}

static void t_every_entry_is_external_and_only_the_report_has_a_tail(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, nodework_library.entry_count, sizeof entries / sizeof entries[0]);
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        const ev_entry *entry = entries[index].entry;
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK(test, nodework_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, index == 0u ? EV_TAIL_RECORDS : EV_TAIL_NONE);
    }
}

static void t_a_try_in_a_report_has_96_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, nodework_report_entry.tail_record_bytes, 96);
    CHECK_EQ_U64(test, nodework_report_entry.tail_field_count, sizeof seen_rows / sizeof seen_rows[0]);
    expect_rows(test, nodework_report_entry.tail_fields, seen_rows, sizeof seen_rows / sizeof seen_rows[0]);
}

static void t_a_full_report_is_below_4088_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&nodework_report_entry), 64 + 32 * 96);
    CHECK(test, evcat_payload_max(&nodework_report_entry) < 4088);
}

static void t_the_codes_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, NODEWORK_ACCEPTED * 100 + NODEWORK_RUNNING * 10 + NODEWORK_ENDED, 123);
    CHECK_EQ_U64(test, NODEWORK_RUN * 100 + NODEWORK_STOP * 10 + NODEWORK_FORGET, 123);
    CHECK_EQ_U64(test, NODEWORK_NO_ROOM * 1000 + NODEWORK_STOPPED * 100 + NODEWORK_CLOSED * 10 + NODEWORK_OTHER_WORK, 1234);
    CHECK_EQ_U64(test, NODEWORK_PURE * 10 + NODEWORK_EXCLUSIVE, 12);
    CHECK_EQ_U64(test, NODEWORK_HEALTHY * 100 + NODEWORK_SUSPECT * 10 + NODEWORK_AWAY, 123);
    CHECK_EQ_U64(test, NODEWORK_BOOK_FULL * 10 + NODEWORK_TOO_MANY_TRIES, 12);
}

static void t_the_causes_equal_those_of_the_end_file(ctest_t *test) {
    CHECK_EQ_U64(test, NODEWORK_CAUSE_NONE, ATTEMPTFILE_CAUSE_NONE);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_EXIT, ATTEMPTFILE_CAUSE_EXIT);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_WALL, ATTEMPTFILE_CAUSE_WALL);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_STOPPED, ATTEMPTFILE_CAUSE_STOPPED);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_MEMORY, ATTEMPTFILE_CAUSE_MEMORY);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_DISK, ATTEMPTFILE_CAUSE_DISK);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_REBOOT, ATTEMPTFILE_CAUSE_REBOOT);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_LOST, ATTEMPTFILE_CAUSE_LOST);
    CHECK_EQ_U64(test, NODEWORK_CAUSE_LOST, 7);
}

CTEST_SUITE("nodework_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_only_the_report_has_a_tail", t_every_entry_is_external_and_only_the_report_has_a_tail},
            {"a_try_in_a_report_has_96_bytes", t_a_try_in_a_report_has_96_bytes},
            {"a_full_report_is_below_4088_bytes", t_a_full_report_is_below_4088_bytes},
            {"the_codes_are_fixed", t_the_codes_are_fixed},
            {"the_causes_equal_those_of_the_end_file", t_the_causes_equal_those_of_the_end_file})
