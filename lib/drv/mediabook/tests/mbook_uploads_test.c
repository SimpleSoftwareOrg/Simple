#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediabook/mediabook.h"

enum { OPENED = 900, PART = UPLOAD_PART_BYTES };

static mbook_uploads uploads;

static mbook_upload upload;
static mbook_email other;

static const mbook_upload *upload_of(uint32_t number, uint32_t parts) {
    upload.opened_ms = OPENED;
    upload.bytes = (uint64_t)parts * PART;
    upload.upload = number;
    upload.parts = parts;
    (void)mbook_email_set(&upload.email, core_str_from_cstr("ana@example.com"));
    return &upload;
}

static uint32_t opened(uint32_t number, uint32_t parts) {
    return mbook_upload_open(&uploads, upload_of(number, parts));
}

static void fresh(void) {
    memset(&uploads, 0, sizeof uploads);
}

static void t_an_upload_belongs_to_the_email_that_opened_it(ctest_t *test) {
    fresh();
    (void)mbook_email_set(&other, core_str_from_cstr("ben@example.com"));
    CHECK_EQ_U64(test, opened(7, 2), 0);
    CHECK_EQ_U64(test, mbook_upload_find(&uploads, 7, &upload.email), 0);
    CHECK_EQ_U64(test, mbook_upload_find(&uploads, 7, &other), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_upload_find(&uploads, 8, &upload.email), MBOOK_NONE);
    (void)mbook_email_set(&other, core_str_from_cstr("ana@example.co"));
    CHECK_EQ_U64(test, mbook_upload_find(&uploads, 7, &other), MBOOK_NONE);
    memset(&other, 0, sizeof other);
    CHECK_EQ_U64(test, mbook_upload_find(&uploads, 0, &other), MBOOK_NONE);
}

static void check_parts(ctest_t *test, uint32_t number, uint32_t parts) {
    uint32_t index = opened(number, parts);
    for (uint32_t part = parts; part > 0; part--) {
        CHECK(test, !mbook_upload_complete(&uploads, index));
        CHECK(test, mbook_upload_mark(&uploads, index, part - 1));
        CHECK(test, mbook_upload_mark(&uploads, index, part - 1));
    }
    CHECK(test, mbook_upload_complete(&uploads, index));
    CHECK(test, !mbook_upload_mark(&uploads, index, parts));
}

static void t_an_upload_is_complete_when_every_part_is_stored(ctest_t *test) {
    fresh();
    check_parts(test, 1, 1);
    check_parts(test, 2, 2);
    check_parts(test, 3, 63);
    check_parts(test, 4, 64);
    CHECK(test, !mbook_upload_complete(&uploads, 9));
    CHECK(test, !mbook_upload_complete(&uploads, MBOOK_NONE));
    CHECK(test, !mbook_upload_mark(&uploads, 9, 0));
    CHECK(test, !mbook_upload_mark(&uploads, MBOOK_NONE, 0));
}

static void t_an_upload_is_stale_after_an_hour(ctest_t *test) {
    fresh();
    (void)opened(1, 1);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, 0), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, OPENED + MBOOK_UPLOAD_MS - 1), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, OPENED + MBOOK_UPLOAD_MS), 0);
    mbook_upload_free(&uploads, 0);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, OPENED + MBOOK_UPLOAD_MS), MBOOK_NONE);
}

static void t_there_are_16_places(ctest_t *test) {
    fresh();
    for (uint32_t count = 0; count < MBOOK_UPLOADS; count++) CHECK_EQ_U64(test, opened(count + 1, 1), count);
    CHECK_EQ_U64(test, opened(99, 1), MBOOK_NONE);
    mbook_upload_free(&uploads, 5);
    mbook_upload_free(&uploads, MBOOK_NONE);
    CHECK_EQ_U64(test, opened(99, 1), 5);
}

static void check_refused(ctest_t *test, const mbook_upload *refused) {
    CHECK_EQ_U64(test, mbook_upload_open(&uploads, refused), MBOOK_NONE);
}

static void t_an_upload_that_does_not_hold_together_is_refused(ctest_t *test) {
    fresh();
    check_refused(test, upload_of(0, 1));
    check_refused(test, upload_of(1, 0));
    check_refused(test, upload_of(1, UPLOAD_PARTS_MAX + 1));
    (void)upload_of(1, 2);
    upload.bytes = PART;
    check_refused(test, &upload);
    upload.bytes = 2 * PART + 1;
    check_refused(test, &upload);
    upload.bytes = PART + 1;
    upload.email.len = 0;
    check_refused(test, &upload);
    CHECK_EQ_U64(test, opened(1, 2), 0);
    check_refused(test, upload_of(1, 2));
}

CTEST_SUITE("mbook_uploads",
            {"an_upload_belongs_to_the_email_that_opened_it", t_an_upload_belongs_to_the_email_that_opened_it},
            {"an_upload_is_complete_when_every_part_is_stored", t_an_upload_is_complete_when_every_part_is_stored},
            {"an_upload_is_stale_after_an_hour", t_an_upload_is_stale_after_an_hour},
            {"there_are_16_places", t_there_are_16_places},
            {"an_upload_that_does_not_hold_together_is_refused", t_an_upload_that_does_not_hold_together_is_refused})
