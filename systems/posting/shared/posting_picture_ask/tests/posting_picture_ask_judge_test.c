#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

static posting_picture_said ask_expected(uint32_t status) {
    if (status == 304u) return POSTING_PICTURE_SAID_SAME;
    if (status == 200u || status == 206u) return POSTING_PICTURE_SAID_REPLACED;
    if (status == 404u || status == 410u) return POSTING_PICTURE_SAID_MISSING;
    return POSTING_PICTURE_SAID_SILENT;
}

static void t_picture_ask_judges_every_status(ctest_t *test) {
    for (uint16_t status = 0; status < 600u; status++) {
        CHECK_EQ_U64(test, posting_picture_ask_judge(true, status), ask_expected(status));
    }
}

static void t_picture_ask_unanswered_is_silent(ctest_t *test) {
    for (uint16_t status = 0; status < 600u; status++) {
        CHECK_EQ_U64(test, posting_picture_ask_judge(false, status), POSTING_PICTURE_SAID_SILENT);
    }
    CHECK_EQ_U64(test, posting_picture_ask_judge(false, 304u), POSTING_PICTURE_SAID_SILENT);
}

CTEST_SUITE("posting_picture_ask_judge",
            {"judges_every_status", t_picture_ask_judges_every_status},
            {"unanswered_is_silent", t_picture_ask_unanswered_is_silent})
