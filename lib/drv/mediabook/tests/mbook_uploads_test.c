#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediabook/mediabook.h"

enum { OPENED = 900, PART = UPLOAD_PART_BYTES };

static mbook_uploads uploads;

static mbook_upload upload;
static mbook_email other;

static const mbook_upload *upload_of(uint64_t conn, uint32_t parts) {
    upload.since_ms = OPENED;
    upload.bytes = (uint64_t)parts * PART;
    upload.conn = conn;
    (void)mbook_email_set(&upload.email, core_str_from_cstr("ana@example.com"));
    return &upload;
}

static uint32_t opened(uint32_t number, uint32_t parts) {
    uint32_t index = mbook_upload_open(&uploads, upload_of(number, parts));
    if (index != MBOOK_NONE) (void)mbook_upload_named(&uploads, index, number);
    return index;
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
    (void)upload_of(1, 1);
    upload.email.len = 0;
    check_refused(test, &upload);
    CHECK_EQ_U64(test, opened(1, 2), 0);
    check_refused(test, upload_of(1, 2));
}

static void t_a_number_comes_once_and_only_after_the_question(ctest_t *test) {
    fresh();
    CHECK_EQ_U64(test, mbook_upload_open(&uploads, upload_of(50, 1)), 0);
    CHECK_EQ_U64(test, mbook_upload_open(&uploads, upload_of(51, 1)), 1);
    CHECK_EQ_U64(test, mbook_upload_of(&uploads, 51), 1);
    CHECK_EQ_U64(test, mbook_upload_of(&uploads, 52), MBOOK_NONE);
    CHECK(test, !mbook_upload_named(&uploads, 0, 0));
    CHECK(test, !mbook_upload_named(&uploads, 2, 7));
    CHECK(test, !mbook_upload_named(&uploads, MBOOK_NONE, 7));
    CHECK(test, mbook_upload_named(&uploads, 0, 7));
    CHECK(test, !mbook_upload_named(&uploads, 0, 8));
    CHECK(test, !mbook_upload_named(&uploads, 1, 7));
    CHECK_EQ_U64(test, mbook_upload_at(&uploads, MBOOK_STAGE_TAKING), 0);
    CHECK_EQ_U64(test, mbook_upload_at(&uploads, MBOOK_STAGE_ASKED), 1);
    CHECK_EQ_U64(test, mbook_upload_at(&uploads, MBOOK_STAGE_STORING), MBOOK_NONE);
}

static void t_every_part_has_one_size(ctest_t *test) {
    fresh();
    (void)upload_of(9, 2);
    upload.bytes = 2 * PART + 5;
    CHECK_EQ_U64(test, mbook_upload_open(&uploads, &upload), 0);
    CHECK_EQ_U64(test, uploads.rows[0].parts, 3);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, 0, 0), PART);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, 0, 1), PART);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, 0, 2), 5);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, 0, 3), 0);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, MBOOK_NONE, 0), 0);
    CHECK_EQ_U64(test, opened(10, 2), 1);
    CHECK_EQ_U64(test, mbook_upload_part_bytes(&uploads, 1, 1), PART);
}

static void t_only_an_upload_that_waits_for_somebody_gets_stale(ctest_t *test) {
    static const mbook_stage busy[] = {MBOOK_STAGE_STORING, MBOOK_STAGE_TELLING, MBOOK_STAGE_CLEARING};
    static const mbook_stage waits[] = {MBOOK_STAGE_ASKED, MBOOK_STAGE_TAKING, MBOOK_STAGE_ENDING, MBOOK_STAGE_WAITING};
    fresh();
    (void)opened(1, 1);
    for (uint32_t index = 0; index < sizeof busy / sizeof busy[0]; index++) {
        uploads.rows[0].stage = busy[index];
        CHECK_EQ_U64(test, mbook_upload_stale(&uploads, OPENED + MBOOK_UPLOAD_MS), MBOOK_NONE);
    }
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        uploads.rows[0].stage = waits[index];
        CHECK_EQ_U64(test, mbook_upload_stale(&uploads, OPENED + MBOOK_UPLOAD_MS), 0);
    }
}

static void t_a_clock_set_back_starts_the_hour_from_now(ctest_t *test) {
    fresh();
    (void)opened(1, 1);
    mbook_uploads_clamp(&uploads, 100);
    CHECK_EQ_U64(test, uploads.rows[0].since_ms, 100);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, 100 + MBOOK_UPLOAD_MS - 1), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_upload_stale(&uploads, 100 + MBOOK_UPLOAD_MS), 0);
}

CTEST_SUITE("mbook_uploads",
            {"an_upload_belongs_to_the_email_that_opened_it", t_an_upload_belongs_to_the_email_that_opened_it},
            {"an_upload_is_complete_when_every_part_is_stored", t_an_upload_is_complete_when_every_part_is_stored},
            {"an_upload_is_stale_after_an_hour", t_an_upload_is_stale_after_an_hour},
            {"there_are_16_places", t_there_are_16_places},
            {"an_upload_that_does_not_hold_together_is_refused", t_an_upload_that_does_not_hold_together_is_refused},
            {"a_number_comes_once_and_only_after_the_question", t_a_number_comes_once_and_only_after_the_question},
            {"every_part_has_one_size", t_every_part_has_one_size},
            {"only_an_upload_that_waits_for_somebody_gets_stale", t_only_an_upload_that_waits_for_somebody_gets_stale},
            {"a_clock_set_back_starts_the_hour_from_now", t_a_clock_set_back_starts_the_hour_from_now})
