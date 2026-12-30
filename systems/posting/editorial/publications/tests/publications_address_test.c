#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

static unsigned char publications_address_test_buf[sizeof(channels_address) + EDITORIAL_URL_MAX];

static bool publications_address_test_put(const uint8_t pub_id[EDITORIAL_ID_BYTES], const char *url) {
    channels_address event;
    size_t len = strlen(url);
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(&event.url_bytes, &len, sizeof event.url_bytes);
    event.channel = 1u;
    memcpy(publications_address_test_buf, &event, sizeof event);
    memcpy(publications_address_test_buf + sizeof event, url, len);
    return bench_fold_event(CHANNELS_ADDRESS, publications_address_test_buf, (uint32_t)(sizeof event + len));
}

static bool publications_address_test_ended_live(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    channels_ended event;
    static const char remote[] = "rem-1";
    size_t len = sizeof remote - 1u;
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    event.call = 1u;
    event.operation = CHANNELS_OP_SEND;
    event.attempt = 1u;
    event.channel = 1u;
    event.result = CHANNELS_RESULT_LIVE;
    memcpy(&event.remote_id_bytes, &len, sizeof event.remote_id_bytes);
    memcpy(publications_address_test_buf, &event, sizeof event);
    memcpy(publications_address_test_buf + sizeof event, remote, len);
    return bench_fold_event(CHANNELS_ENDED, publications_address_test_buf, (uint32_t)(sizeof event + len));
}

static void publications_address_test_seed_put(ctest_t *test, uint32_t post_num, const char *url) {
    editorial_pub_due due = bench_make_due(post_num, 1u, 1u, EDITORIAL_MODE_API);
    CHECK(test, bench_seed_to_state(&due, EDITORIAL_PUB_IN_FLIGHT_STATE, 0));
    CHECK(test, publications_address_test_put(due.pub_id, url));
}

static core_str_t publications_address_test_finish(ctest_t *test, uint32_t post_num) {
    editorial_pub_due due = bench_make_due(post_num, 1u, 1u, EDITORIAL_MODE_API);
    clock_tick tick = {.at_s = 10, .missed = 0};
    evtest_event event = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                          .time_us = 1797000010000000};
    const publications_record *record;
    CHECK(test, publications_address_test_ended_live(due.pub_id));
    CHECK_EQ_I64(test, evtest_kit_deliver(publications_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(publications_bench_kit()), EVTEST_OK);
    record = publications_by_id(publications_bench_book(), due.pub_id);
    CHECK(test, record != NULL);
    return publications_url(publications_bench_book(), record);
}

static void publications_address_test_keeps_32(ctest_t *test) {
    static const char url[] = "https://events.example/post/1";
    core_str_t kept;
    CHECK(test, publications_bench_open());
    for (uint32_t index = 1u; index <= 32u; index++) {
        publications_address_test_seed_put(test, index, url);
    }
    kept = publications_address_test_finish(test, 1u);
    CHECK_EQ_U64(test, kept.len, sizeof url - 1u);
    CHECK_EQ_MEM(test, kept.ptr, kept.len, url, sizeof url - 1u);
}

static void publications_address_test_evicts_oldest(ctest_t *test) {
    static const char url[] = "https://events.example/post/1";
    core_str_t evicted;
    core_str_t second;
    core_str_t latest;
    CHECK(test, publications_bench_open());
    for (uint32_t index = 1u; index <= 33u; index++) {
        publications_address_test_seed_put(test, index, url);
    }
    evicted = publications_address_test_finish(test, 1u);
    CHECK_EQ_U64(test, evicted.len, 0u);
    second = publications_address_test_finish(test, 2u);
    CHECK_EQ_U64(test, second.len, sizeof url - 1u);
    CHECK_EQ_MEM(test, second.ptr, second.len, url, sizeof url - 1u);
    latest = publications_address_test_finish(test, 33u);
    CHECK_EQ_U64(test, latest.len, sizeof url - 1u);
    CHECK_EQ_MEM(test, latest.ptr, latest.len, url, sizeof url - 1u);
}

static void publications_address_test_drops_non_https(ctest_t *test) {
    core_str_t stored;
    CHECK(test, publications_bench_open());
    publications_address_test_seed_put(test, 7u, "http://events.example/post/1");
    stored = publications_address_test_finish(test, 7u);
    CHECK_EQ_U64(test, stored.len, 0u);
}

CTEST_SUITE("publications_address",
            {"address_cache_keeps_32_slots", publications_address_test_keeps_32},
            {"address_cache_keeps_latest_and_evicts_oldest", publications_address_test_evicts_oldest},
            {"address_cache_drops_non_https", publications_address_test_drops_non_https})
