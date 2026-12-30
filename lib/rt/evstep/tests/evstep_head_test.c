#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

enum { VERSION = 0xA55A, ORIGIN_SEQ = 9, CAUSE = 5 };

static rawfile_record record_of(rawfile_type type, uint16_t kind) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = type;
    record.system = LAB_SYSTEM + 1u;
    record.origin.seq = type == RAWFILE_RECEIVED ? ORIGIN_SEQ : 0;
    record.head = (ev_head){.len = 24, .kind = kind, .reserved = VERSION, .seq = KIT_SEQ,
                            .cause = type == RAWFILE_RECEIVED ? 0 : CAUSE, .time_us = kit_time};
    return record;
}

static void check_head(ctest_t *test, rawfile_type type, uint16_t kind, uint64_t cause) {
    rawfile_record record = record_of(type, kind);
    ev_head head = evstep_head_of(&record);
    CHECK_EQ_U64(test, ev_head_version(&head), 0);
    CHECK_EQ_U64(test, ev_head_version(&record.head), VERSION);
    CHECK_EQ_U64(test, head.len, 24);
    CHECK_EQ_U64(test, head.kind, kind);
    CHECK_EQ_U64(test, head.seq, KIT_SEQ);
    CHECK_EQ_U64(test, head.cause, cause);
    CHECK_EQ_I64(test, head.time_us, kit_time);
}

static void t_the_head_of_a_record_has_no_version(ctest_t *test) {
    check_head(test, RAWFILE_EVENT, PROBE_SECOND, CAUSE);
    check_head(test, RAWFILE_RECEIVED, LAB_NOTE, ORIGIN_SEQ);
    check_head(test, RAWFILE_RECEIVED, EV_KIND_STEP_REFUSED, 0);
}

static void t_a_stored_input_with_a_version_runs_the_same_step(ctest_t *test) {
    static unsigned char plain[KIT_AREA_BYTES];
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    uint32_t used;
    kit_routed(kit, 77, ORIGIN_SEQ);
    CHECK_EQ_I64(test, evstep_kit_run(kit), EVSTEP_DONE);
    used = kit->area.used;
    memcpy(plain, kit->area.bytes, sizeof plain);
    kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_routed(kit, 77, ORIGIN_SEQ);
    kit->input.head.reserved = VERSION;
    CHECK_EQ_I64(test, evstep_kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->area.used, used);
    CHECK_EQ_MEM(test, kit->area.bytes, sizeof plain, plain, sizeof plain);
}

CTEST_SUITE("evstep_head", {"the_head_of_a_record_has_no_version", t_the_head_of_a_record_has_no_version},
            {"a_stored_input_with_a_version_runs_the_same_step", t_a_stored_input_with_a_version_runs_the_same_step})
