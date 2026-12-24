#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

enum {
    LOOK_NOT_READ = 9
};

static const char look_ours[] =
    "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Winter show tonight\",\"created_time\":\"2026-01-31T20:00:05+0000\"}]}";
static const char look_older[] =
    "{\"data\":[{\"id\":\"100000000001_111\",\"message\":\"Winter show tonight\",\"created_time\":\"2026-01-31T19:59:59+0000\"}]}";
static const char look_nothing[] = "{\"data\":[]}";
static const uint8_t look_pub[CHANNELS_ID_BYTES] = {0xAAu};

static posting_content_view look_view;
static channels_done_arg look_done;

static void look_open(ctest_t *test, int64_t from_utc) {
    memset(&look_view, 0, sizeof look_view);
    look_view.pub_id[0] = 0xAAu;
    look_view.revision = 1u;
    look_view.channel = FACEBOOK_CHANNEL_SLOT;
    look_view.approved = 1u;
    look_view.text = core_str_from_cstr("Winter show tonight");
    CHECK(test, bench_open());
    bench_set_content(&look_view);
    bench_send_started(look_pub, from_utc);
}

static void look_known(uint32_t slot, uint8_t pub, const char *remote_id) {
    posting_content_pub *row = &bench_content()->pubs[slot];
    size_t length = strlen(remote_id);
    row->used = 1u;
    row->pub_id[0] = pub;
    memcpy(&row->remote_id_bytes, &length, sizeof row->remote_id_bytes);
    memcpy(row->remote_id, remote_id, length);
}

static uint8_t look_verdict(ctest_t *test, const char *body) {
    outcall_go go_event = {.starts = 1u, .call = 12u, .service = FACEBOOK_SERVICE, .operation = CHANNELS_OP_CHECK,
                           .budget_ms = 10000u, .attempt = 1u};
    channels_call_arg arg = {.revision = 1u, .channel = FACEBOOK_CHANNEL_SLOT, .step = CHANNELS_STEP_SINGLE};
    outcall_answered answered = {.status = 200u, .exchanged = 1u};
    outcall_result result;
    channels_done_arg done;
    ev_head head;
    const unsigned char *payload = NULL;
    arg.pub_id[0] = 0xAAu;
    memcpy(go_event.arg, &arg, sizeof arg);
    CHECK(test, bench_step_go(&go_event, &answered.go_seq));
    answered.body_bytes = (uint32_t)strlen(body);
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr(body)));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    if (!bench_out_at(0, &head, &payload)) return LOOK_NOT_READ;
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    look_done = done;
    return result.outcome == OUTCALL_OUTCOME_OK ? done.check_verdict : LOOK_NOT_READ;
}

static void t_facebook_look_counts_from_the_send(ctest_t *test) {
    look_open(test, (int64_t)BENCH_TIME_S - 3600);
    CHECK_EQ_U64(test, look_verdict(test, look_ours), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, look_verdict(test, look_older), CHANNELS_CHECK_PRESENT);
    look_open(test, BENCH_TIME_S);
    CHECK_EQ_U64(test, look_verdict(test, look_older), CHANNELS_CHECK_ABSENT);
}

static void t_facebook_look_without_a_start_is_unsure(ctest_t *test) {
    look_open(test, 0);
    CHECK_EQ_U64(test, look_verdict(test, look_ours), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, look_verdict(test, look_nothing), CHANNELS_CHECK_UNSURE);
}

static void t_facebook_look_goes_by_name_when_it_is_known(ctest_t *test) {
    look_open(test, 0);
    look_known(0u, 0xAAu, "100000000001_111");
    CHECK_EQ_U64(test, look_verdict(test, look_older), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, look_verdict(test, look_ours), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, look_verdict(test, look_nothing), CHANNELS_CHECK_ABSENT);
}

static void t_facebook_look_leaves_the_post_of_another_publication(ctest_t *test) {
    look_open(test, BENCH_TIME_S);
    look_known(7u, 0xABu, "100000000001_222");
    CHECK_EQ_U64(test, look_verdict(test, look_ours), CHANNELS_CHECK_ABSENT);
}

static void t_facebook_look_at_a_full_page_is_not_absent(ctest_t *test) {
    static char body[1024];
    size_t used = strlen("{\"data\":[");
    memcpy(body, "{\"data\":[", used);
    look_open(test, 0);
    look_known(0u, 0xAAu, "100000000001_999");
    for (uint32_t row = 0; row < 10u; row++) {
        static const char one[] = "{\"id\":\"100000000001_222\"},";
        memcpy(body + used, one, sizeof one - 1u);
        used += sizeof one - 1u;
        memcpy(body + used - 1u, "]}", sizeof "]}");
        CHECK_EQ_U64(test, look_verdict(test, body), row < 9u ? CHANNELS_CHECK_ABSENT : CHANNELS_CHECK_UNSURE);
        body[used - 1u] = ',';
    }
}

static const char look_two[] =
    "{\"data\":[{\"id\":\"100000000001_333\",\"message\":\"Winter show tonight\",\"created_time\":\"2026-01-31T20:03:00+0000\"},"
    "{\"id\":\"100000000001_222\",\"message\":\"Winter show tonight\",\"created_time\":\"2026-01-31T20:00:05+0000\"}]}";

static void t_facebook_look_at_two_that_fit_is_unsure(ctest_t *test) {
    look_open(test, BENCH_TIME_S);
    CHECK_EQ_U64(test, look_verdict(test, look_two), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, look_done.remote_id_bytes, 0);
}

static void t_facebook_look_at_two_takes_the_one_known_by_name(ctest_t *test) {
    look_open(test, BENCH_TIME_S);
    look_known(0u, 0xAAu, "100000000001_222");
    CHECK_EQ_U64(test, look_verdict(test, look_two), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_MEM(test, look_done.remote_id, look_done.remote_id_bytes, "100000000001_222", 16);
}

static void t_facebook_look_at_two_leaves_the_one_of_another_publication(ctest_t *test) {
    look_open(test, BENCH_TIME_S);
    look_known(7u, 0xABu, "100000000001_333");
    CHECK_EQ_U64(test, look_verdict(test, look_two), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_MEM(test, look_done.remote_id, look_done.remote_id_bytes, "100000000001_222", 16);
}

static uint8_t look_verdict_of_ten(ctest_t *test, const char *last_utc) {
    static char body[1536];
    size_t used = strlen("{\"data\":[");
    memcpy(body, "{\"data\":[", used);
    for (unsigned row = 0; row < 10u; row++) {
        used += (size_t)snprintf(body + used, sizeof body - used,
                                 "%s{\"id\":\"100000000001_%u\",\"message\":\"%s\",\"created_time\":\"%s+0000\"}", row == 0 ? "" : ",",
                                 500u + row, row == 4u ? "Winter show tonight" : "Another text", row == 9u ? last_utc : "2026-01-31T20:03:00");
    }
    memcpy(body + used, "]}", sizeof "]}");
    return look_verdict(test, body);
}

static void t_facebook_look_at_a_full_page_with_one_that_fits_is_unsure(ctest_t *test) {
    look_open(test, BENCH_TIME_S);
    CHECK_EQ_U64(test, look_verdict_of_ten(test, "2026-01-31T20:03:00"), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, look_done.remote_id_bytes, 0);
    CHECK_EQ_U64(test, look_verdict_of_ten(test, "2026-01-30T20:03:00"), CHANNELS_CHECK_UNSURE);
}

CTEST_SUITE("facebook_look",
            {"at_two_that_fit_is_unsure", t_facebook_look_at_two_that_fit_is_unsure},
            {"at_two_takes_the_one_known_by_name", t_facebook_look_at_two_takes_the_one_known_by_name},
            {"at_two_leaves_the_one_of_another_publication", t_facebook_look_at_two_leaves_the_one_of_another_publication},
            {"at_a_full_page_with_one_that_fits_is_unsure", t_facebook_look_at_a_full_page_with_one_that_fits_is_unsure},
            {"counts_from_the_send", t_facebook_look_counts_from_the_send},
            {"without_a_start_is_unsure", t_facebook_look_without_a_start_is_unsure},
            {"goes_by_name_when_it_is_known", t_facebook_look_goes_by_name_when_it_is_known},
            {"leaves_the_post_of_another_publication", t_facebook_look_leaves_the_post_of_another_publication},
            {"at_a_full_page_is_not_absent", t_facebook_look_at_a_full_page_is_not_absent})
