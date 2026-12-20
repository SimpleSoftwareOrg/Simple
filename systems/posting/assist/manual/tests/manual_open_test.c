#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_state test_state;
static manual_outcome test_outcome;
static manual_history_view test_history;

static void open_one(uint8_t seed, uint8_t channel, int64_t due_utc, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_fx_spec spec = {.seed = seed, .channel = channel, .due_utc = due_utc};
    (void)manual_fx_open_and_fold(&test_state, &spec, pub_id);
}

static void t_due_manual_opens_one_pack_one_alert_and_waits(ctest_t *test) {
    uint64_t seq = 0;
    manual_open_req req;
    assist_manual_opened opened;
    assist_manual_alerted alerted;
    editorial_pub_waits_person wait;
    manual_pack_summary summary;
    manual_init(&test_state);
    manual_fx_make_open_req(&req, 1, 6, 1700000000);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 1);
    CHECK_EQ_U64(test, test_outcome.emit_count, 3);
    CHECK_EQ_U64(test, test_outcome.emits[0].kind, 16390);
    CHECK_EQ_U64(test, test_outcome.emits[1].kind, 16393);
    CHECK_EQ_U64(test, test_outcome.emits[2].kind, 4107);
    memcpy(&opened, test_outcome.emits[0].payload, sizeof opened);
    memcpy(&alerted, test_outcome.emits[1].payload, sizeof alerted);
    memcpy(&wait, test_outcome.emits[2].payload, sizeof wait);
    CHECK_EQ_U64(test, wait.reason, 1);
    CHECK_EQ_U64(test, wait.channel, 6);
    CHECK_EQ_U64(test, alerted.channel, 6);
    CHECK_EQ_U64(test, memcmp(opened.pub_id, wait.pub_id, 16), 0);
    CHECK_EQ_U64(test, memcmp(opened.pub_id, alerted.pub_id, 16), 0);
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
    CHECK(test, manual_pack_of(&test_state, opened.pub_id, &summary));
    CHECK_EQ_U64(test, summary.alerted, 1);
    CHECK_EQ_U64(test, summary.state, 1);
}

static void t_second_due_opens_nothing_and_raises_nothing(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_open_req req;
    manual_init(&test_state);
    open_one(2, 6, 1700000000, pub_id);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
    manual_fx_make_open_req(&req, 2, 6, 1700000500);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 3);
    CHECK_EQ_U64(test, test_outcome.emit_count, 0);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
}

static void t_open_rejects_non_manual_mode_and_bad_fields(ctest_t *test) {
    manual_open_req req;
    assist_rejected rejected;
    manual_init(&test_state);
    manual_fx_make_open_req(&req, 3, 6, 100);
    req.due.mode = EDITORIAL_MODE_API;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 3);
    req.due.mode = EDITORIAL_MODE_MANUAL;
    req.due.channel = 17;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 4);
    req.due.channel = 6;
    req.due.pub_id[0] = 0xAA;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 11);
}

static void t_open_cap_refuses_sixty_fifth_pack(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_open_req req;
    assist_rejected rejected;
    manual_close_req close_req;
    uint64_t seq = 500;
    manual_init(&test_state);
    for (uint8_t seed = 1; seed <= 64; seed++) {
        open_one(seed, 6, (int64_t)seed * 100, pub_id);
    }
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
    manual_fx_make_open_req(&req, 65, 6, 9900);
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.emit_count, 1);
    CHECK_EQ_U64(test, test_outcome.emits[0].kind, 16388);
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 1);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
    memset(&close_req, 0, sizeof close_req);
    memcpy(close_req.pub_id, pub_id, ASSIST_ID_BYTES);
    close_req.person = 7;
    close_req.close_reason = ASSIST_MANUAL_CLOSE_CANCELLED;
    CHECK(test, manual_close_unposted(&test_state, &close_req, &test_outcome));
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 63);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 1);
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
}

static void t_pack_stays_open_across_time_alone(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_pack_summary summary;
    manual_open_req req;
    manual_init(&test_state);
    open_one(12, 6, 1700000000, pub_id);
    manual_fx_make_open_req(&req, 12, 6, 1900000000);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 3);
    CHECK_EQ_U64(test, test_outcome.emit_count, 0);
    CHECK(test, manual_pack_of(&test_state, pub_id, &summary));
    CHECK_EQ_U64(test, summary.state, 1);
    CHECK(test, !manual_history_of(&test_state, pub_id, &test_history));
}

static void t_limits_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MANUAL_OPEN_CAP, 64);
    CHECK_EQ_U64(test, MANUAL_HISTORY_CAP, 4096);
    CHECK_EQ_U64(test, MANUAL_IMAGE_BASE_MAX, 256);
    CHECK_EQ_U64(test, MANUAL_EMIT_MAX, 3);
    CHECK_EQ_U64(test, MANUAL_OPEN_PACK_BYTES, 96);
    CHECK_EQ_U64(test, MANUAL_HISTORY_RECORD_BYTES, 552);
    CHECK_EQ_U64(test, MANUAL_STATE_BYTES, 2270568);
    CHECK_EQ_U64(test, MANUAL_CHECK_MAX, 4);
}

CTEST_SUITE("manual_open",
            {"due_manual_opens_one_pack_one_alert_and_waits", t_due_manual_opens_one_pack_one_alert_and_waits},
            {"second_due_opens_nothing_and_raises_nothing", t_second_due_opens_nothing_and_raises_nothing},
            {"open_rejects_non_manual_mode_and_bad_fields", t_open_rejects_non_manual_mode_and_bad_fields},
            {"open_cap_refuses_sixty_fifth_pack", t_open_cap_refuses_sixty_fifth_pack},
            {"pack_stays_open_across_time_alone", t_pack_stays_open_across_time_alone},
            {"limits_and_sizes_pinned", t_limits_and_sizes_pinned})
