#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

static void store_in(ctest_t *test, uint32_t case_id) {
    cases_upload_opened opened = {0};
    gate_open(case_id, 5, UPLOAD_KIND_IMAGE, gate_emails[GATE_OWNER]);
    CHECK(test, gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened));
    gate_store(opened.upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 1);
}

static void check_fate(ctest_t *test, uint32_t fate) {
    CHECK_EQ_U64(test, gate_fate(), fate);
    CHECK(test, gate_replay());
    CHECK_EQ_U64(test, gate_fate(), fate);
}

static void t_shared_content_stays_until_its_last_owner_is_erased(ctest_t *test) {
    CHECK(test, gate_reset());
    check_fate(test, CASES_MEDIA_UNKNOWN);
    store_in(test, GATE_CASE);
    store_in(test, GATE_OTHER_CASE);
    check_fate(test, CASES_MEDIA_USED);
    gate_erase(GATE_CASE);
    check_fate(test, CASES_MEDIA_USED);
    gate_erase(GATE_OTHER_CASE);
    check_fate(test, CASES_MEDIA_ERASED);
}

static void t_content_stored_again_after_an_erase_is_kept(ctest_t *test) {
    CHECK(test, gate_reset());
    store_in(test, GATE_CASE);
    gate_erase(GATE_CASE);
    check_fate(test, CASES_MEDIA_ERASED);
    store_in(test, GATE_OTHER_CASE);
    check_fate(test, CASES_MEDIA_USED);
}

CTEST_SUITE("cases_gate_fate",
            {"shared_content_stays_until_its_last_owner_is_erased", t_shared_content_stays_until_its_last_owner_is_erased},
            {"content_stored_again_after_an_erase_is_kept", t_content_stored_again_after_an_erase_is_kept})
