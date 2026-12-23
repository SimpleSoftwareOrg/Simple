#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { FOLLOW_FORM_POST = 0x10, FOLLOW_FORM_EVENT = 0x20, FOLLOW_FORM_PUB = 0x30 };

static void follow_form_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = 1u;
}

static void follow_form_open(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    posting_content_state *content = pub_follow_bench_content();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_form_id(post_id, FOLLOW_FORM_POST);
    follow_form_id(event_id, FOLLOW_FORM_EVENT);
    follow_form_id(pub_id, FOLLOW_FORM_PUB);
    pub_follow_bench_seed_post(post_id, event_id, 1u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-old");
    pub_follow_bench_seed_draft(event_id, "Changed body");
    memcpy(&content->zone, &zone, sizeof content->zone);
    content->has_zone = 1u;
    content->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                                    .used = 1u, .lang = {'e', 'n'}};
    content->places.forms[0] = (posting_route_form){.route_id = 1u, .channel = 1u, .enabled = 1u,
                                                    .parts = EDITORIAL_FORM_PART_DATE | EDITORIAL_FORM_PART_FULL};
}

static uint32_t follow_form_change(ctest_t *test) {
    editorial_pub_attention attention = {.revision = 1u, .channel = 1u, .reason = EDITORIAL_ATTENTION_EVENT_CHANGED};
    follow_form_id(attention.pub_id, FOLLOW_FORM_PUB);
    follow_form_id(attention.post_id, FOLLOW_FORM_POST);
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    return pub_follow_bench_outputs();
}

static void t_the_edit_of_a_live_post_has_the_routes_form(ctest_t *test) {
    static const char expected[] = "15.01 | 12:00\n\nChanged body";
    editorial_draft_wanted request = {0};
    const unsigned char *payload = NULL;
    ev_head head = {0};
    follow_form_open(test);
    CHECK_EQ_U64(test, follow_form_change(test), 2u);
    CHECK(test, pub_follow_bench_output(1u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_EDIT_WANTED);
    if (payload == NULL || head.kind != EDITORIAL_EDIT_WANTED) return;
    memcpy(&request, payload, sizeof request);
    CHECK_EQ_U64(test, request.revision, 2u);
    CHECK_EQ_MEM(test, payload + sizeof request, request.text_bytes, expected, sizeof expected - 1u);
}

static void t_a_text_that_cannot_be_built_edits_nothing(ctest_t *test) {
    const unsigned char *payload = NULL;
    ev_head head = {0};
    follow_form_open(test);
    pub_follow_bench_content()->has_zone = 0;
    CHECK_EQ_U64(test, follow_form_change(test), 1u);
    CHECK(test, pub_follow_bench_output(0u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_POST_STALE);
}

CTEST_SUITE("pub_follow_form",
            {"the_edit_of_a_live_post_has_the_routes_form", t_the_edit_of_a_live_post_has_the_routes_form},
            {"a_text_that_cannot_be_built_edits_nothing", t_a_text_that_cannot_be_built_edits_nothing})
