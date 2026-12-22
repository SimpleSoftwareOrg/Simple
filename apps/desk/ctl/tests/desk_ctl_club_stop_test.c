#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "ctest/ctest.h"

static desk_ctl_state desk_ctl_club_stop_ctl;
static desk_app desk_ctl_club_stop_app;
static char desk_ctl_club_stop_room[4096];

static void desk_ctl_club_stop_note(int64_t time_us, uint8_t outcome, uint8_t detail) {
    work_club_claim_done done = {.lease_seq = 21u, .http_status = 200u, .outcome = outcome, .detail = detail};
    unsigned char payload[sizeof done];
    evhost_delivery delivery = {.system = DESK_APP_SYSTEM};
    memcpy(payload, &done, sizeof done);
    delivery.head.kind = WORK_CLUB_CLAIM_DONE;
    delivery.head.len = desk_ctl_u32_from_size(sizeof done);
    delivery.head.time_us = time_us;
    delivery.payload = payload;
    desk_ctl_observe(&desk_ctl_club_stop_ctl, &delivery);
}

static bool desk_ctl_club_stop_says(const char *needle) {
    size_t bytes = strlen(needle);
    size_t length;
    core_buf_t out;
    if (!core_buf_init(&out, desk_ctl_club_stop_room, sizeof desk_ctl_club_stop_room)) return false;
    if (!desk_ctl_render_status(&desk_ctl_club_stop_app, &desk_ctl_club_stop_ctl, 1800000000, &out)) return false;
    length = core_buf_len(&out);
    for (size_t start = 0u; start + bytes <= length; start++) {
        if (memcmp(desk_ctl_club_stop_room + start, needle, bytes) == 0) return true;
    }
    return false;
}

static void t_status_says_why_the_club_stopped_a_post(ctest_t *test) {
    memset(&desk_ctl_club_stop_ctl, 0, sizeof desk_ctl_club_stop_ctl);
    CHECK(test, desk_ctl_club_stop_says("last_club_stop_utc=0\nlast_club_stop=none\n"));
    desk_ctl_club_stop_note(INT64_C(1800000000000000), WORK_CLUB_CLAIM_STOPPED, WORK_CLUB_WHY_WITHDRAWN);
    CHECK_EQ_U64(test, desk_ctl_club_stop_ctl.status_dirty, 1u);
    CHECK(test, desk_ctl_club_stop_says("last_club_stop_utc=1800000000\nlast_club_stop=withdrawn\n"));
    CHECK(test, desk_ctl_club_stop_says("last_claim_utc=0\nlast_claim_outcome=none\n"));
    desk_ctl_club_stop_note(INT64_C(1800000009000000), WORK_CLUB_CLAIM_STOPPED, 0u);
    CHECK(test, desk_ctl_club_stop_says("last_club_stop_utc=1800000009\nlast_club_stop=other\n"));
}

static void t_status_keeps_the_stop_through_other_answers(ctest_t *test) {
    memset(&desk_ctl_club_stop_ctl, 0, sizeof desk_ctl_club_stop_ctl);
    desk_ctl_club_stop_note(INT64_C(1800000000000000), WORK_CLUB_CLAIM_STOPPED, WORK_CLUB_WHY_MOVED);
    desk_ctl_club_stop_note(INT64_C(1800000005000000), WORK_CLUB_CLAIM_EMPTY, 0u);
    desk_ctl_club_stop_note(INT64_C(1800000006000000), WORK_CLUB_CLAIM_RENEWED, 0u);
    CHECK(test, desk_ctl_club_stop_says("last_claim_utc=1800000005\nlast_claim_outcome=empty\n"));
    CHECK(test, desk_ctl_club_stop_says("last_club_stop_utc=1800000000\nlast_club_stop=moved\n"));
}

CTEST_SUITE("desk_ctl_club_stop",
            {"status_says_why_the_club_stopped_a_post", t_status_says_why_the_club_stopped_a_post},
            {"status_keeps_the_stop_through_other_answers", t_status_keeps_the_stop_through_other_answers})
