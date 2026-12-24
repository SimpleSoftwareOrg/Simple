#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { TRIES = 32, TRY_BYTES = 96, REPORT_BYTES = 64, FULL_BYTES = REPORT_BYTES + TRIES * TRY_BYTES, LAST_TRY = FULL_BYTES - TRY_BYTES };

typedef struct size_case {
    const ev_entry *entry;
    const void *fixed;
} size_case;

typedef struct bad_case {
    const ev_entry *entry;
    size_t place;
    size_t width;
    uint64_t value;
    evcat_validity want;
} bad_case;

static unsigned char payload[FULL_BYTES + 1];

static const nodework_seen least_seen = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .phase = 1};
static const nodework_report least_report = {.node = 0};
static const nodework_want least_want = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .verb = 1};
static const nodework_refused least_refused = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .reason = 1};
static const nodework_beat least_beat = {.node = 0};
static const nodework_job_wanted least_job_wanted = {.wall_limit_ms = 1, .work_class = 1};
static const nodework_node_changed least_node_changed = {.health = 1};
static const nodework_look least_look = {.reserved = {0}};
static const nodework_placed least_placed = {.job = 1, .cluster = 1, .epoch = 1};
static const nodework_ended least_ended = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .job = 1, .cause = 1};
static const nodework_not_started least_not_started = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .job = 1, .reason = 1};
static const nodework_job_dropped least_job_dropped = {.job = 1, .reason = 1};

static const size_case least[] = {
    {&nodework_report_entry, &least_report},
    {&nodework_want_entry, &least_want},
    {&nodework_refused_entry, &least_refused},
    {&nodework_beat_entry, &least_beat},
    {&nodework_job_wanted_entry, &least_job_wanted},
    {&nodework_node_changed_entry, &least_node_changed},
    {&nodework_look_entry, &least_look},
    {&nodework_placed_entry, &least_placed},
    {&nodework_ended_entry, &least_ended},
    {&nodework_not_started_entry, &least_not_started},
    {&nodework_job_dropped_entry, &least_job_dropped},
};

static const nodework_seen most_seen = {
    .key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX},
    .code = INT32_MIN, .cpu_ms = UINT32_MAX, .peak_kib = UINT32_MAX, .phase = 3, .cause = 7,
};
static const nodework_report most_report = {
    .boot = UINT64_MAX, .starts = UINT64_MAX, .number = UINT64_MAX,
    .size = {.memory_bytes = 9007199254740991, .disk_bytes = 9007199254740991, .network_bytes = 9007199254740991,
             .cpu_milli = 4194303, .disk_operations = 4194303},
    .node = 23, .no_new_work = 1, .count = TRIES,
};
static const nodework_want most_want = {
    .key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX}, .job = UINT64_MAX,
    .demand = {.memory_bytes = 9007199254740991, .disk_bytes = 9007199254740991, .network_bytes = 9007199254740991,
               .cpu_milli = 4194303, .disk_operations = 4194303},
    .wall_limit_ms = 604800000, .node = 23, .verb = 3,
};
static const nodework_refused most_refused = {.key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX},
                                              .node = 23, .reason = 4};
static const nodework_beat most_beat = {
    .boot = UINT64_MAX, .starts = UINT64_MAX, .own_ms = UINT64_MAX, .heard_ms = UINT64_MAX,
    .heard_starts = UINT64_MAX, .node = 23,
};
static const nodework_job_wanted most_job_wanted = {
    .kind = UINT64_MAX, .forecast = UINT64_MAX,
    .demand = {.memory_bytes = 9007199254740991, .disk_bytes = 9007199254740991, .network_bytes = 9007199254740991,
               .cpu_milli = 4194303, .disk_operations = 4194303},
    .wall_limit_ms = 604800000, .run_ms = UINT32_MAX, .processor_ms = UINT32_MAX, .work_class = 2,
};
static const nodework_node_changed most_node_changed = {.node = 23, .health = 3};
static const nodework_look most_look = {.reserved = {0}};
static const nodework_placed most_placed = {.job = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX, .node = 23};
static const nodework_ended most_ended = {
    .key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX}, .job = INT64_MAX, .code = INT32_MIN, .cpu_ms = UINT32_MAX, .peak_kib = UINT32_MAX,
    .cause = 7, .is_result = 1,
};
static const nodework_not_started most_not_started = {.key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX}, .job = INT64_MAX, .reason = 4};
static const nodework_job_dropped most_job_dropped = {.job = INT64_MAX, .reason = 2};

static const size_case most[] = {
    {&nodework_report_entry, &most_report},
    {&nodework_want_entry, &most_want},
    {&nodework_refused_entry, &most_refused},
    {&nodework_beat_entry, &most_beat},
    {&nodework_job_wanted_entry, &most_job_wanted},
    {&nodework_node_changed_entry, &most_node_changed},
    {&nodework_look_entry, &most_look},
    {&nodework_placed_entry, &most_placed},
    {&nodework_ended_entry, &most_ended},
    {&nodework_not_started_entry, &most_not_started},
    {&nodework_job_dropped_entry, &most_job_dropped},
};

static const bad_case bad_cases[] = {
    {&nodework_report_entry, offsetof(nodework_report, size.memory_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, size.disk_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, size.network_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, size.cpu_milli), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, size.disk_operations), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, no_new_work), 1, 2, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, offsetof(nodework_report, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_report_entry, offsetof(nodework_report, reserved) + 3, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, key.seq), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, key.seq), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, key.cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, key.epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, phase), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, phase), 1, 4, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, cause), 1, 8, EVCAT_OUT_OF_RANGE},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_report_entry, LAST_TRY + offsetof(nodework_seen, reserved) + 1, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_want_entry, offsetof(nodework_want, key.seq), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, key.seq), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, key.cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, key.epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, demand.memory_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, demand.disk_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, demand.network_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, demand.cpu_milli), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, demand.disk_operations), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, wall_limit_ms), 4, 604800001, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, verb), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, verb), 1, 4, EVCAT_OUT_OF_RANGE},
    {&nodework_want_entry, offsetof(nodework_want, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_want_entry, offsetof(nodework_want, reserved), 1, 128, EVCAT_NOT_ZERO},
    {&nodework_refused_entry, offsetof(nodework_refused, key.seq), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, key.seq), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, key.cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, key.epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, reason), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, reason), 1, 5, EVCAT_OUT_OF_RANGE},
    {&nodework_refused_entry, offsetof(nodework_refused, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_refused_entry, offsetof(nodework_refused, reserved) + 4, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_beat_entry, offsetof(nodework_beat, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_beat_entry, offsetof(nodework_beat, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_beat_entry, offsetof(nodework_beat, reserved) + 5, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, demand.memory_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, demand.disk_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, demand.network_bytes), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, demand.cpu_milli), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, demand.disk_operations), 4, 4194304, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, wall_limit_ms), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, wall_limit_ms), 4, 604800001, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, work_class), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, work_class), 1, 3, EVCAT_OUT_OF_RANGE},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_job_wanted_entry, offsetof(nodework_job_wanted, reserved) + 2, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_node_changed_entry, offsetof(nodework_node_changed, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_node_changed_entry, offsetof(nodework_node_changed, health), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_node_changed_entry, offsetof(nodework_node_changed, health), 1, 4, EVCAT_OUT_OF_RANGE},
    {&nodework_node_changed_entry, offsetof(nodework_node_changed, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_node_changed_entry, offsetof(nodework_node_changed, reserved) + 4, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_look_entry, offsetof(nodework_look, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_look_entry, offsetof(nodework_look, reserved) + 7, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_placed_entry, offsetof(nodework_placed, job), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_placed_entry, offsetof(nodework_placed, job), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_placed_entry, offsetof(nodework_placed, cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_placed_entry, offsetof(nodework_placed, epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_placed_entry, offsetof(nodework_placed, node), 2, 24, EVCAT_OUT_OF_RANGE},
    {&nodework_placed_entry, offsetof(nodework_placed, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_placed_entry, offsetof(nodework_placed, reserved) + 5, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_ended_entry, offsetof(nodework_ended, key.seq), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, key.seq), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, key.cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, key.epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, job), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, job), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, cause), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, cause), 1, 8, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, is_result), 1, 2, EVCAT_OUT_OF_RANGE},
    {&nodework_ended_entry, offsetof(nodework_ended, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_ended_entry, offsetof(nodework_ended, reserved) + 1, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_not_started_entry, offsetof(nodework_not_started, key.seq), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, key.seq), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, key.cluster), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, key.epoch), 4, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, job), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, job), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, reason), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, reason), 1, 5, EVCAT_OUT_OF_RANGE},
    {&nodework_not_started_entry, offsetof(nodework_not_started, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_not_started_entry, offsetof(nodework_not_started, reserved) + 6, 1, 128, EVCAT_NOT_ZERO},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, job), 8, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, job), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, reason), 1, 0, EVCAT_OUT_OF_RANGE},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, reason), 1, 3, EVCAT_OUT_OF_RANGE},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&nodework_job_dropped_entry, offsetof(nodework_job_dropped, reserved) + 6, 1, 128, EVCAT_NOT_ZERO},
};

static uint32_t build_least(const size_case *smallest) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, smallest->fixed, smallest->entry->fixed_bytes);
    return smallest->entry->fixed_bytes;
}

static uint32_t build_most(const size_case *largest) {
    uint32_t length = largest->entry->fixed_bytes;
    memset(payload, 0, sizeof payload);
    memcpy(payload, largest->fixed, length);
    while (largest->entry == &nodework_report_entry && length < FULL_BYTES) {
        memcpy(payload + length, &most_seen, sizeof most_seen);
        length += TRY_BYTES;
    }
    return length;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static const size_case *most_of(const ev_entry *entry) {
    size_t index = 0;
    while (most[index].entry != entry) {
        index++;
    }
    return &most[index];
}

static void t_the_smallest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < sizeof least / sizeof least[0]; index++) {
        uint32_t length = build_least(&least[index]);
        CHECK_EQ_I64(test, verdict(least[index].entry, length), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(least[index].entry, length - 1u), EVCAT_SHORT);
    }
}

static void t_the_largest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < sizeof most / sizeof most[0]; index++) {
        uint32_t length = build_most(&most[index]);
        CHECK_EQ_U64(test, length, evcat_payload_max(most[index].entry));
        CHECK_EQ_I64(test, verdict(most[index].entry, length), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(most[index].entry, length + 1u), EVCAT_LONG);
    }
}

static void t_a_report_of_one_smallest_try_is_valid(ctest_t *test) {
    uint32_t length = build_least(&least[0]);
    payload[offsetof(nodework_report, count)] = 1;
    memcpy(payload + length, &least_seen, sizeof least_seen);
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length + TRY_BYTES), EVCAT_VALID);
}

static void t_a_set_reserved_byte_and_a_value_out_of_range_are_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof bad_cases / sizeof bad_cases[0]; index++) {
        const bad_case *bad = &bad_cases[index];
        uint32_t length = build_most(most_of(bad->entry));
        for (size_t place = 0; place < bad->width; place++) {
            payload[bad->place + place] = (unsigned char)(bad->value >> 8u * place & UINT8_MAX);
        }
        CHECK_EQ_I64(test, verdict(bad->entry, length), bad->want);
    }
}

static void t_a_wrong_number_of_tries_is_refused(ctest_t *test) {
    const size_t place = offsetof(nodework_report, count);
    uint32_t length = build_most(&most[0]);
    payload[place] = TRIES - 1;
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length), EVCAT_TAIL_MISMATCH);
    payload[place] = TRIES + 1;
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_values(&nodework_report_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[place] = TRIES;
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length - 1u), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length - TRY_BYTES), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&nodework_report_entry, length + 1u), EVCAT_LONG);
}

CTEST_SUITE("nodework_payload",
            {"the_smallest_record_of_each_entry_is_valid", t_the_smallest_record_of_each_entry_is_valid},
            {"the_largest_record_of_each_entry_is_valid", t_the_largest_record_of_each_entry_is_valid},
            {"a_report_of_one_smallest_try_is_valid", t_a_report_of_one_smallest_try_is_valid},
            {"a_set_reserved_byte_and_a_value_out_of_range_are_refused", t_a_set_reserved_byte_and_a_value_out_of_range_are_refused},
            {"a_wrong_number_of_tries_is_refused", t_a_wrong_number_of_tries_is_refused})
