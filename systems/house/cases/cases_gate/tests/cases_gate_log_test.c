#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

enum { PHOTO_BYTES = 3145728, VIDEO_BYTES = 67108864 };

typedef struct log_cost {
    uint32_t open;
    uint32_t done;
    uint32_t view;
} log_cost;

static log_cost cost_of(ctest_t *test, uint64_t bytes, uint8_t kind, uint8_t type) {
    log_cost cost = {0};
    cases_upload_opened opened = {0};
    uint64_t conn = 0;
    CHECK(test, gate_reset());
    gate_open(GATE_CASE, bytes, kind, gate_emails[GATE_STAFF]);
    cost.open = gate_log_bytes();
    CHECK(test, gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened));
    gate_ask(UPLOAD_ASK_DONE, opened.upload, gate_emails[GATE_STAFF]);
    cost.done = gate_log_bytes();
    gate_store(opened.upload, bytes, type, UPLOAD_PUT_OK);
    cost.done += gate_log_bytes();
    conn = gate_permit(opened.upload, GATE_STAFF);
    CHECK(test, conn != 0u);
    cost.view = gate_log_bytes();
    gate_sent(conn, bytes);
    cost.view += gate_log_bytes();
    CHECK_EQ_U64(test, cases_media_permits_left(gate_desk(), gate_time_us), CASES_MEDIA_PERMITS);
    return cost;
}

static void t_what_a_photo_and_a_video_write_into_the_log(ctest_t *test) {
    log_cost photo = cost_of(test, PHOTO_BYTES, UPLOAD_KIND_IMAGE, UPLOAD_TYPE_JPEG);
    log_cost video = cost_of(test, VIDEO_BYTES, UPLOAD_KIND_VIDEO, UPLOAD_TYPE_MP4);
    CHECK_EQ_U64(test, photo.open, 280);
    CHECK_EQ_U64(test, photo.done, 768);
    CHECK_EQ_U64(test, photo.view, 440);
    CHECK_EQ_U64(test, video.open, 280);
    CHECK_EQ_U64(test, video.done, 4672);
    CHECK_EQ_U64(test, video.view, 2392);
}

static void t_what_a_refused_request_writes_into_the_log(ctest_t *test) {
    CHECK(test, gate_reset());
    gate_ask(UPLOAD_ASK_GET, 12345, gate_emails[GATE_STAFF]);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_log_bytes(), 272);
}

CTEST_SUITE("cases_gate_log", {"what_a_photo_and_a_video_write_into_the_log", t_what_a_photo_and_a_video_write_into_the_log},
            {"what_a_refused_request_writes_into_the_log", t_what_a_refused_request_writes_into_the_log})
