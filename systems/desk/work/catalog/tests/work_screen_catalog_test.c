#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { WORK_SCREEN_TEST_PAYLOAD_CAP = 40 + 129 * 48 };

static unsigned char work_screen_catalog_payload[WORK_SCREEN_TEST_PAYLOAD_CAP];
static work_screen_check work_screen_catalog_records[129];

static work_screen_check work_screen_catalog_record(uint16_t step_index, uint8_t kind) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = kind;
    record.width = 1;
    record.height = 1;
    return record;
}

static uint32_t work_screen_catalog_pack(uint16_t count, const work_screen_check *records) {
    work_screen_checks_loaded header;
    memset(&header, 0, sizeof header);
    header.record_count = count;
    memset(work_screen_catalog_payload, 0, sizeof work_screen_catalog_payload);
    memcpy(work_screen_catalog_payload, &header, sizeof header);
    memcpy(work_screen_catalog_payload + WORK_SCREEN_CHECKS_LOADED_BYTES, records,
           (size_t)count * sizeof *records);
    return WORK_SCREEN_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_SCREEN_CHECK_BYTES;
}

static evcat_validity work_screen_catalog_verdict(uint32_t length) {
    evcat_validity layout = evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length);
}

static void t_work_screen_entries_pin_kinds_sizes_and_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_FRAMECHECK_WANTED, 8273);
    CHECK_EQ_U64(test, WORK_FRAMECHECK_DONE, 8274);
    CHECK_EQ_U64(test, WORK_SCREEN_CHECKS_LOADED, 8275);
    CHECK_EQ_U64(test, WORK_ENTRIES, 103);
    CHECK_EQ_U64(test, sizeof(work_screen_check), 48);
    CHECK_EQ_U64(test, offsetof(work_screen_check, step_index), 0);
    CHECK_EQ_U64(test, offsetof(work_screen_check, kind), 2);
    CHECK_EQ_U64(test, offsetof(work_screen_check, tol_pct), 3);
    CHECK_EQ_U64(test, offsetof(work_screen_check, delta), 4);
    CHECK_EQ_U64(test, offsetof(work_screen_check, reserved), 5);
    CHECK_EQ_U64(test, offsetof(work_screen_check, left), 8);
    CHECK_EQ_U64(test, offsetof(work_screen_check, top), 10);
    CHECK_EQ_U64(test, offsetof(work_screen_check, width), 12);
    CHECK_EQ_U64(test, offsetof(work_screen_check, height), 14);
    CHECK_EQ_U64(test, offsetof(work_screen_check, ref_hash), 16);
    CHECK_EQ_U64(test, offsetof(work_screen_checks_loaded, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_screen_checks_loaded, record_count), 32);
    CHECK_EQ_U64(test, offsetof(work_screen_checks_loaded, reserved), 34);
}

static void t_work_screen_entries_pin_catalog_links(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, sizeof(work_screen_checks_loaded), 40);
    CHECK_EQ_U64(test, work_catalog.entry_count, 103);
    CHECK_EQ_U64(test, work_catalog.library_count, 5);
    CHECK_EQ_STR(test, work_catalog.entries[81]->name, "framecheck.wanted");
    CHECK_EQ_STR(test, work_catalog.entries[82]->name, "framecheck.done");
    CHECK_EQ_STR(test, work_catalog.entries[83]->name, "work.screen_checks_loaded");
    CHECK(test, work_catalog.entries[81] == &framecheck_wanted_entry);
    CHECK(test, work_catalog.entries[82] == &framecheck_done_entry);
    CHECK(test, work_catalog.entries[83] == &work_screen_checks_loaded_entry);
    CHECK(test, work_catalog.libraries[3] == &framecheck_library);
    CHECK_EQ_U64(test, work_catalog.entries[81]->fixed_bytes, 88);
    CHECK_EQ_U64(test, work_catalog.entries[82]->fixed_bytes, 48);
    CHECK_EQ_U64(test, work_catalog.entries[83]->fixed_bytes, 40);
    CHECK_EQ_U64(test, work_catalog.entries[83]->tail_max_bytes, 6144);
    CHECK_EQ_U64(test, work_catalog.entries[83]->tail_record_bytes, 48);
    CHECK_EQ_I64(test, work_catalog.entries[81]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[82]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[83]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, evcat_check(&work_catalog, &report), EVCAT_OK);
}

static void t_work_screen_value_check_accepts_edge_frames(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.width = 1280;
    record.height = 800;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_U64(test, length, 88);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_screen_checks_valid(work_screen_catalog_payload, length));
    record = work_screen_catalog_record(3, WORK_SCREEN_KIND_CROP);
    record.tol_pct = 100;
    record.delta = 255;
    record.left = 1000;
    record.top = 700;
    record.width = 280;
    record.height = 100;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_screen_checks_valid(work_screen_catalog_payload, length));
    record.left = 1279;
    record.top = 799;
    record.width = 1;
    record.height = 1;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_accepts_128_records(ctest_t *test) {
    uint32_t length;
    for (uint16_t step_index = 0; step_index < 64; step_index++) {
        uint32_t base = (uint32_t)step_index * 2u;
        work_screen_catalog_records[base] = work_screen_catalog_record(step_index, WORK_SCREEN_KIND_HASH);
        work_screen_catalog_records[base + 1u] = work_screen_catalog_record(step_index, WORK_SCREEN_KIND_CROP);
        work_screen_catalog_records[base + 1u].tol_pct = 100;
        work_screen_catalog_records[base + 1u].delta = 255;
        work_screen_catalog_records[base + 1u].left = 1279;
        work_screen_catalog_records[base + 1u].top = 799;
    }
    length = work_screen_catalog_pack(128, work_screen_catalog_records);
    CHECK_EQ_U64(test, length, 6184);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_layout_refuses_bad_lengths_and_count(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    length = work_screen_catalog_pack(0, &record);
    CHECK_EQ_U64(test, length, 40);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, 39), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, 6185), EVCAT_LONG);
    work_screen_catalog_payload[32] = 2;
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_TAIL_MISMATCH);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    length = work_screen_catalog_pack(129, work_screen_catalog_records);
    CHECK_EQ_U64(test, length, 6232);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length),
                 EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    CHECK(test, !work_screen_checks_valid(NULL, length));
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, 39));
}

static void t_work_screen_layout_refuses_nonzero_reserved(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    work_screen_catalog_payload[34] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    length = work_screen_catalog_pack(1, &record);
    work_screen_catalog_payload[45] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    length = work_screen_catalog_pack(1, &record);
    work_screen_catalog_payload[47] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_screen_checks_loaded_entry, work_screen_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_count_kind_and_tolerance(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.kind = 0;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.kind = 3;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.kind = WORK_SCREEN_KIND_HASH;
    record.tol_pct = 101;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.kind = WORK_SCREEN_KIND_CROP;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_hash_tolerance_and_delta(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(2, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.tol_pct = 1;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.tol_pct = 0;
    record.delta = 255;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.tol_pct = 100;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_disordered_records(ctest_t *test) {
    work_screen_check records[2];
    uint32_t length;
    records[0] = work_screen_catalog_record(5, WORK_SCREEN_KIND_HASH);
    records[1] = work_screen_catalog_record(5, WORK_SCREEN_KIND_HASH);
    length = work_screen_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    records[1] = work_screen_catalog_record(5, WORK_SCREEN_KIND_CROP);
    length = work_screen_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_screen_checks_valid(work_screen_catalog_payload, length));
    records[0] = work_screen_catalog_record(5, WORK_SCREEN_KIND_CROP);
    records[1] = work_screen_catalog_record(5, WORK_SCREEN_KIND_HASH);
    length = work_screen_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    records[0] = work_screen_catalog_record(6, WORK_SCREEN_KIND_HASH);
    records[1] = work_screen_catalog_record(5, WORK_SCREEN_KIND_CROP);
    length = work_screen_catalog_pack(2, records);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_empty_rectangles(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.width = 0;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.width = 1;
    record.height = 0;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_outside_rectangles(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.left = 1280;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.left = 0;
    record.top = 800;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.top = 0;
    record.width = 1281;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.width = 1;
    record.height = 801;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

static void t_work_screen_value_check_refuses_rectangles_past_frame_edge(ctest_t *test) {
    work_screen_check record = work_screen_catalog_record(0, WORK_SCREEN_KIND_HASH);
    uint32_t length;
    record.left = 1200;
    record.width = 81;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
    record.left = 0;
    record.width = 1280;
    record.top = 700;
    record.height = 101;
    length = work_screen_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_screen_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_screen_checks_valid(work_screen_catalog_payload, length));
}

CTEST_SUITE("work_screen_catalog",
            {"work_screen_entries_pin_kinds_sizes_and_offsets",
             t_work_screen_entries_pin_kinds_sizes_and_offsets},
            {"work_screen_entries_pin_catalog_links", t_work_screen_entries_pin_catalog_links},
            {"work_screen_value_check_accepts_edge_frames", t_work_screen_value_check_accepts_edge_frames},
            {"work_screen_value_check_accepts_128_records", t_work_screen_value_check_accepts_128_records},
            {"work_screen_layout_refuses_bad_lengths_and_count",
             t_work_screen_layout_refuses_bad_lengths_and_count},
            {"work_screen_layout_refuses_nonzero_reserved", t_work_screen_layout_refuses_nonzero_reserved},
            {"work_screen_value_check_refuses_count_kind_and_tolerance",
             t_work_screen_value_check_refuses_count_kind_and_tolerance},
            {"work_screen_value_check_refuses_hash_tolerance_and_delta",
             t_work_screen_value_check_refuses_hash_tolerance_and_delta},
            {"work_screen_value_check_refuses_disordered_records",
             t_work_screen_value_check_refuses_disordered_records},
            {"work_screen_value_check_refuses_empty_rectangles",
             t_work_screen_value_check_refuses_empty_rectangles},
            {"work_screen_value_check_refuses_outside_rectangles",
             t_work_screen_value_check_refuses_outside_rectangles},
            {"work_screen_value_check_refuses_rectangles_past_frame_edge",
             t_work_screen_value_check_refuses_rectangles_past_frame_edge})
