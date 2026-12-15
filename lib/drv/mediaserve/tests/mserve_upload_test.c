#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { SMALL = 3000, BIG = 2 * UPLOAD_PART_BYTES + 100, TURNS = 12 };

static uint32_t status_after(porter_client *client) {
    return porter_status(porter_settle_one(client));
}

static void t_a_file_goes_up_and_comes_out_as_an_item(ctest_t *test) {
    mediakit_census before;
    unsigned char hash[MEDIA_HASH_BYTES];
    uint32_t upload;
    const porter_client *done;
    CHECK(test, porter_start());
    before = mediakit_count();
    upload = porter_loaded(BIG, 1);
    CHECK(test, upload != 0);
    CHECK_EQ_U64(test, porter_book.opens, 1);
    CHECK_EQ_U64(test, porter_book.open_bytes, BIG);
    CHECK_EQ_U64(test, porter_book.open_kind, UPLOAD_KIND_IMAGE);
    CHECK_EQ_U64(test, porter_book.open_scope, UPLOAD_SCOPE_CASE);
    CHECK_EQ_U64(test, porter_book.case_id, 7);
    CHECK_EQ_U64(test, porter_book.dones, 0);
    done = porter_settle_one(porter_done(upload));
    CHECK_EQ_U64(test, porter_status(done), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, porter_number(done, "\"media\":"), upload);
    CHECK_EQ_U64(test, porter_book.recorded, 1);
    CHECK_EQ_U64(test, porter_book.finished_parts, 3);
    CHECK_EQ_U64(test, porter_book.finished_type, UPLOAD_TYPE_JPEG);
    mediakit_digest(porter_content, BIG, hash);
    CHECK(test, memcmp(hash, porter_book.last_hash.hash, sizeof hash) == 0);
    CHECK_EQ_U64(test, mediakit_count().finals, before.finals + 3);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mbook_upload_at(&porter_driver.uploads, MBOOK_STAGE_FREE), 0);
}

static void check_told_type(ctest_t *test, const char *brand, uint32_t type) {
    uint32_t upload = porter_number(porter_open(SMALL), "\"upload\":");
    memcpy(porter_content, "\0\0\0\x18" "ftyp", 8);
    memcpy(porter_content + 8, brand, 4);
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 0, SMALL)), MEDIA_STATUS_OK);
    (void)porter_settle_one(porter_done(upload));
    CHECK_EQ_U64(test, porter_book.finished_type, type);
}

static void t_the_house_is_told_the_type_of_the_bytes(ctest_t *test) {
    CHECK(test, porter_start());
    check_told_type(test, "qt  ", UPLOAD_TYPE_QUICKTIME);
    check_told_type(test, "mp42", UPLOAD_TYPE_MP4);
    check_told_type(test, "heic", UPLOAD_TYPE_UNKNOWN);
    check_told_type(test, "avif", UPLOAD_TYPE_UNKNOWN);
}

static void t_the_answers_tell_the_number_and_the_parts(ctest_t *test) {
    const porter_client *client;
    CHECK(test, porter_start());
    client = porter_open(BIG);
    CHECK(test, porter_says(client, "Content-Type: application/json\r\n"));
    CHECK_EQ_U64(test, porter_number(client, "\"parts\":"), 3);
    CHECK_EQ_U64(test, porter_number(client, "\"part_bytes\":"), UPLOAD_PART_BYTES);
    client = porter_part(porter_number(client, "\"upload\":"), 1, UPLOAD_PART_BYTES);
    CHECK_EQ_U64(test, porter_number(client, "{\"part\":"), 1);
}

static void t_an_open_body_that_is_not_exact_is_refused(ctest_t *test) {
    static const char *const bodies[] = {
        "{}", "[]", "x", "{\"kind\":\"image\",\"scope\":\"case\",\"case\":7}",
        "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":0}", "{\"kind\":\"film\",\"scope\":\"case\",\"bytes\":9}",
        "{\"kind\":\"image\",\"scope\":\"all\",\"bytes\":9}", "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":9,\"more\":1}",
        "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":9,\"bytes\":9}", "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":\"9\"}",
        "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":-9}", "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":9,\"case\":4294967296}",
        "{\"kind\":\"image\",\"scope\":\"case\",\"bytes\":9} {}", "{\"kind\":1,\"scope\":\"case\",\"bytes\":9}"};
    CHECK(test, porter_start());
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK_EQ_U64(test, status_after(porter_post("/media/open", bodies[index])), MEDIA_STATUS_BAD_REQUEST);
        porter_wait(MSERVE_DRAIN_MS);
    }
    CHECK_EQ_U64(test, porter_status(porter_open((uint64_t)MEDIA_TOTAL_BYTES_MAX + 1u)), MEDIA_STATUS_TOO_LARGE);
    CHECK_EQ_U64(test, porter_book.asked, 0);
    CHECK_EQ_U64(test, status_after(porter_post("/media/open", "{\"scope\":\"staff\",\"bytes\":9,\"kind\":\"video\"}")), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, porter_book.case_id, 0);
    CHECK_EQ_U64(test, porter_book.open_kind, UPLOAD_KIND_VIDEO);
    CHECK_EQ_U64(test, porter_book.open_scope, UPLOAD_SCOPE_STAFF);
}

static void t_a_part_must_fit_its_upload(ctest_t *test) {
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_number(porter_open(BIG), "\"upload\":");
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 0, SMALL)), MEDIA_STATUS_BAD_REQUEST);
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 2, SMALL)), MEDIA_STATUS_BAD_REQUEST);
    CHECK_EQ_U64(test, status_after(porter_put("/media/1/0", porter_content, SMALL)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 2, 100)), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 2, 100)), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_CONFLICT);
    CHECK_EQ_U64(test, porter_book.dones, 0);
}

static void t_an_upload_of_another_person_is_not_there(ctest_t *test) {
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_loaded(SMALL, 1);
    (void)mbook_email_set(&porter_driver.uploads.rows[0].email, core_str_from_cstr("someone@example.com"));
    CHECK_EQ_U64(test, porter_status(porter_part(upload, 0, SMALL)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_book.dones, 0);
}

static void t_uploads_can_be_switched_off(ctest_t *test) {
    CHECK(test, porter_start());
    porter_uploads = false;
    CHECK(test, porter_restart());
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_status(porter_part(5, 0, SMALL)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, status_after(porter_done(5)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_book.asked, 0);
    CHECK_EQ_U64(test, status_after(porter_get("/media/1", NULL)), MEDIA_STATUS_OK);
}

static void t_only_so_many_uploads_are_open_at_a_time(ctest_t *test) {
    CHECK(test, porter_start());
    for (uint32_t count = 0; count < MBOOK_UPLOADS; count++) CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_TRY_AGAIN);
    CHECK_EQ_U64(test, porter_book.opens, MBOOK_UPLOADS);
}

static void t_a_body_that_never_comes_ends_the_connection(ctest_t *test) {
    porter_client *client;
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_number(porter_open(SMALL), "\"upload\":");
    client = porter_part(upload, 0, SMALL);
    CHECK_EQ_U64(test, porter_status(client), MEDIA_STATUS_OK);
    client = porter_post("/media/open", "{}");
    CHECK(test, client != NULL);
    if (client == NULL) return;
    client->more_len = 1;
    CHECK(test, porter_settle(2));
    CHECK(test, !client->closed);
    porter_wait(MSERVE_STALL_MS);
    CHECK(test, porter_settle(2));
    CHECK(test, client->closed && client->out_len == 0);
}

CTEST_SUITE("mserve_upload", {"a_file_goes_up_and_comes_out_as_an_item", t_a_file_goes_up_and_comes_out_as_an_item},
            {"the_house_is_told_the_type_of_the_bytes", t_the_house_is_told_the_type_of_the_bytes},
            {"the_answers_tell_the_number_and_the_parts", t_the_answers_tell_the_number_and_the_parts},
            {"an_open_body_that_is_not_exact_is_refused", t_an_open_body_that_is_not_exact_is_refused},
            {"a_part_must_fit_its_upload", t_a_part_must_fit_its_upload},
            {"an_upload_of_another_person_is_not_there", t_an_upload_of_another_person_is_not_there},
            {"uploads_can_be_switched_off", t_uploads_can_be_switched_off},
            {"only_so_many_uploads_are_open_at_a_time", t_only_so_many_uploads_are_open_at_a_time},
            {"a_body_that_never_comes_ends_the_connection", t_a_body_that_never_comes_ends_the_connection})
