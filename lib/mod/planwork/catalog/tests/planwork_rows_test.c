#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/planwork/catalog/planwork_catalog.h"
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

typedef struct day_load {
    const ev_entry *entry;
    uint64_t records;
} day_load;

static const row_expect work_asked_rows[] = {
    {"own", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"after", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"kind", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"inputs", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"input_bytes", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"item.seq", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 48, 1, false, 0, 0},
    {"item.epoch", EV_U32, EV_PLAIN, 52, 1, false, 0, 0},
    {"spec_digest", EV_U8, EV_PLAIN, 56, 32, false, 0, 0},
    {"lines", EV_U32, EV_PLAIN, 88, 1, false, 0, 0},
    {"wall_limit_ms", EV_U32, EV_PLAIN, 92, 1, true, 1, 604800000},
    {"place", EV_U32, EV_PLAIN, 96, 1, false, 0, 0},
    {"marks", EV_U32, EV_PLAIN, 100, 1, false, 0, 0},
    {"job_class", EV_U32, EV_PLAIN, 104, 1, false, 0, 0},
    {"asker", EV_U16, EV_PLAIN, 108, 1, true, 1, 65534},
    {"work_class", EV_U8, EV_PLAIN, 110, 1, true, 1, 2},
    {"level", EV_U8, EV_PLAIN, 111, 1, true, 1, 4},
    {"form", EV_U8, EV_PLAIN, 112, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 113, 7, false, 0, 0},
};

static const row_expect work_answered_rows[] = {
    {"own", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"asked", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"job", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"last_try.seq", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"last_try.cluster", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"last_try.epoch", EV_U32, EV_PLAIN, 36, 1, false, 0, 0},
    {"result_digest", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"code", EV_I32, EV_PLAIN, 72, 1, false, 0, 0},
    {"asker", EV_U16, EV_PLAIN, 76, 1, true, 1, 65534},
    {"outcome", EV_U8, EV_PLAIN, 78, 1, true, 1, 5},
    {"reason", EV_U8, EV_PLAIN, 79, 1, true, 0, 5},
    {"cause", EV_U8, EV_PLAIN, 80, 1, true, 0, 7},
    {"stops", EV_U8, EV_PLAIN, 81, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 82, 6, false, 0, 0},
};

static const row_expect work_withdrawn_rows[] = {
    {"own", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"asker", EV_U16, EV_PLAIN, 8, 1, true, 1, 65534},
    {"reserved", EV_U8, EV_RESERVED, 10, 6, false, 0, 0},
};

static const row_expect job_shared_rows[] = {
    {"own", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 16, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 20, 1, true, 1, UINT32_MAX},
    {"asker", EV_U16, EV_PLAIN, 24, 1, true, 1, 65534},
    {"reserved", EV_U8, EV_RESERVED, 26, 6, false, 0, 0},
};

static const row_expect limits_set_rows[] = {
    {"ceiling_memory_bytes", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"reserve_memory_bytes", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"reserve_disk_bytes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"reserve_cpu_milli", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"idle_cpu_milli", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"node", EV_U16, EV_PLAIN, 36, 1, false, 0, 0},
    {"heavy_writers", EV_U8, EV_PLAIN, 38, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 39, 9, false, 0, 0},
};

static const row_expect capacity_judged_rows[] = {
    {"booked_milli", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"mean_wait_ms", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"hours_left", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"waiting_jobs", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
    {"node", EV_U16, EV_PLAIN, 16, 1, false, 0, 0},
    {"dimension", EV_U8, EV_PLAIN, 18, 1, true, 1, 5},
    {"verdict", EV_U8, EV_PLAIN, 19, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 20, 4, false, 0, 0},
};

static const row_expect work_used_rows[] = {
    {"job", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"item.epoch", EV_U32, EV_PLAIN, 20, 1, false, 0, 0},
    {"processor_ms", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"written_bytes", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"memory_mib_s", EV_U64, EV_PLAIN, 40, 1, false, 0, 0},
    {"parts", EV_U16, EV_PLAIN, 48, 1, true, 1, UINT16_MAX},
    {"at_least", EV_U8, EV_PLAIN, 50, 1, true, 0, 7},
    {"reserved", EV_U8, EV_RESERVED, 51, 5, false, 0, 0},
};

static const row_expect work_waits_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"account_free_at_s", EV_I64, EV_PLAIN, 16, 1, true, -1, INT64_MAX},
    {"runs_left", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"job_class", EV_U32, EV_PLAIN, 28, 1, false, 0, 0},
    {"place", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"level", EV_U8, EV_PLAIN, 36, 1, true, 1, 4},
    {"held_by", EV_U8, EV_PLAIN, 37, 1, true, 0, 3},
    {"open", EV_U8, EV_PLAIN, 38, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 39, 1, false, 0, 0},
};

static const row_expect day_row_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"start_minute", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"end_minute", EV_U32, EV_PLAIN, 20, 1, false, 0, 0},
    {"runs_left", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"held_by", EV_U8, EV_PLAIN, 28, 1, true, 0, 4},
    {"reserved", EV_U8, EV_RESERVED, 29, 3, false, 0, 0},
};

static const row_expect day_planned_rows[] = {
    {"day", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"count", EV_U8, EV_TAIL_COUNT, 4, 1, true, 0, 10},
    {"reserved", EV_U8, EV_RESERVED, 5, 11, false, 0, 0},
};

static const row_expect piece_opened_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"lines", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"days", EV_U16, EV_PLAIN, 20, 1, true, 1, 366},
    {"name_bytes", EV_U16, EV_TAIL_PART, 22, 1, true, 1, 120},
    {"person", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 28, 4, false, 0, 0},
};

static const row_expect piece_used_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"job", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
};

static const row_expect piece_judged_rows[] = {
    {"item.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"item.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"verdict", EV_U8, EV_PLAIN, 16, 1, true, 1, 3},
    {"reason", EV_U8, EV_PLAIN, 17, 1, true, 1, 4},
    {"reserved", EV_U8, EV_RESERVED, 18, 6, false, 0, 0},
};

static const entry_expect entries[] = {
    {&planwork_work_asked_entry, "planwork.work_asked", work_asked_rows, sizeof work_asked_rows / sizeof work_asked_rows[0], 120},
    {&planwork_work_answered_entry, "planwork.work_answered", work_answered_rows, sizeof work_answered_rows / sizeof work_answered_rows[0], 88},
    {&planwork_work_withdrawn_entry, "planwork.work_withdrawn", work_withdrawn_rows, sizeof work_withdrawn_rows / sizeof work_withdrawn_rows[0], 16},
    {&planwork_job_shared_entry, "planwork.job_shared", job_shared_rows, sizeof job_shared_rows / sizeof job_shared_rows[0], 32},
    {&planwork_limits_set_entry, "planwork.limits_set", limits_set_rows, sizeof limits_set_rows / sizeof limits_set_rows[0], 48},
    {&planwork_capacity_judged_entry, "planwork.capacity_judged", capacity_judged_rows, sizeof capacity_judged_rows / sizeof capacity_judged_rows[0], 24},
    {&planwork_work_used_entry, "planwork.work_used", work_used_rows, sizeof work_used_rows / sizeof work_used_rows[0], 56},
    {&planwork_work_waits_entry, "planwork.work_waits", work_waits_rows, sizeof work_waits_rows / sizeof work_waits_rows[0], 40},
    {&planwork_day_planned_entry, "planwork.day_planned", day_planned_rows, sizeof day_planned_rows / sizeof day_planned_rows[0], 16},
    {&planwork_piece_opened_entry, "planwork.piece_opened", piece_opened_rows, sizeof piece_opened_rows / sizeof piece_opened_rows[0], 32},
    {&planwork_piece_used_entry, "planwork.piece_used", piece_used_rows, sizeof piece_used_rows / sizeof piece_used_rows[0], 24},
    {&planwork_piece_judged_entry, "planwork.piece_judged", piece_judged_rows, sizeof piece_judged_rows / sizeof piece_judged_rows[0], 24},
};

static const day_load busy_day[] = {
    {&planwork_work_asked_entry, 10000},
    {&planwork_work_answered_entry, 10000},
    {&planwork_work_withdrawn_entry, 1000},
    {&planwork_job_shared_entry, 5000},
    {&planwork_limits_set_entry, 100},
    {&planwork_capacity_judged_entry, 25 * 5 * 24},
    {&planwork_work_used_entry, 15000},
    {&planwork_work_waits_entry, 5000},
    {&planwork_day_planned_entry, 1},
    {&planwork_piece_opened_entry, 128},
    {&planwork_piece_used_entry, 128},
    {&planwork_piece_judged_entry, 256},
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

static ev_tail_form tail_of(const ev_entry *entry) {
    if (entry == &planwork_day_planned_entry) return EV_TAIL_RECORDS;
    return entry == &planwork_piece_opened_entry ? EV_TAIL_TEXT : EV_TAIL_NONE;
}

static void t_every_entry_is_external_and_two_have_a_tail(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, planwork_library.entry_count, sizeof entries / sizeof entries[0]);
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        const ev_entry *entry = entries[index].entry;
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK(test, planwork_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, tail_of(entry));
    }
}

static void t_a_day_has_at_most_ten_rows_of_32_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, planwork_day_planned_entry.tail_record_bytes, 32);
    CHECK_EQ_U64(test, planwork_day_planned_entry.tail_max_bytes, 320);
    CHECK_EQ_U64(test, planwork_day_planned_entry.tail_field_count, sizeof day_row_rows / sizeof day_row_rows[0]);
    expect_rows(test, planwork_day_planned_entry.tail_fields, day_row_rows, sizeof day_row_rows / sizeof day_row_rows[0]);
}

static void t_the_name_of_a_piece_has_at_most_120_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, planwork_piece_opened_entry.tail_max_bytes, 120);
    CHECK_EQ_U64(test, planwork_piece_opened_entry.tail_field_count, 0);
}

static void t_the_codes_of_a_request_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, PLANWORK_NOW * 1000 + PLANWORK_HIGH * 100 + PLANWORK_USUAL * 10 + PLANWORK_LATER, 1234);
    CHECK_EQ_U64(test, PLANWORK_STEP * 10 + PLANWORK_SESSION, 12);
    CHECK_EQ_U64(test, PLANWORK_ENDED * 10000 + PLANWORK_STOPPED * 1000 + PLANWORK_DROPPED * 100 + PLANWORK_REFUSED * 10 + PLANWORK_WITHDRAWN,
                 12345);
    CHECK_EQ_U64(test, PLANWORK_REASON_NONE, 0);
    CHECK_EQ_U64(test, PLANWORK_REASON_NEVER_FITS * 100 + PLANWORK_REASON_NO_SUCH_MARK * 10 + PLANWORK_REASON_TOO_MANY_WAITING, 123);
    CHECK_EQ_U64(test, PLANWORK_REASON_MEMORY * 10 + PLANWORK_REASON_SPACE, 45);
}

static void t_the_codes_of_the_plan_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, PLANWORK_NODE_ALL, UINT16_MAX);
    CHECK_EQ_I64(test, PLANWORK_FREE_AT_NOT_KNOWN, -1);
    CHECK_EQ_U64(test, PLANWORK_HOURS_NO_END, 4294967294);
    CHECK_EQ_U64(test, PLANWORK_MEMORY * 10000 + PLANWORK_SPACE * 1000 + PLANWORK_PROCESSOR * 100 + PLANWORK_DISK * 10 + PLANWORK_NETWORK, 12345);
    CHECK_EQ_U64(test, PLANWORK_ENOUGH * 100 + PLANWORK_SHORT * 10 + PLANWORK_FULL_SOON, 123);
    CHECK_EQ_U64(test, PLANWORK_AT_LEAST_PROCESSOR * 100 + PLANWORK_AT_LEAST_WRITTEN * 10 + PLANWORK_AT_LEAST_MEMORY, 124);
    CHECK_EQ_U64(test, PLANWORK_HELD_BY_NOTHING, 0);
    CHECK_EQ_U64(test, PLANWORK_HELD_BY_ACCOUNT * 1000 + PLANWORK_HELD_BY_PERSON * 100 + PLANWORK_HELD_BY_OTHER_WORK * 10 + PLANWORK_HELD_BY_MACHINE,
                 1234);
    CHECK_EQ_U64(test, PLANWORK_SOON * 100 + PLANWORK_STOP_AND_ASK * 10 + PLANWORK_MAY_NOT_START, 123);
    CHECK_EQ_U64(test, PLANWORK_NOT_USED * 1000 + PLANWORK_TOO_LARGE * 100 + PLANWORK_NO_SIZE * 10 + PLANWORK_TOO_MANY_OPEN, 1234);
}

static void t_keys_classes_and_causes_equal_those_of_nodework(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(planwork_key), sizeof(nodework_key));
    CHECK_EQ_U64(test, offsetof(planwork_key, seq), offsetof(nodework_key, seq));
    CHECK_EQ_U64(test, offsetof(planwork_key, cluster), offsetof(nodework_key, cluster));
    CHECK_EQ_U64(test, offsetof(planwork_key, epoch), offsetof(nodework_key, epoch));
    CHECK_EQ_U64(test, PLANWORK_PURE, NODEWORK_PURE);
    CHECK_EQ_U64(test, PLANWORK_EXCLUSIVE, NODEWORK_EXCLUSIVE);
    CHECK_EQ_U64(test, PLANWORK_CAUSE_LAST, NODEWORK_CAUSE_LOST);
    CHECK_EQ_U64(test, PLANWORK_WALL_MOST_MS, NODEWORK_WALL_MOST_MS);
    CHECK_EQ_U64(test, PLANWORK_DIGEST_BYTES, NODEWORK_DIGEST_BYTES);
}

static void t_a_day_of_10000_jobs_stays_below_8_megabytes(ctest_t *test) {
    uint64_t bytes = 0;
    CHECK_EQ_U64(test, sizeof busy_day / sizeof busy_day[0], planwork_library.entry_count);
    for (size_t index = 0; index < sizeof busy_day / sizeof busy_day[0]; index++) {
        CHECK(test, busy_day[index].entry == planwork_library.entries[index]);
        bytes += busy_day[index].records * (EV_RECORD_RECEIVED_OVERHEAD + evcat_payload_max(busy_day[index].entry));
    }
    CHECK_EQ_U64(test, bytes, 6577040);
    CHECK(test, bytes < 8000000);
}

CTEST_SUITE("planwork_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_two_have_a_tail", t_every_entry_is_external_and_two_have_a_tail},
            {"a_day_has_at_most_ten_rows_of_32_bytes", t_a_day_has_at_most_ten_rows_of_32_bytes},
            {"the_name_of_a_piece_has_at_most_120_bytes", t_the_name_of_a_piece_has_at_most_120_bytes},
            {"the_codes_of_a_request_are_fixed", t_the_codes_of_a_request_are_fixed},
            {"the_codes_of_the_plan_are_fixed", t_the_codes_of_the_plan_are_fixed},
            {"keys_classes_and_causes_equal_those_of_nodework", t_keys_classes_and_causes_equal_those_of_nodework},
            {"a_day_of_10000_jobs_stays_below_8_megabytes", t_a_day_of_10000_jobs_stays_below_8_megabytes})
