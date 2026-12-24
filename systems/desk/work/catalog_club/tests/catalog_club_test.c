#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog_club/catalog_club.h"

static void t_catalog_club_pins_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_CLOCK_TICK, 8235);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED, 8243);
    CHECK_EQ_U64(test, WORK_READBACK_WAIT_SET, 8244);
    CHECK_EQ_U64(test, WORK_RUN_STOP_WANTED, 8245);
    CHECK_EQ_U64(test, WORK_CLUB_CONFIG_SET, 8246);
    CHECK_EQ_U64(test, WORK_CLUB_JOB_CLAIMED, 8247);
    CHECK_EQ_U64(test, WORK_CLUB_REPORT_QUEUED, 8248);
    CHECK_EQ_U64(test, WORK_CLUB_REPORT_DONE, 8249);
    CHECK_EQ_U64(test, WORK_CLUB_CLAIM_DONE, 8250);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED_BLOBS, 8272);
}

static void t_catalog_club_pins_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_readback_wait_set), WORK_READBACK_WAIT_SET_BYTES);
    CHECK_EQ_U64(test, sizeof(work_run_stop_wanted), WORK_RUN_STOP_WANTED_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_config_set), WORK_CLUB_CONFIG_SET_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_image_ref), WORK_CLUB_IMAGE_REF_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_job_claimed), WORK_CLUB_JOB_CLAIMED_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_report_queued), WORK_CLUB_REPORT_QUEUED_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_report_done), WORK_CLUB_REPORT_DONE_BYTES);
    CHECK_EQ_U64(test, sizeof(work_club_claim_done), WORK_CLUB_CLAIM_DONE_BYTES);
}

CTEST_SUITE("catalog_club",
            {"pins_kinds", t_catalog_club_pins_kinds},
            {"pins_layouts", t_catalog_club_pins_layouts})
