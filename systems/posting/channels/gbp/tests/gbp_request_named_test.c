#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static gbp_bench_sent named_sent;

static bool named_go(uint16_t operation, const char *ref) {
    gbp_request_call call = gbp_bench_call_of(operation, 0);
    channels_call_arg arg;
    size_t length = strlen(ref);
    ev_head head;
    const unsigned char *payload = NULL;
    memset(&arg, 0, sizeof arg);
    memcpy(&arg.ref_bytes, &length, sizeof arg.ref_bytes);
    memcpy(arg.ref, ref, length);
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    gbp_bench_fill_pub(&call.outgoing);
    if (gbp_bench_step_go(&call.outgoing) != EVTEST_OK || !gbp_bench_output(0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_REQUEST) return false;
    memcpy(&named_sent.fixed, payload, sizeof named_sent.fixed);
    if (!gbp_bench_parts_of(&named_sent.fixed, payload + sizeof named_sent.fixed,
                            head.len - (uint32_t)sizeof named_sent.fixed, &named_sent.parts)) return false;
    return gbp_bench_fill_parts(gbp_bench_default_secrets(), &named_sent);
}

static void named_open(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
}

static void t_gbp_named_a_known_post_is_asked_for_by_its_name(ctest_t *test) {
    named_open(test);
    CHECK(test, named_go(CHANNELS_OP_CHECK, "7000000000000000001"));
    CHECK(test, gbp_bench_str_is(named_sent.parts.method, "GET"));
    CHECK(test, gbp_bench_str_is(named_sent.path, "/v4/accounts/100001/locations/200002/localPosts/7000000000000000001"));
    CHECK_EQ_U64(test, named_sent.body.len, 0);
}

static void t_gbp_named_a_cut_name_is_completed_from_the_stored_one(ctest_t *test) {
    named_open(test);
    gbp_bench_known("accounts/1/locations/2/localPosts/9");
    CHECK(test, named_go(CHANNELS_OP_CHECK, "accounts/1/locations/2/localPos"));
    CHECK(test, gbp_bench_str_is(named_sent.path, "/v4/accounts/1/locations/2/localPosts/9"));
    CHECK(test, named_go(CHANNELS_OP_DELETE, "accounts/1/locations/2/localPos"));
    CHECK(test, gbp_bench_str_is(named_sent.path, "/v4/accounts/1/locations/2/localPosts/9"));
    gbp_bench_known("7000000000000000001");
    CHECK(test, !named_go(CHANNELS_OP_CHECK, "accounts/1/locations/2/localPos"));
}

static void t_gbp_named_without_a_name_the_list_is_read(ctest_t *test) {
    named_open(test);
    CHECK(test, named_go(CHANNELS_OP_CHECK, ""));
    CHECK(test, gbp_bench_str_is(named_sent.path, "/v4/accounts/100001/locations/200002/localPosts?pageSize=100"));
}

static void t_gbp_named_an_unsafe_name_is_not_asked_for(ctest_t *test) {
    named_open(test);
    CHECK(test, !named_go(CHANNELS_OP_CHECK, "../x?y=1"));
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), CHANNELS_REFUSE_BAD_ROUTE));
}

CTEST_SUITE("gbp_request_named",
            {"a_known_post_is_asked_for_by_its_name", t_gbp_named_a_known_post_is_asked_for_by_its_name},
            {"a_cut_name_is_completed_from_the_stored_one", t_gbp_named_a_cut_name_is_completed_from_the_stored_one},
            {"without_a_name_the_list_is_read", t_gbp_named_without_a_name_the_list_is_read},
            {"an_unsafe_name_is_not_asked_for", t_gbp_named_an_unsafe_name_is_not_asked_for})
