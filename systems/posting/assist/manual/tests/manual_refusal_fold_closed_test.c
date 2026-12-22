#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_fold_closed_state;
static assist_manual_closed manual_refusal_fold_closed_event;
static ev_head manual_refusal_fold_closed_head;
static uint8_t manual_refusal_fold_closed_pub[ASSIST_ID_BYTES];
static manual_link_req manual_refusal_fold_closed_link_req;
static manual_link_view manual_refusal_fold_closed_answer;
static manual_outcome manual_refusal_fold_closed_outcome;
static const char manual_refusal_fold_closed_url[] = "https://posts.sample.example/events/52";

static void manual_refusal_fold_closed_fill(const uint8_t *pub_id) {
    memset(&manual_refusal_fold_closed_event, 0, sizeof manual_refusal_fold_closed_event);
    memcpy(manual_refusal_fold_closed_event.pub_id, pub_id, ASSIST_ID_BYTES);
    manual_refusal_fold_closed_event.closed_utc = 1700000200;
    manual_refusal_fold_closed_event.person = 5;
    manual_refusal_fold_closed_event.channel = 6;
    manual_refusal_fold_closed_event.reason = ASSIST_MANUAL_CLOSE_CANCELLED;
    manual_refusal_fold_closed_head = (ev_head){.kind = ASSIST_MANUAL_CLOSED,
                                                .len = sizeof manual_refusal_fold_closed_event};
}

static void manual_refusal_fold_closed_prepare(void) {
    manual_fx_state_begin(&manual_refusal_fold_closed_state);
    manual_fx_state_mark(&manual_refusal_fold_closed_state);
    manual_fx_fill_id(manual_refusal_fold_closed_pub, 51);
    manual_refusal_fold_closed_fill(manual_refusal_fold_closed_pub);
}

static void manual_refusal_fold_closed_check(ctest_t *test) {
    CHECK(test, manual_fold(&manual_refusal_fold_closed_state.value, &manual_refusal_fold_closed_head,
                            &manual_refusal_fold_closed_event));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_closed_state, 1));
}

static void manual_refusal_fold_closed_open_one(void) {
    manual_fx_spec spec = {.seed = 52, .channel = 6, .due_utc = 1700000000};
    manual_fx_state_begin(&manual_refusal_fold_closed_state);
    (void)manual_fx_open_and_fold(&manual_refusal_fold_closed_state.value, &spec,
                                 manual_refusal_fold_closed_pub);
    manual_fx_state_mark(&manual_refusal_fold_closed_state);
    manual_refusal_fold_closed_fill(manual_refusal_fold_closed_pub);
}

static bool manual_refusal_fold_closed_link_history(void) {
    uint64_t seq = 0;
    bool linked;
    manual_refusal_fold_closed_open_one();
    memset(&manual_refusal_fold_closed_link_req, 0, sizeof manual_refusal_fold_closed_link_req);
    memcpy(manual_refusal_fold_closed_link_req.pub_id, manual_refusal_fold_closed_pub, ASSIST_ID_BYTES);
    manual_refusal_fold_closed_link_req.now_utc = 1700000100;
    manual_refusal_fold_closed_link_req.person = 5;
    manual_refusal_fold_closed_link_req.url = manual_refusal_fold_closed_url;
    manual_refusal_fold_closed_link_req.url_bytes = manual_fx_short(strlen(manual_refusal_fold_closed_url));
    linked = manual_record_link(&manual_refusal_fold_closed_state.value, &manual_refusal_fold_closed_link_req,
                                &manual_refusal_fold_closed_answer, &manual_refusal_fold_closed_outcome);
    manual_fx_fold_outcome(&manual_refusal_fold_closed_state.value, &manual_refusal_fold_closed_outcome, &seq);
    manual_fx_state_mark(&manual_refusal_fold_closed_state);
    return linked;
}

static void t_closed_fold_refuses_channel_out_of_range(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.channel = 0;
    manual_refusal_fold_closed_check(test);
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.channel = 17;
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_zero_person(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.person = 0;
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_reason_out_of_range(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.reason = 0;
    manual_refusal_fold_closed_check(test);
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.reason = 6;
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_zero_pub_id(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    memset(manual_refusal_fold_closed_event.pub_id, 0, ASSIST_ID_BYTES);
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_reserved_nonzero(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_event.reserved[0] = 1;
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_unknown_pub_id(ctest_t *test) {
    manual_refusal_fold_closed_prepare();
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_linked_history(ctest_t *test) {
    CHECK(test, manual_refusal_fold_closed_link_history());
    manual_refusal_fold_closed_check(test);
}

static void t_closed_fold_refuses_channel_mismatch(ctest_t *test) {
    manual_refusal_fold_closed_open_one();
    manual_refusal_fold_closed_event.channel = 7;
    manual_refusal_fold_closed_check(test);
}

CTEST_SUITE("manual_refusal_fold_closed",
            {"closed_fold_refuses_channel_out_of_range", t_closed_fold_refuses_channel_out_of_range},
            {"closed_fold_refuses_zero_person", t_closed_fold_refuses_zero_person},
            {"closed_fold_refuses_reason_out_of_range", t_closed_fold_refuses_reason_out_of_range},
            {"closed_fold_refuses_zero_pub_id", t_closed_fold_refuses_zero_pub_id},
            {"closed_fold_refuses_reserved_nonzero", t_closed_fold_refuses_reserved_nonzero},
            {"closed_fold_refuses_unknown_pub_id", t_closed_fold_refuses_unknown_pub_id},
            {"closed_fold_refuses_linked_history", t_closed_fold_refuses_linked_history},
            {"closed_fold_refuses_channel_mismatch", t_closed_fold_refuses_channel_mismatch})
