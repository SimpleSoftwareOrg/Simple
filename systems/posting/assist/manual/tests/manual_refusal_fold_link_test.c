#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_fold_link_state;
static assist_manual_link_recorded manual_refusal_fold_link_event;
static unsigned char manual_refusal_fold_link_payload[32 + ASSIST_URL_MAX];
static ev_head manual_refusal_fold_link_head;
static uint8_t manual_refusal_fold_link_pub[ASSIST_ID_BYTES];
static manual_close_req manual_refusal_fold_link_close_req;
static manual_outcome manual_refusal_fold_link_outcome;
static const char manual_refusal_fold_link_good_url[] = "https://posts.sample.example/events/42";

static void manual_refusal_fold_link_fill(const uint8_t *pub_id, const char *url) {
    size_t url_len = strlen(url);
    memset(&manual_refusal_fold_link_event, 0, sizeof manual_refusal_fold_link_event);
    memcpy(manual_refusal_fold_link_event.pub_id, pub_id, ASSIST_ID_BYTES);
    manual_refusal_fold_link_event.recorded_utc = 1700000100;
    manual_refusal_fold_link_event.person = 5;
    manual_refusal_fold_link_event.url_bytes = manual_fx_short(url_len);
    manual_refusal_fold_link_event.channel = 6;
    memset(manual_refusal_fold_link_payload, 0, sizeof manual_refusal_fold_link_payload);
    memcpy(manual_refusal_fold_link_payload, &manual_refusal_fold_link_event,
           sizeof manual_refusal_fold_link_event);
    memcpy(manual_refusal_fold_link_payload + sizeof manual_refusal_fold_link_event, url, url_len);
    manual_refusal_fold_link_head = (ev_head){.kind = ASSIST_MANUAL_LINK_RECORDED,
                                              .len = manual_fx_word(sizeof manual_refusal_fold_link_event + url_len)};
}

static void manual_refusal_fold_link_prepare(void) {
    manual_fx_state_begin(&manual_refusal_fold_link_state);
    manual_fx_state_mark(&manual_refusal_fold_link_state);
    manual_fx_fill_id(manual_refusal_fold_link_pub, 41);
    manual_refusal_fold_link_fill(manual_refusal_fold_link_pub, manual_refusal_fold_link_good_url);
}

static void manual_refusal_fold_link_check(ctest_t *test) {
    memcpy(manual_refusal_fold_link_payload, &manual_refusal_fold_link_event,
           sizeof manual_refusal_fold_link_event);
    CHECK(test, manual_fold(&manual_refusal_fold_link_state.value, &manual_refusal_fold_link_head,
                            manual_refusal_fold_link_payload));
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_fold_link_state, 1));
}

static void manual_refusal_fold_link_open_one(void) {
    manual_fx_spec spec = {.seed = 42, .channel = 6, .due_utc = 1700000000};
    manual_fx_state_begin(&manual_refusal_fold_link_state);
    (void)manual_fx_open_and_fold(&manual_refusal_fold_link_state.value, &spec,
                                 manual_refusal_fold_link_pub);
    manual_fx_state_mark(&manual_refusal_fold_link_state);
    manual_refusal_fold_link_fill(manual_refusal_fold_link_pub, manual_refusal_fold_link_good_url);
}

static void manual_refusal_fold_link_close_history(void) {
    uint64_t seq = 0;
    manual_refusal_fold_link_open_one();
    memset(&manual_refusal_fold_link_close_req, 0, sizeof manual_refusal_fold_link_close_req);
    memcpy(manual_refusal_fold_link_close_req.pub_id, manual_refusal_fold_link_pub, ASSIST_ID_BYTES);
    manual_refusal_fold_link_close_req.now_utc = 1700000200;
    manual_refusal_fold_link_close_req.person = 5;
    manual_refusal_fold_link_close_req.close_reason = ASSIST_MANUAL_CLOSE_CANCELLED;
    (void)manual_close_unposted(&manual_refusal_fold_link_state.value,
                                &manual_refusal_fold_link_close_req, &manual_refusal_fold_link_outcome);
    manual_fx_fold_outcome(&manual_refusal_fold_link_state.value, &manual_refusal_fold_link_outcome, &seq);
    manual_fx_state_mark(&manual_refusal_fold_link_state);
}

static void t_link_fold_refuses_channel_out_of_range(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.channel = 0;
    manual_refusal_fold_link_check(test);
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.channel = 17;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_zero_person(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.person = 0;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_reserved_nonzero(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.reserved = 1;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_zero_pub_id(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    memset(manual_refusal_fold_link_event.pub_id, 0, ASSIST_ID_BYTES);
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_zero_url_bytes(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.url_bytes = 0;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_url_bytes_above_512(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_event.url_bytes = 513;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_tail_length_mismatch(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_head.len = sizeof manual_refusal_fold_link_event;
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_invalid_url_tail(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_fill(manual_refusal_fold_link_pub, "https://");
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_unknown_pub_id(ctest_t *test) {
    manual_refusal_fold_link_prepare();
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_closed_history(ctest_t *test) {
    manual_refusal_fold_link_close_history();
    manual_refusal_fold_link_check(test);
}

static void t_link_fold_refuses_channel_mismatch(ctest_t *test) {
    manual_refusal_fold_link_open_one();
    manual_refusal_fold_link_event.channel = 7;
    manual_refusal_fold_link_check(test);
}

CTEST_SUITE("manual_refusal_fold_link",
            {"link_fold_refuses_channel_out_of_range", t_link_fold_refuses_channel_out_of_range},
            {"link_fold_refuses_zero_person", t_link_fold_refuses_zero_person},
            {"link_fold_refuses_reserved_nonzero", t_link_fold_refuses_reserved_nonzero},
            {"link_fold_refuses_zero_pub_id", t_link_fold_refuses_zero_pub_id},
            {"link_fold_refuses_zero_url_bytes", t_link_fold_refuses_zero_url_bytes},
            {"link_fold_refuses_url_bytes_above_512", t_link_fold_refuses_url_bytes_above_512},
            {"link_fold_refuses_tail_length_mismatch", t_link_fold_refuses_tail_length_mismatch},
            {"link_fold_refuses_invalid_url_tail", t_link_fold_refuses_invalid_url_tail},
            {"link_fold_refuses_unknown_pub_id", t_link_fold_refuses_unknown_pub_id},
            {"link_fold_refuses_closed_history", t_link_fold_refuses_closed_history},
            {"link_fold_refuses_channel_mismatch", t_link_fold_refuses_channel_mismatch})
