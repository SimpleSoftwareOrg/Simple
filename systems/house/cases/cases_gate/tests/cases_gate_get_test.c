#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

static const int64_t permit_us = (int64_t)CASES_MEDIA_PERMIT_MS * 1000;

static void t_a_download_is_served_and_recorded_in_one_step(ctest_t *test) {
    upload_serve serve = {0};
    cases_media_seen seen = {0};
    uint32_t media = 0;
    CHECK(test, gate_reset());
    media = gate_item(GATE_STAFF);
    gate_ask(UPLOAD_ASK_GET, media, "STAFF-B@example.com");
    CHECK(test, gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve));
    CHECK(test, gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen));
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_ANSWER), 0);
    CHECK_EQ_U64(test, serve.media, media);
    CHECK_EQ_U64(test, serve.bytes, 5);
    CHECK_EQ_U64(test, serve.type, UPLOAD_TYPE_JPEG);
    CHECK_EQ_U64(test, serve.store, UPLOAD_STORE_MEDIA);
    CHECK_EQ_U64(test, serve.parts, 1);
    CHECK_EQ_U64(test, seen.conn, serve.conn);
    CHECK_EQ_U64(test, seen.person, GATE_VIEWER);
    CHECK_EQ_U64(test, seen.owner, GATE_CASE);
    CHECK_EQ_U64(test, seen.why, CASES_WHY_ALLOWED);
}

typedef struct video_row {
    uint32_t type;
    bool taken;
} video_row;

static const video_row video_rows[] = {
    {UPLOAD_TYPE_MP4, true},   {UPLOAD_TYPE_WEBM, true}, {UPLOAD_TYPE_QUICKTIME, true}, {UPLOAD_TYPE_MARKDOWN, false},
    {UPLOAD_TYPE_JPEG, false}, {0, false},
};

static void t_every_video_taken_can_be_opened_again(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof video_rows / sizeof video_rows[0]; index++) {
        const video_row *row = &video_rows[index];
        cases_upload_opened opened = {0};
        upload_serve serve = {0};
        CHECK(test, gate_reset());
        gate_open(GATE_CASE, 5, UPLOAD_KIND_VIDEO, gate_emails[GATE_OWNER]);
        CHECK(test, gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened));
        gate_store(opened.upload, 5, row->type & UINT8_MAX, UPLOAD_PUT_OK);
        CHECK_EQ_U64(test, gate_status(), row->taken ? 200 : 415);
        CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), row->taken ? 1 : 0);
        gate_ask(UPLOAD_ASK_GET, opened.upload, gate_emails[GATE_OWNER]);
        CHECK(test, gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve) == row->taken);
        CHECK_EQ_U64(test, serve.type, row->taken ? row->type : 0);
    }
}

static void check_no(ctest_t *test, uint32_t number, const char *email, uint32_t why) {
    gate_ask(UPLOAD_ASK_GET, number, email);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_why(), why);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 0);
}

static void t_every_no_is_the_same_404_and_the_audit_tells_why(ctest_t *test) {
    uint32_t media = 0;
    CHECK(test, gate_reset());
    media = gate_item(GATE_OWNER);
    check_no(test, media + 1u, gate_emails[GATE_OWNER], CASES_WHY_NO_FILE);
    check_no(test, media, gate_emails[GATE_GONE], CASES_WHY_NO_PERSON);
    check_no(test, media, "nobody@example.com", CASES_WHY_NO_PERSON);
    check_no(test, media, gate_emails[GATE_TWIN], CASES_WHY_TWO_PEOPLE);
    gate_grant(GATE_CASE, GATE_STAFF, CASES_LEVEL_REVOKED, 0);
    check_no(test, media, gate_emails[GATE_STAFF], CASES_WHY_NO_ACCESS);
    gate_erase(GATE_CASE);
    check_no(test, media, gate_emails[GATE_OWNER], CASES_WHY_ERASED);
}

static void t_an_export_number_is_not_found_yet(ctest_t *test) {
    CHECK(test, gate_reset());
    gate_ask(UPLOAD_ASK_EXPORT, gate_item(GATE_OWNER), gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_FILE);
}

static void t_a_permit_is_held_until_its_sent_event(ctest_t *test) {
    upload_serve serve = {0};
    upload_sent sent = {.starts = GATE_STARTS, .bytes = 5, .outcome = UPLOAD_SENT_WHOLE};
    uint32_t media = 0;
    CHECK(test, gate_reset());
    media = gate_item(GATE_OWNER);
    for (uint32_t index = 0; index < 32; index++) {
        gate_ask(UPLOAD_ASK_GET, media, gate_emails[GATE_OWNER]);
        CHECK(test, gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve));
    }
    gate_ask(UPLOAD_ASK_GET, media, gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_status(), 503);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_FULL);
    sent.conn = serve.conn;
    sent.media = media;
    testfit_sure(gate_fold(CASES_UPLOAD_SENT, &sent, sizeof sent) == EVTEST_OK);
    CHECK_EQ_U64(test, cases_media_permits_left(gate_desk(), gate_time_us), 1);
    gate_ask(UPLOAD_ASK_GET, media, gate_emails[GATE_OWNER]);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 1);
}

static void t_a_permit_without_its_sent_event_ends_by_itself(ctest_t *test) {
    static cases_media_desk before;
    uint32_t media = 0;
    CHECK(test, gate_reset());
    media = gate_item(GATE_OWNER);
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    gate_at(gate_time_us + permit_us - 1);
    CHECK_EQ_U64(test, gate_permit(media, GATE_OWNER), 0);
    CHECK_EQ_U64(test, gate_status(), 503);
    gate_at(gate_time_us + permit_us);
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    CHECK_EQ_U64(test, gate_permit(media, GATE_OWNER), 0);
    CHECK_EQ_U64(test, gate_desk()->dropped, 0);
    before = *gate_desk();
    CHECK(test, gate_replay());
    CHECK_EQ_I64(test, memcmp(&before, gate_desk(), sizeof before), 0);
}

CTEST_SUITE("cases_gate_get",
            {"every_video_taken_can_be_opened_again", t_every_video_taken_can_be_opened_again},
            {"a_download_is_served_and_recorded_in_one_step", t_a_download_is_served_and_recorded_in_one_step},
            {"every_no_is_the_same_404_and_the_audit_tells_why", t_every_no_is_the_same_404_and_the_audit_tells_why},
            {"an_export_number_is_not_found_yet", t_an_export_number_is_not_found_yet},
            {"a_permit_is_held_until_its_sent_event", t_a_permit_is_held_until_its_sent_event},
            {"a_permit_without_its_sent_event_ends_by_itself", t_a_permit_without_its_sent_event_ends_by_itself})
