#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { WORK_CONTROL_TEST_PAYLOAD_CAP = 40 + 65 * 112 };

static unsigned char work_control_catalog_payload[WORK_CONTROL_TEST_PAYLOAD_CAP];
static work_control_check work_control_catalog_records[65];

static work_control_check work_control_catalog_crop(uint16_t step_index) {
    work_control_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.has_crop = 1;
    record.width = 1;
    record.height = 1;
    record.crop_hash[0] = 1;
    return record;
}

static work_control_check work_control_catalog_locate(uint16_t step_index) {
    work_control_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.fallback_qid = WORK_QID_LOCATE_CONTROL;
    record.label_len = 1;
    record.label[0] = 'A';
    record.width = 1;
    record.height = 1;
    return record;
}

static uint32_t work_control_catalog_pack(uint16_t count, const work_control_check *records) {
    work_control_checks_loaded header;
    memset(&header, 0, sizeof header);
    header.record_count = count;
    memset(work_control_catalog_payload, 0, sizeof work_control_catalog_payload);
    memcpy(work_control_catalog_payload, &header, sizeof header);
    memcpy(work_control_catalog_payload + WORK_CONTROL_CHECKS_LOADED_BYTES, records,
           (uint32_t)count * WORK_CONTROL_CHECK_BYTES);
    return WORK_CONTROL_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_CONTROL_CHECK_BYTES;
}

static evcat_validity work_control_catalog_verdict(uint32_t length) {
    evcat_validity layout = evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&work_control_checks_loaded_entry, work_control_catalog_payload, length);
}

static void t_work_control_entries_pin_kinds_sizes_and_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_CONTROL_CHECKS_LOADED, 8276);
    CHECK_EQ_U64(test, WORK_ENTRIES, 103);
    CHECK_EQ_U64(test, WORK_CONTROL_CHECK_BYTES, 112);
    CHECK_EQ_U64(test, WORK_CONTROL_CHECKS_LOADED_BYTES, 40);
    CHECK_EQ_U64(test, WORK_CONTROL_CHECKS_MAX, 64);
    CHECK_EQ_U64(test, WORK_CONTROL_CHECKS_TAIL_MAX, 7168);
    CHECK_EQ_U64(test, WORK_CONTROL_FRAME_WIDTH, 1280);
    CHECK_EQ_U64(test, WORK_CONTROL_FRAME_HEIGHT, 800);
    CHECK_EQ_U64(test, WORK_CONTROL_LABEL_BYTES, 64);
    CHECK_EQ_U64(test, WORK_CONTROL_FALLBACK_NONE, 0);
    CHECK_EQ_U64(test, sizeof(work_control_check), 112);
    CHECK_EQ_U64(test, offsetof(work_control_check, step_index), 0);
    CHECK_EQ_U64(test, offsetof(work_control_check, has_crop), 2);
    CHECK_EQ_U64(test, offsetof(work_control_check, tol_pct), 3);
    CHECK_EQ_U64(test, offsetof(work_control_check, delta), 4);
    CHECK_EQ_U64(test, offsetof(work_control_check, fallback_qid), 5);
    CHECK_EQ_U64(test, offsetof(work_control_check, label_len), 6);
    CHECK_EQ_U64(test, offsetof(work_control_check, reserved), 7);
    CHECK_EQ_U64(test, offsetof(work_control_check, left), 8);
    CHECK_EQ_U64(test, offsetof(work_control_check, top), 10);
    CHECK_EQ_U64(test, offsetof(work_control_check, width), 12);
    CHECK_EQ_U64(test, offsetof(work_control_check, height), 14);
    CHECK_EQ_U64(test, offsetof(work_control_check, crop_hash), 16);
    CHECK_EQ_U64(test, offsetof(work_control_check, label), 48);
    CHECK_EQ_U64(test, sizeof(work_control_checks_loaded), 40);
    CHECK_EQ_U64(test, offsetof(work_control_checks_loaded, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_control_checks_loaded, record_count), 32);
    CHECK_EQ_U64(test, offsetof(work_control_checks_loaded, reserved), 34);
}

static void t_work_control_entries_pin_catalog_links(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, work_catalog.entry_count, 103);
    CHECK_EQ_STR(test, work_catalog.entries[84]->name, "work.control_checks_loaded");
    CHECK(test, work_catalog.entries[84] == &work_control_checks_loaded_entry);
    CHECK_EQ_U64(test, work_catalog.entries[84]->fixed_bytes, 40);
    CHECK_EQ_U64(test, work_catalog.entries[84]->tail_max_bytes, 7168);
    CHECK_EQ_U64(test, work_catalog.entries[84]->tail_record_bytes, 112);
    CHECK_EQ_I64(test, work_catalog.entries[84]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, evcat_check(&work_catalog, &report), EVCAT_OK);
}

static void t_work_control_value_check_accepts_crop_edges(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(3);
    uint32_t length;
    record.tol_pct = 100;
    record.delta = 255;
    record.left = 1000;
    record.top = 700;
    record.width = 280;
    record.height = 100;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_U64(test, length, 152);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
    record.left = 1279;
    record.top = 799;
    record.width = 1;
    record.height = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
    record.fallback_qid = WORK_QID_LOCATE_CONTROL;
    record.label_len = 1;
    record.label[0] = '~';
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_accepts_label_edges(ctest_t *test) {
    work_control_check record = work_control_catalog_locate(2);
    uint32_t length;
    record.label[0] = ' ';
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_U64(test, length, 152);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
    record.label_len = 64;
    memset(record.label, 'x', sizeof record.label);
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_accepts_64_records(ctest_t *test) {
    uint32_t length;
    for (uint16_t step_index = 0u; step_index < 64u; step_index++) {
        if ((step_index & 1u) == 0u) {
            work_control_catalog_records[step_index] = work_control_catalog_crop(step_index);
        } else {
            work_control_catalog_records[step_index] = work_control_catalog_locate(step_index);
        }
    }
    length = work_control_catalog_pack(64, work_control_catalog_records);
    CHECK_EQ_U64(test, length, 7208);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_layout_refuses_bad_lengths_and_count(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    length = work_control_catalog_pack(0, &record);
    CHECK_EQ_U64(test, length, 40);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, 39), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, 7209), EVCAT_LONG);
    work_control_catalog_payload[32] = 2;
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_TAIL_MISMATCH);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    length = work_control_catalog_pack(65, work_control_catalog_records);
    CHECK_EQ_U64(test, length, 7320);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&work_control_checks_loaded_entry, work_control_catalog_payload, length),
                 EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    CHECK(test, !work_control_checks_valid(NULL, length));
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, 39));
}

static void t_work_control_layout_refuses_nonzero_reserved(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    work_control_catalog_payload[34] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    length = work_control_catalog_pack(1, &record);
    work_control_catalog_payload[39] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    length = work_control_catalog_pack(1, &record);
    work_control_catalog_payload[47] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_control_checks_loaded_entry, work_control_catalog_payload, length),
                 EVCAT_NOT_ZERO);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_tolerance_and_crop_fields(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    record.tol_pct = 101;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.has_crop = 2;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.tol_pct = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.delta = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.crop_hash[0] = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_fallback_choices(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    record.fallback_qid = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.fallback_qid = 2;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.fallback_qid = 3;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.fallback_qid = 5;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.has_crop = 0;
    record.crop_hash[0] = 0;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_label_lengths(ctest_t *test) {
    work_control_check record = work_control_catalog_locate(0);
    uint32_t length;
    record.label_len = 0;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.label_len = 65;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.label_len = 1;
    record.label[0] = 'A';
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_label_bytes(ctest_t *test) {
    work_control_check record = work_control_catalog_locate(0);
    uint32_t length;
    record.label[0] = 0x1F;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.label[0] = 0x7F;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.label[1] = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_locate(0);
    record.label_len = 64;
    memset(record.label, 'x', sizeof record.label);
    record.label[63] = 0x1F;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.label[0] = 1;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_empty_rectangles(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    record.width = 0;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.height = 0;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_outside_rectangles(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    record.left = 1280;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.top = 800;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.width = 1281;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.height = 801;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_OUT_OF_RANGE);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_rectangles_past_frame_edge(ctest_t *test) {
    work_control_check record = work_control_catalog_crop(0);
    uint32_t length;
    record.left = 1200;
    record.width = 81;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    record = work_control_catalog_crop(0);
    record.top = 700;
    record.height = 101;
    length = work_control_catalog_pack(1, &record);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

static void t_work_control_value_check_refuses_disordered_records(ctest_t *test) {
    work_control_check records[2];
    uint32_t length;
    records[0] = work_control_catalog_crop(5);
    records[1] = work_control_catalog_crop(5);
    length = work_control_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
    records[1] = work_control_catalog_crop(6);
    length = work_control_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, work_control_checks_valid(work_control_catalog_payload, length));
    records[0] = work_control_catalog_crop(6);
    records[1] = work_control_catalog_crop(5);
    length = work_control_catalog_pack(2, records);
    CHECK_EQ_I64(test, work_control_catalog_verdict(length), EVCAT_VALID);
    CHECK(test, !work_control_checks_valid(work_control_catalog_payload, length));
}

CTEST_SUITE("work_control_catalog",
            {"work_control_entries_pin_kinds_sizes_and_offsets",
             t_work_control_entries_pin_kinds_sizes_and_offsets},
            {"work_control_entries_pin_catalog_links", t_work_control_entries_pin_catalog_links},
            {"work_control_value_check_accepts_crop_edges", t_work_control_value_check_accepts_crop_edges},
            {"work_control_value_check_accepts_label_edges", t_work_control_value_check_accepts_label_edges},
            {"work_control_value_check_accepts_64_records", t_work_control_value_check_accepts_64_records},
            {"work_control_layout_refuses_bad_lengths_and_count",
             t_work_control_layout_refuses_bad_lengths_and_count},
            {"work_control_layout_refuses_nonzero_reserved", t_work_control_layout_refuses_nonzero_reserved},
            {"work_control_value_check_refuses_tolerance_and_crop_fields",
             t_work_control_value_check_refuses_tolerance_and_crop_fields},
            {"work_control_value_check_refuses_fallback_choices",
             t_work_control_value_check_refuses_fallback_choices},
            {"work_control_value_check_refuses_label_lengths", t_work_control_value_check_refuses_label_lengths},
            {"work_control_value_check_refuses_label_bytes", t_work_control_value_check_refuses_label_bytes},
            {"work_control_value_check_refuses_empty_rectangles",
             t_work_control_value_check_refuses_empty_rectangles},
            {"work_control_value_check_refuses_outside_rectangles",
             t_work_control_value_check_refuses_outside_rectangles},
            {"work_control_value_check_refuses_rectangles_past_frame_edge",
             t_work_control_value_check_refuses_rectangles_past_frame_edge},
            {"work_control_value_check_refuses_disordered_records",
             t_work_control_value_check_refuses_disordered_records})
