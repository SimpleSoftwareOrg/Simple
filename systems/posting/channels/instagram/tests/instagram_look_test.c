#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

enum {
    IG_LOOK_START_UTC = 1769889600,
    IG_LOOK_GO = 90
};

static const char ig_look_ours[] =
    "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Concert tonight\",\"timestamp\":\"2026-01-31T20:00:05+0000\"}]}";
static const char ig_look_older[] =
    "{\"data\":[{\"id\":\"med_1\",\"caption\":\"Concert tonight\",\"timestamp\":\"2026-01-31T19:59:59+0000\"}]}";
static const char ig_look_nothing[] = "{\"data\":[]}";
static const uint8_t ig_look_pub[CHANNELS_ID_BYTES] = {0xAAu};

static posting_content_view ig_look_view;
static posting_content_state ig_look_content;
static chan_sends_state ig_look_sends;
static instagram_state ig_look_state;
static bench_host ig_look_host;

static void ig_look_open(int64_t from_utc) {
    memset(&ig_look_content, 0, sizeof ig_look_content);
    memset(&ig_look_sends, 0, sizeof ig_look_sends);
    bench_init_view(&ig_look_view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&ig_look_content, &ig_look_view);
    if (from_utc > 0) chan_sends_kit_from(&ig_look_sends, ig_look_pub, from_utc);
}

static void ig_look_known(uint32_t slot, uint8_t pub, const char *remote_id) {
    posting_content_pub *row = &ig_look_content.pubs[slot];
    size_t length = strlen(remote_id);
    row->used = 1u;
    row->pub_id[0] = pub;
    memcpy(&row->remote_id_bytes, &length, sizeof row->remote_id_bytes);
    memcpy(row->remote_id, remote_id, length);
}

static uint8_t ig_look_verdict(ctest_t *test, const char *body) {
    outcall_go go_event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    outcall_answered answered = bench_make_answered(IG_LOOK_GO, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, IG_LOOK_GO, IG_LOOK_START_UTC + 60);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, IG_LOOK_GO + 1, IG_LOOK_START_UTC + 61);
    outcall_result result;
    channels_done_arg done;
    memset(&ig_look_state, 0, sizeof ig_look_state);
    memset(&ig_look_host, 0, sizeof ig_look_host);
    bench_host_fold(&instagram_2_module, &ig_look_state, &go_head, &go_event);
    ig_look_host.content = &ig_look_content;
    ig_look_host.calls = &ig_look_state.calls;
    ig_look_host.sends = &ig_look_sends;
    ig_look_host.tail = core_str_from_cstr(body);
    answered.body_bytes = (uint32_t)strlen(body);
    CHECK(test, bench_host_run_handler(&ig_look_host, &instagram_2_module, &head, &answered));
    CHECK_EQ_U64(test, ig_look_host.count, 1);
    memcpy(&result, ig_look_host.items[0].bytes, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    memcpy(&done, result.done_arg, sizeof done);
    return done.check_verdict;
}

static void t_instagram_look_counts_from_the_send(ctest_t *test) {
    ig_look_open((int64_t)IG_LOOK_START_UTC - 3600);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_ours), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_older), CHANNELS_CHECK_PRESENT);
    ig_look_open(IG_LOOK_START_UTC);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_older), CHANNELS_CHECK_ABSENT);
}

static void t_instagram_look_without_a_start_is_unsure(ctest_t *test) {
    ig_look_open(0);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_ours), CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_nothing), CHANNELS_CHECK_UNSURE);
}

static void t_instagram_look_goes_by_name_when_it_is_known(ctest_t *test) {
    ig_look_open(0);
    ig_look_known(0u, 0xAAu, "med_1");
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_older), CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_ours), CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_nothing), CHANNELS_CHECK_ABSENT);
}

static void t_instagram_look_leaves_the_post_of_another_publication(ctest_t *test) {
    ig_look_open(IG_LOOK_START_UTC);
    ig_look_known(7u, 0xABu, "med_2");
    CHECK_EQ_U64(test, ig_look_verdict(test, ig_look_ours), CHANNELS_CHECK_ABSENT);
}

static void t_instagram_look_at_a_full_page_is_not_absent(ctest_t *test) {
    static const char one[] = "{\"id\":\"med_2\"},";
    static char body[512] = "{\"data\":[";
    size_t used = strlen("{\"data\":[");
    ig_look_open(0);
    ig_look_known(0u, 0xAAu, "med_9");
    for (uint32_t row = 0; row < 10u; row++) {
        memcpy(body + used, one, sizeof one - 1u);
        used += sizeof one - 1u;
        memcpy(body + used - 1u, "]}", sizeof "]}");
        CHECK_EQ_U64(test, ig_look_verdict(test, body), row < 9u ? CHANNELS_CHECK_ABSENT : CHANNELS_CHECK_UNSURE);
        body[used - 1u] = ',';
    }
}

CTEST_SUITE("instagram_look",
            {"counts_from_the_send", t_instagram_look_counts_from_the_send},
            {"without_a_start_is_unsure", t_instagram_look_without_a_start_is_unsure},
            {"goes_by_name_when_it_is_known", t_instagram_look_goes_by_name_when_it_is_known},
            {"leaves_the_post_of_another_publication", t_instagram_look_leaves_the_post_of_another_publication},
            {"at_a_full_page_is_not_absent", t_instagram_look_at_a_full_page_is_not_absent})
