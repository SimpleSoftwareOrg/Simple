#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediabook/mediabook.h"

enum { START = 5000, CONN = 70, ITEM = 12, PART = UPLOAD_PART_BYTES, SIZE = PART + 9 };

static mbook_permits permits;
static unsigned char hashes[(UPLOAD_PARTS_MAX + 1) * UPLOAD_HASH_BYTES];
static mbook_email ana;
static mbook_email ben;

static void fresh(void) {
    memset(&permits, 0, sizeof permits);
    memset(hashes, 'h', sizeof hashes);
    (void)mbook_email_set(&ana, core_str_from_cstr("ana@example.com"));
    (void)mbook_email_set(&ben, core_str_from_cstr("ben@example.com"));
}

static mbook_grant grant_of(uint64_t conn, uint32_t media) {
    return (mbook_grant){.serve = {.starts = 3, .conn = conn, .bytes = SIZE, .media = media, .type = UPLOAD_TYPE_MP4,
                                   .store = UPLOAD_STORE_MEDIA, .parts = 2},
                         .email = ana, .hashes = hashes, .hash_bytes = 2 * UPLOAD_HASH_BYTES};
}

static uint32_t opened(uint64_t conn, uint32_t media) {
    mbook_grant grant = grant_of(conn, media);
    return mbook_permit_open(&permits, &grant, START);
}

static uint32_t found(const mbook_email *email, uint32_t media, uint64_t now_ms) {
    mbook_file file = {.email = email, .media = media, .store = UPLOAD_STORE_MEDIA};
    return mbook_permit_find(&permits, &file, now_ms);
}

static void check_ended(ctest_t *test, uint64_t bytes, uint8_t outcome) {
    upload_sent record = {.conn = 0};
    uint32_t index = mbook_permit_ended(&permits, &record);
    CHECK(test, index != MBOOK_NONE);
    CHECK_EQ_U64(test, record.starts, 3);
    CHECK_EQ_U64(test, record.conn, CONN);
    CHECK_EQ_U64(test, record.media, ITEM);
    CHECK_EQ_U64(test, record.bytes, bytes);
    CHECK_EQ_U64(test, record.outcome, outcome);
    mbook_permit_free(&permits, index);
    CHECK_EQ_U64(test, mbook_permit_ended(&permits, &record), MBOOK_NONE);
}

static void t_an_original_is_never_found_for_a_view(ctest_t *test) {
    static mbook_grant grant;
    uint32_t view = MBOOK_NONE;
    fresh();
    grant = grant_of(CONN, ITEM);
    grant.original = true;
    CHECK(test, mbook_permit_open(&permits, &grant, START) != MBOOK_NONE);
    CHECK_EQ_U64(test, found(&ana, ITEM, START), MBOOK_NONE);
    view = opened(CONN + 1, ITEM);
    CHECK_EQ_U64(test, found(&ana, ITEM, START), view);
}

static void t_an_email_has_1_to_255_bytes(ctest_t *test) {
    static char longest[UPLOAD_EMAIL_MAX + 2];
    mbook_email email;
    memset(longest, 'a', sizeof longest - 1u);
    CHECK(test, !mbook_email_set(&email, core_str_from_cstr("")));
    CHECK(test, !mbook_email_set(&email, core_str_from_cstr(longest)));
    CHECK_EQ_U64(test, email.len, 0);
    longest[UPLOAD_EMAIL_MAX] = '\0';
    CHECK(test, mbook_email_set(&email, core_str_from_cstr(longest)));
    CHECK_EQ_U64(test, email.len, UPLOAD_EMAIL_MAX);
}

static void t_a_permit_is_for_one_email_and_one_file(ctest_t *test) {
    mbook_file exported = {.email = &ana, .media = ITEM, .store = UPLOAD_STORE_EXPORTS};
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    CHECK_EQ_U64(test, found(&ana, ITEM, START), index);
    CHECK_EQ_U64(test, found(&ben, ITEM, START), MBOOK_NONE);
    CHECK_EQ_U64(test, found(&ana, ITEM + 1, START), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_permit_find(&permits, &exported, START), MBOOK_NONE);
    CHECK(test, mbook_permit_live(&permits, index, CONN));
    CHECK(test, !mbook_permit_live(&permits, index, CONN + 1));
    CHECK(test, !mbook_permit_live(&permits, MBOOK_NONE, CONN));
}

static void t_an_unused_permit_ends_after_ten_seconds(ctest_t *test) {
    fresh();
    (void)opened(CONN, ITEM);
    mbook_permits_age(&permits, START + MBOOK_UNUSED_MS - 1);
    CHECK(test, found(&ana, ITEM, START + MBOOK_UNUSED_MS - 1) != MBOOK_NONE);
    CHECK_EQ_U64(test, found(&ana, ITEM, START + MBOOK_UNUSED_MS), MBOOK_NONE);
    mbook_permits_age(&permits, START + MBOOK_UNUSED_MS);
    check_ended(test, 0, UPLOAD_SENT_CUT);
}

static void t_a_used_permit_ends_after_ten_minutes(ctest_t *test) {
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    mbook_permit_begin(&permits, index);
    mbook_permit_add(&permits, index, 100);
    mbook_permit_finish(&permits, index, MBOOK_END_PART);
    CHECK_EQ_U64(test, found(&ana, ITEM, START + MBOOK_PERMIT_MS - 1), index);
    CHECK_EQ_U64(test, found(&ana, ITEM, START + MBOOK_PERMIT_MS), MBOOK_NONE);
    mbook_permits_age(&permits, START + MBOOK_PERMIT_MS);
    check_ended(test, 100, UPLOAD_SENT_CUT);
}

static void t_the_whole_file_in_one_answer_ends_it(ctest_t *test) {
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    mbook_permit_begin(&permits, index);
    mbook_permit_add(&permits, index, PART);
    mbook_permit_add(&permits, index, 9);
    mbook_permit_finish(&permits, index, MBOOK_END_WHOLE);
    CHECK_EQ_U64(test, found(&ana, ITEM, START), MBOOK_NONE);
    check_ended(test, SIZE, UPLOAD_SENT_WHOLE);
}

static void t_a_missing_part_ends_it(ctest_t *test) {
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    mbook_permit_begin(&permits, index);
    mbook_permit_add(&permits, index, SIZE);
    mbook_permit_finish(&permits, index, MBOOK_END_MISSING);
    check_ended(test, SIZE, UPLOAD_SENT_MISSING);
}

static void t_a_revoke_ends_it_once_its_answers_have_stopped(ctest_t *test) {
    upload_sent record;
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    (void)opened(CONN + 1, ITEM + 1);
    mbook_permit_begin(&permits, index);
    mbook_permit_begin(&permits, index);
    mbook_permit_revoke(&permits, CONN);
    CHECK(test, !mbook_permit_live(&permits, index, CONN));
    CHECK(test, found(&ana, ITEM + 1, START) != MBOOK_NONE);
    mbook_permit_finish(&permits, index, MBOOK_END_PART);
    CHECK_EQ_U64(test, mbook_permit_ended(&permits, &record), MBOOK_NONE);
    mbook_permit_add(&permits, index, 7);
    mbook_permit_finish(&permits, index, MBOOK_END_PART);
    check_ended(test, 7, UPLOAD_SENT_CUT);
}

static void t_an_unknown_revoke_changes_nothing(ctest_t *test) {
    fresh();
    (void)opened(CONN, ITEM);
    mbook_permit_revoke(&permits, CONN + 1);
    mbook_permit_revoke(&permits, 0);
    CHECK(test, found(&ana, ITEM, START) != MBOOK_NONE);
}

static void t_there_are_32_places_taken_until_freed(ctest_t *test) {
    upload_sent record;
    fresh();
    for (uint32_t count = 0; count < MBOOK_PERMITS; count++) CHECK_EQ_U64(test, opened(CONN + count, ITEM + count), count);
    CHECK_EQ_U64(test, opened(CONN + MBOOK_PERMITS, 1), MBOOK_NONE);
    mbook_permit_revoke(&permits, CONN + 4);
    CHECK_EQ_U64(test, opened(CONN + MBOOK_PERMITS, 1), MBOOK_NONE);
    CHECK_EQ_U64(test, mbook_permit_ended(&permits, &record), 4);
    mbook_permit_free(&permits, 4);
    CHECK_EQ_U64(test, opened(CONN + MBOOK_PERMITS, 1), 4);
}

static void check_refused(ctest_t *test, const mbook_grant *grant) {
    CHECK_EQ_U64(test, mbook_permit_open(&permits, grant, START), MBOOK_NONE);
}

static void t_a_grant_that_does_not_hold_together_is_refused(ctest_t *test) {
    mbook_grant grant = grant_of(CONN, ITEM);
    fresh();
    check_refused(test, &grant);
    grant = grant_of(0, ITEM);
    check_refused(test, &grant);
    grant = grant_of(CONN, 0);
    check_refused(test, &grant);
    grant = grant_of(CONN, ITEM);
    grant.serve.bytes = PART;
    check_refused(test, &grant);
    grant.serve.bytes = 2 * PART + 1;
    check_refused(test, &grant);
    grant.serve.bytes = 2 * PART;
    grant.hash_bytes = 3 * UPLOAD_HASH_BYTES;
    check_refused(test, &grant);
    grant.hash_bytes = 2 * UPLOAD_HASH_BYTES;
    CHECK_EQ_U64(test, mbook_permit_open(&permits, &grant, START), 0);
    grant.serve.parts = UPLOAD_PARTS_MAX + 1;
    grant.serve.bytes = (uint64_t)grant.serve.parts * PART;
    grant.hash_bytes = (uint32_t)grant.serve.parts * UPLOAD_HASH_BYTES;
    check_refused(test, &grant);
}

static void t_a_free_place_takes_no_change(ctest_t *test) {
    static const mbook_permits empty;
    fresh();
    mbook_permit_begin(&permits, 0);
    mbook_permit_add(&permits, 0, 5);
    mbook_permit_finish(&permits, 0, MBOOK_END_WHOLE);
    mbook_permit_free(&permits, 0);
    mbook_permit_begin(&permits, MBOOK_PERMITS);
    mbook_permit_add(&permits, MBOOK_NONE, 5);
    CHECK_EQ_MEM(test, &permits, sizeof permits, &empty, sizeof empty);
}

static void t_the_bytes_sent_stop_at_the_largest_number(ctest_t *test) {
    uint32_t index;
    fresh();
    index = opened(CONN, ITEM);
    mbook_permit_add(&permits, index, UINT64_MAX - 1);
    mbook_permit_add(&permits, index, 5);
    mbook_permit_revoke(&permits, CONN);
    check_ended(test, UINT64_MAX, UPLOAD_SENT_WHOLE);
}

CTEST_SUITE("mbook_permits",
            {"an_original_is_never_found_for_a_view", t_an_original_is_never_found_for_a_view},
            {"an_email_has_1_to_255_bytes", t_an_email_has_1_to_255_bytes},
            {"a_permit_is_for_one_email_and_one_file", t_a_permit_is_for_one_email_and_one_file},
            {"an_unused_permit_ends_after_ten_seconds", t_an_unused_permit_ends_after_ten_seconds},
            {"a_used_permit_ends_after_ten_minutes", t_a_used_permit_ends_after_ten_minutes},
            {"the_whole_file_in_one_answer_ends_it", t_the_whole_file_in_one_answer_ends_it},
            {"a_missing_part_ends_it", t_a_missing_part_ends_it},
            {"a_revoke_ends_it_once_its_answers_have_stopped", t_a_revoke_ends_it_once_its_answers_have_stopped},
            {"an_unknown_revoke_changes_nothing", t_an_unknown_revoke_changes_nothing},
            {"there_are_32_places_taken_until_freed", t_there_are_32_places_taken_until_freed},
            {"a_grant_that_does_not_hold_together_is_refused", t_a_grant_that_does_not_hold_together_is_refused},
            {"a_free_place_takes_no_change", t_a_free_place_takes_no_change},
            {"the_bytes_sent_stop_at_the_largest_number", t_the_bytes_sent_stop_at_the_largest_number})
