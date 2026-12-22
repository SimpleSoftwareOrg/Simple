#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

enum { ROOM_BYTES = TASK_CREATED_BYTES + TASK_TEXT_MAX, SAMPLE_TAIL = 51, LONG_TITLE = 201 };

static const char SAMPLE[] = "279SimpleSoftwareOrg/SimplemainAdd the tasks module";

static unsigned char room[ROOM_BYTES];

static task_asked sample_asked(void) {
    task_asked asked = {.caller_id = 7, .issue_ref_bytes = 3, .repo_bytes = 24, .branch_bytes = 4,
                        .title_bytes = 20, .priority = TASK_PRIORITY_NORMAL, .source = TASK_SOURCE_CLI};
    return asked;
}

static uint32_t put_asked(const task_asked *asked, uint32_t tail_bytes) {
    memset(room, 'a', sizeof room);
    memcpy(room, asked, sizeof *asked);
    memcpy(room + TASK_ASKED_BYTES, SAMPLE, SAMPLE_TAIL);
    return TASK_ASKED_BYTES + tail_bytes;
}

static evcat_validity asked_values(const task_asked *asked, uint32_t tail_bytes) {
    uint32_t length = put_asked(asked, tail_bytes);
    if (evcat_layout(&task_asked_entry, room, length) != EVCAT_VALID) return EVCAT_SHORT;
    return evcat_values(&task_asked_entry, room, length);
}

static void t_entries_hold(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&task_asked_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&task_created_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&task_refused_entry, &report), EVCAT_OK);
    CHECK_EQ_U64(test, evcat_payload_max(&task_asked_entry), 592);
    CHECK_EQ_U64(test, evcat_payload_max(&task_created_entry), 608);
    CHECK_EQ_U64(test, evcat_payload_max(&task_refused_entry), 56);
}

static void t_asked_sample_is_valid(ctest_t *test) {
    task_asked asked = sample_asked();
    task_created created = {.task_id = 1, .request_seq = 9, .caller_id = 7, .issue_ref_bytes = 3, .repo_bytes = 24,
                            .branch_bytes = 4, .title_bytes = 20, .priority = 1, .source = 2};
    uint32_t length = put_asked(&asked, SAMPLE_TAIL);
    CHECK_EQ_I64(test, evcat_layout(&task_asked_entry, room, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&task_asked_entry, room, length), EVCAT_VALID);
    memcpy(room, &created, sizeof created);
    memcpy(room + TASK_CREATED_BYTES, SAMPLE, SAMPLE_TAIL);
    length = TASK_CREATED_BYTES + SAMPLE_TAIL;
    CHECK_EQ_I64(test, evcat_layout(&task_created_entry, room, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&task_created_entry, room, length), EVCAT_VALID);
}

static void t_asked_tail_off_by_one_is_refused(ctest_t *test) {
    task_asked asked = sample_asked();
    uint32_t length = put_asked(&asked, SAMPLE_TAIL);
    CHECK_EQ_I64(test, evcat_layout(&task_asked_entry, room, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&task_asked_entry, room, length - 1), EVCAT_TAIL_MISMATCH);
}

static void t_asked_values_out_of_range_are_refused(ctest_t *test) {
    task_asked asked = sample_asked();
    asked.priority = 4;
    CHECK_EQ_I64(test, asked_values(&asked, SAMPLE_TAIL), EVCAT_OUT_OF_RANGE);
    asked = sample_asked();
    asked.source = 0;
    CHECK_EQ_I64(test, asked_values(&asked, SAMPLE_TAIL), EVCAT_OUT_OF_RANGE);
    asked.source = 5;
    CHECK_EQ_I64(test, asked_values(&asked, SAMPLE_TAIL), EVCAT_OUT_OF_RANGE);
    asked = sample_asked();
    asked.repo_bytes = 0;
    CHECK_EQ_I64(test, asked_values(&asked, SAMPLE_TAIL - 24), EVCAT_OUT_OF_RANGE);
    asked = sample_asked();
    asked.title_bytes = LONG_TITLE;
    CHECK_EQ_I64(test, asked_values(&asked, 3 + 24 + 4 + LONG_TITLE), EVCAT_OUT_OF_RANGE);
}

static void t_asked_reserved_must_be_zero(ctest_t *test) {
    task_asked asked = sample_asked();
    uint32_t length;
    asked.reserved[5] = 1;
    length = put_asked(&asked, SAMPLE_TAIL);
    CHECK_EQ_I64(test, evcat_layout(&task_asked_entry, room, length), EVCAT_NOT_ZERO);
}

static evcat_validity refused_values(uint8_t reason) {
    task_refused refused = {.task_id = 0, .request_seq = 4, .reason = reason};
    memcpy(room, &refused, sizeof refused);
    return evcat_values(&task_refused_entry, room, TASK_REFUSED_BYTES);
}

static void t_refused_reasons_hold(ctest_t *test) {
    for (uint32_t reason = TASK_REFUSED_CAPACITY; reason <= TASK_REFUSED_POLICY; reason++) {
        CHECK_EQ_I64(test, refused_values(reason & UINT8_MAX), EVCAT_VALID);
    }
    CHECK_EQ_I64(test, refused_values(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, refused_values(7), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_layout(&task_refused_entry, room, TASK_REFUSED_BYTES + 1), EVCAT_LONG);
}

CTEST_SUITE("factory_task_rows",
            {"entries_hold", t_entries_hold},
            {"asked_sample_is_valid", t_asked_sample_is_valid},
            {"asked_tail_off_by_one_is_refused", t_asked_tail_off_by_one_is_refused},
            {"asked_values_out_of_range_are_refused", t_asked_values_out_of_range_are_refused},
            {"asked_reserved_must_be_zero", t_asked_reserved_must_be_zero},
            {"refused_reasons_hold", t_refused_reasons_hold})
