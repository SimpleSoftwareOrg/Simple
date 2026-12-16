#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

static const int64_t hour_us = (int64_t)CASES_MEDIA_UPLOAD_MS * 1000;

typedef struct open_row {
    uint32_t case_id;
    uint32_t person;
    uint64_t bytes;
    uint32_t status;
    uint32_t why;
    uint8_t kind;
} open_row;

static const open_row open_rows[] = {
    {GATE_CASE, GATE_OWNER, 8388608, 200, 0, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_OWNER, 8388609, 413, CASES_WHY_INVALID, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_OWNER, 67108864, 200, 0, UPLOAD_KIND_VIDEO},
    {GATE_CASE, GATE_OWNER, 67108865, 413, CASES_WHY_INVALID, UPLOAD_KIND_VIDEO},
    {GATE_CASE, GATE_OWNER, 0, 400, CASES_WHY_INVALID, UPLOAD_KIND_VIDEO},
    {GATE_CASE, GATE_OWNER, 5, 400, CASES_WHY_INVALID, UPLOAD_KIND_NONE},
    {0, GATE_OWNER, 5, 400, CASES_WHY_INVALID, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_STAFF, 5, 200, 0, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_VIEWER, 5, 404, CASES_WHY_NO_ACCESS, UPLOAD_KIND_IMAGE},
    {GATE_OTHER_CASE, GATE_STAFF, 5, 404, CASES_WHY_NO_ACCESS, UPLOAD_KIND_IMAGE},
    {999, GATE_OWNER, 5, 404, CASES_WHY_NO_FILE, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_GONE, 5, 404, CASES_WHY_NO_PERSON, UPLOAD_KIND_IMAGE},
    {GATE_CASE, GATE_TWIN, 5, 404, CASES_WHY_TWO_PEOPLE, UPLOAD_KIND_IMAGE},
};

static void t_who_may_open_an_upload_and_of_what_size(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof open_rows / sizeof open_rows[0]; index++) {
        const open_row *row = &open_rows[index];
        CHECK(test, gate_reset());
        gate_open(row->case_id, row->bytes, row->kind, gate_emails[row->person]);
        CHECK_EQ_U64(test, gate_status(), row->status);
        CHECK_EQ_U64(test, gate_why(), row->why);
        CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_OPENED), row->status == 200u ? 1u : 0u);
    }
}

static void t_an_open_upload_is_stored_and_its_number_stays(ctest_t *test) {
    cases_media_set item = {0};
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    upload = gate_upload(GATE_STAFF, 1048577);
    CHECK(test, upload != 0u);
    gate_ask(UPLOAD_ASK_DONE, upload, gate_emails[GATE_STAFF]);
    CHECK_EQ_U64(test, gate_status(), 202);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SEEN), 0);
    gate_store(upload, 1048577, UPLOAD_TYPE_PNG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_status(), 200);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_ALLOWED);
    CHECK(test, gate_output(CASES_MEDIA_SET, &item, sizeof item));
    CHECK_EQ_U64(test, item.media, upload);
    CHECK_EQ_U64(test, item.owner, GATE_CASE);
    CHECK_EQ_U64(test, item.owner_kind, CASES_OWNER_CASE);
    CHECK_EQ_U64(test, item.editor, GATE_STAFF);
    CHECK_EQ_U64(test, item.parts, 2);
    CHECK(test, cases_media_upload_of(gate_desk(), upload) == NULL);
}

static void t_only_the_one_who_opened_an_upload_may_end_it(ctest_t *test) {
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    upload = gate_upload(GATE_STAFF, 5);
    gate_ask(UPLOAD_ASK_DONE, upload, gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_ACCESS);
    CHECK(test, cases_media_upload_of(gate_desk(), upload) != NULL);
    gate_ask(UPLOAD_ASK_DONE, upload + 1u, gate_emails[GATE_STAFF]);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_FILE);
}

typedef struct owner_row {
    uint8_t owner_kind;
    uint32_t done_status;
    uint32_t store_status;
    uint32_t why;
    uint32_t stored;
} owner_row;

static const owner_row owner_rows[] = {
    {CASES_OWNER_CASE, 202, 200, CASES_WHY_ALLOWED, 1},
    {CASES_OWNER_ARTICLE, 404, 404, CASES_WHY_NO_ACCESS, 0},
    {0, 404, 404, CASES_WHY_NO_ACCESS, 0},
};

static bool opened_for(uint8_t owner_kind, uint32_t upload) {
    cases_upload_opened opened = {.bytes = 5, .upload = upload, .owner = GATE_CASE, .person = GATE_OWNER, .owner_kind = owner_kind,
                                  .scope = CASES_SCOPE_CASE, .kind = UPLOAD_KIND_IMAGE, .parts = 1};
    if (gate_fold(CASES_UPLOAD_OPENED, &opened, sizeof opened) != EVTEST_OK) return false;
    return cases_media_upload_of(gate_desk(), upload) != NULL;
}

static void t_an_open_upload_of_no_case_gets_no_rights_of_a_case(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof owner_rows / sizeof owner_rows[0]; index++) {
        const owner_row *row = &owner_rows[index];
        CHECK(test, gate_reset());
        CHECK(test, opened_for(row->owner_kind, 900) && opened_for(row->owner_kind, 901));
        gate_ask(UPLOAD_ASK_DONE, 900, gate_emails[GATE_OWNER]);
        CHECK_EQ_U64(test, gate_status(), row->done_status);
        gate_store(901, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
        CHECK_EQ_U64(test, gate_status(), row->store_status);
        CHECK_EQ_U64(test, gate_why(), row->why);
        CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), row->stored);
    }
}

static void t_a_grant_taken_away_before_the_end_stores_nothing(ctest_t *test) {
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    upload = gate_upload(GATE_STAFF, 5);
    gate_grant(GATE_CASE, GATE_STAFF, CASES_LEVEL_VIEW, 0);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_ACCESS);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 0);
    CHECK(test, cases_media_upload_of(gate_desk(), upload) == NULL);
    upload = gate_upload(GATE_OWNER, 5);
    gate_erase(GATE_CASE);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_ERASED);
}

typedef struct store_row {
    uint64_t bytes;
    uint32_t status;
    uint8_t type;
    uint8_t outcome;
} store_row;

static const store_row store_rows[] = {
    {5, 415, UPLOAD_TYPE_QUICKTIME, UPLOAD_PUT_OK},
    {5, 415, UPLOAD_TYPE_MP4, UPLOAD_PUT_OK},   {5, 415, UPLOAD_TYPE_UNKNOWN, UPLOAD_PUT_OK}, {6, 409, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK},
    {5, 409, UPLOAD_TYPE_JPEG, UPLOAD_PUT_INCOMPLETE}, {5, 507, UPLOAD_TYPE_JPEG, UPLOAD_PUT_FULL},
    {5, 507, UPLOAD_TYPE_JPEG, UPLOAD_PUT_NO_ROOM}, {5, 500, UPLOAD_TYPE_JPEG, UPLOAD_PUT_DISK},
    {5, 503, UPLOAD_TYPE_JPEG, UPLOAD_PUT_BUSY}, {0, 409, UPLOAD_TYPE_UNKNOWN, UPLOAD_PUT_CUT},
};

static void t_a_file_that_does_not_fit_is_not_recorded(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof store_rows / sizeof store_rows[0]; index++) {
        const store_row *row = &store_rows[index];
        uint32_t upload = 0;
        CHECK(test, gate_reset());
        upload = gate_upload(GATE_OWNER, 5);
        gate_store(upload, row->bytes, row->type, row->outcome);
        CHECK_EQ_U64(test, gate_status(), row->status);
        CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 0);
        CHECK(test, cases_media_upload_of(gate_desk(), upload) == NULL);
    }
}

static void t_a_person_has_four_open_uploads_and_all_have_sixteen(ctest_t *test) {
    CHECK(test, gate_reset());
    for (uint32_t index = 0; index < 4; index++) CHECK(test, gate_upload(GATE_STAFF, 5) != 0u);
    CHECK_EQ_U64(test, gate_upload(GATE_STAFF, 5), 0);
    CHECK_EQ_U64(test, gate_status(), 503);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_FULL);
    CHECK(test, gate_upload(GATE_OWNER, 5) != 0u);
}

static void t_an_event_of_another_start_is_ignored(ctest_t *test) {
    upload_asked asked = {.starts = GATE_STARTS - 1u, .number = 1, .route = UPLOAD_ASK_GET};
    upload_finished finished = {.starts = GATE_STARTS + 1u, .upload = 1, .type = UPLOAD_TYPE_JPEG, .parts = 1, .bytes = 5};
    ev_started started = {.starts = GATE_STARTS + 1u};
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    gate_send(&asked, gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_ANSWER) + gate_count(CASES_MEDIA_SEEN), 0);
    gate_finish(&finished);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_ANSWER) + gate_count(CASES_MEDIA_SEEN), 0);
    upload = gate_upload(GATE_OWNER, 5);
    CHECK_EQ_I64(test, gate_fold(EV_KIND_STARTED, &started, sizeof started), EVTEST_OK);
    CHECK(test, cases_media_upload_of(gate_desk(), upload) == NULL);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 0);
}

static void move_clock(int64_t late_us) {
    gate_at(gate_time_us + late_us);
}

static void t_an_upload_an_hour_old_gives_its_place_back(ctest_t *test) {
    CHECK(test, gate_reset());
    for (uint32_t index = 0; index < 4; index++) CHECK(test, gate_upload(GATE_STAFF, 5) != 0u);
    move_clock(hour_us - 1);
    CHECK_EQ_U64(test, gate_upload(GATE_STAFF, 5), 0);
    CHECK_EQ_U64(test, gate_status(), 503);
    move_clock(hour_us);
    for (uint32_t index = 0; index < 4; index++) CHECK(test, gate_upload(GATE_STAFF, 5) != 0u);
    CHECK_EQ_U64(test, gate_upload(GATE_STAFF, 5), 0);
    CHECK_EQ_U64(test, gate_desk()->dropped, 0);
}

static void t_sixteen_old_uploads_do_not_stop_the_others(ctest_t *test) {
    cases_upload_opened opened = {.bytes = 5, .owner = GATE_CASE, .owner_kind = CASES_OWNER_CASE, .scope = CASES_SCOPE_CASE,
                                  .kind = UPLOAD_KIND_IMAGE, .parts = 1};
    static cases_media_desk before;
    CHECK(test, gate_reset());
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        opened.upload = 900u + index;
        opened.person = 50u + index;
        (void)gate_fold(CASES_UPLOAD_OPENED, &opened, sizeof opened);
    }
    CHECK_EQ_U64(test, gate_upload(GATE_OWNER, 5), 0);
    CHECK_EQ_U64(test, gate_status(), 503);
    move_clock(hour_us);
    CHECK(test, gate_upload(GATE_OWNER, 5) != 0u);
    CHECK_EQ_U64(test, gate_desk()->dropped, 0);
    before = *gate_desk();
    CHECK(test, gate_replay());
    CHECK_EQ_I64(test, memcmp(&before, gate_desk(), sizeof before), 0);
}

static void t_an_ended_upload_records_nothing(ctest_t *test) {
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    upload = gate_upload(GATE_STAFF, 5);
    move_clock(hour_us);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_FILE);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 0);
    CHECK(test, cases_media_upload_of(gate_desk(), upload) == NULL);
    upload = gate_upload(GATE_STAFF, 5);
    move_clock(2 * hour_us);
    gate_ask(UPLOAD_ASK_DONE, upload, gate_emails[GATE_STAFF]);
    CHECK_EQ_U64(test, gate_status(), 404);
    upload = gate_upload(GATE_STAFF, 5);
    move_clock(3 * hour_us - 1);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 1);
}

static void t_a_refused_finish_sends_the_sweep(ctest_t *test) {
    upload_sweep sweep = {0};
    uint32_t upload = 0;
    CHECK(test, gate_reset());
    upload = gate_upload(GATE_STAFF, 5);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 0);
    gate_open(GATE_OTHER_CASE, 5, UPLOAD_KIND_IMAGE, gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_OPENED), 1);
    upload = gate_desk()->uploads[0].upload;
    gate_erase(GATE_OTHER_CASE);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 0);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_ERASED);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 1);
    CHECK(test, gate_output(CASES_UPLOAD_SWEEP, &sweep, sizeof sweep));
    CHECK_EQ_U64(test, sweep.starts, GATE_STARTS);
}

CTEST_SUITE("cases_gate_upload",
            {"who_may_open_an_upload_and_of_what_size", t_who_may_open_an_upload_and_of_what_size},
            {"an_open_upload_is_stored_and_its_number_stays", t_an_open_upload_is_stored_and_its_number_stays},
            {"only_the_one_who_opened_an_upload_may_end_it", t_only_the_one_who_opened_an_upload_may_end_it},
            {"an_open_upload_of_no_case_gets_no_rights_of_a_case", t_an_open_upload_of_no_case_gets_no_rights_of_a_case},
            {"a_grant_taken_away_before_the_end_stores_nothing", t_a_grant_taken_away_before_the_end_stores_nothing},
            {"a_file_that_does_not_fit_is_not_recorded", t_a_file_that_does_not_fit_is_not_recorded},
            {"a_person_has_four_open_uploads_and_all_have_sixteen", t_a_person_has_four_open_uploads_and_all_have_sixteen},
            {"an_event_of_another_start_is_ignored", t_an_event_of_another_start_is_ignored},
            {"an_upload_an_hour_old_gives_its_place_back", t_an_upload_an_hour_old_gives_its_place_back},
            {"sixteen_old_uploads_do_not_stop_the_others", t_sixteen_old_uploads_do_not_stop_the_others},
            {"an_ended_upload_records_nothing", t_an_ended_upload_records_nothing},
            {"a_refused_finish_sends_the_sweep", t_a_refused_finish_sends_the_sweep})
