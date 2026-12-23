#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static void follow_person_open(ctest_t *test, uint8_t origin) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_id(post_id, 0x10u, 1u);
    pub_follow_bench_id(event_id, 0x20u, 1u);
    pub_follow_bench_id(pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, event_id, 1u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-old");
    pub_follow_bench_seed_draft(event_id, "Changed body");
    pub_follow_bench_posts()->entries[0].origin = origin;
}

static uint32_t follow_person_change(ctest_t *test, uint8_t reason) {
    editorial_pub_attention attention = {.revision = 1u, .channel = 1u, .reason = reason};
    pub_follow_bench_id(attention.pub_id, 0x30u, 1u);
    pub_follow_bench_id(attention.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    return pub_follow_bench_outputs();
}

static void t_follow_person_text_is_never_replaced(ctest_t *test) {
    static const uint8_t reasons[] = {EDITORIAL_ATTENTION_EVENT_CHANGED, EDITORIAL_ATTENTION_ADDRESS_CHANGED};
    editorial_post_stale stale = {0};
    const unsigned char *payload = NULL;
    ev_head head = {0};
    for (size_t index = 0; index < sizeof reasons; index++) {
        follow_person_open(test, EDITORIAL_ORIGIN_PERSON);
        CHECK_EQ_U64(test, follow_person_change(test, reasons[index]), 1u);
        CHECK(test, pub_follow_bench_output(0u, &head, &payload));
        CHECK_EQ_U64(test, head.kind, EDITORIAL_POST_STALE);
        if (payload == NULL || head.kind != EDITORIAL_POST_STALE) return;
        memcpy(&stale, payload, sizeof stale);
        CHECK_EQ_U64(test, stale.revision, 1u);
        CHECK_EQ_U64(test, stale.reason, EDITORIAL_STALE_EVENT_CHANGED);
    }
}

static void t_follow_person_leaves_the_systems_text_as_before(ctest_t *test) {
    follow_person_open(test, EDITORIAL_ORIGIN_SYSTEM);
    CHECK_EQ_U64(test, follow_person_change(test, EDITORIAL_ATTENTION_EVENT_CHANGED), 2u);
}

static void t_follow_person_a_stale_text_gets_only_the_new_version(ctest_t *test) {
    static const uint8_t origins[] = {EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_ORIGIN_PERSON};
    const unsigned char *payload = NULL;
    ev_head head = {0};
    for (size_t index = 0; index < sizeof origins; index++) {
        bool by_system = origins[index] == EDITORIAL_ORIGIN_SYSTEM;
        follow_person_open(test, origins[index]);
        pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_STALE_STATE;
        CHECK_EQ_U64(test, follow_person_change(test, EDITORIAL_ATTENTION_EVENT_CHANGED), by_system ? 1u : 0u);
        if (by_system) CHECK(test, pub_follow_bench_output(0u, &head, &payload) && head.kind == EDITORIAL_EDIT_WANTED);
    }
}

CTEST_SUITE("pub_follow_person",
            {"text_is_never_replaced", t_follow_person_text_is_never_replaced},
            {"leaves_the_systems_text_as_before", t_follow_person_leaves_the_systems_text_as_before},
            {"a_stale_text_gets_only_the_new_version", t_follow_person_a_stale_text_gets_only_the_new_version})
