#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { SETUP_POST_BYTE = 0x5A, SETUP_CHANNEL = 1 };

typedef struct setup_fact {
    const void *payload;
    uint32_t bytes;
    uint16_t kind;
    uint8_t reserved[2];
} setup_fact;

static const editorial_route_ids_set SETUP_IDS = {.channel = SETUP_CHANNEL};
static const editorial_route_story_set SETUP_STORY = {.channel = SETUP_CHANNEL, .story = 1};
static const editorial_image_base_set SETUP_BASE = {0};
static const editorial_image_form_set SETUP_PREFIX = {.channel = SETUP_CHANNEL};
static const editorial_channel_account SETUP_ACCOUNT = {.channel = SETUP_CHANNEL, .account = EDITORIAL_ACCOUNT_TEST};
static const editorial_rule_zone_set SETUP_ZONE = {.std_offset_s = 7200, .dst_offset_s = 7200};
static const setup_fact SETUP_FACTS[] = {
    {&SETUP_IDS, sizeof SETUP_IDS, EDITORIAL_ROUTE_IDS_SET, {0}},
    {&SETUP_STORY, sizeof SETUP_STORY, EDITORIAL_ROUTE_STORY_SET, {0}},
    {&SETUP_BASE, sizeof SETUP_BASE, EDITORIAL_IMAGE_BASE_SET, {0}},
    {&SETUP_PREFIX, sizeof SETUP_PREFIX, EDITORIAL_IMAGE_FORM_SET, {0}},
    {&SETUP_ACCOUNT, sizeof SETUP_ACCOUNT, EDITORIAL_CHANNEL_ACCOUNT, {0}},
    {&SETUP_ZONE, sizeof SETUP_ZONE, EDITORIAL_RULE_ZONE_SET, {0}},
};

static bool setup_draft(void) {
    editorial_post_drafted post = {.revision = 1, .channel = SETUP_CHANNEL, .brand = 1, .lang = {'e', 'n'},
                                   .event_start_utc = DRAFTING_BENCH_START_UTC + 86400, .origin = EDITORIAL_ORIGIN_SYSTEM};
    drafting_bench_event_id(post.event_id, 1);
    memset(post.post_id, SETUP_POST_BYTE, sizeof post.post_id);
    return drafting_bench_open() && drafting_bench_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post, true) == EVTEST_OK;
}

static bool setup_approve(void) {
    editorial_post_approved approved = {.revision = 1, .person = 7};
    memset(approved.post_id, SETUP_POST_BYTE, sizeof approved.post_id);
    return drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true) == EVTEST_OK;
}

static void setup_step(ctest_t *test, const setup_fact *fact, uint64_t wakes) {
    CHECK_EQ_I64(test, drafting_bench_deliver(fact->kind, fact->payload, fact->bytes), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), wakes);
    CHECK_EQ_U64(test, drafting_bench_total(), wakes);
}

static void t_a_setting_looks_at_approved_posts_at_once(ctest_t *test) {
    for (size_t index = 0; index < sizeof SETUP_FACTS / sizeof SETUP_FACTS[0]; index++) {
        CHECK(test, setup_draft() && setup_approve());
        setup_step(test, &SETUP_FACTS[index], 1);
    }
}

static void t_a_setting_without_an_approved_post_wakes_nobody(ctest_t *test) {
    for (size_t index = 0; index < sizeof SETUP_FACTS / sizeof SETUP_FACTS[0]; index++) {
        CHECK(test, setup_draft());
        setup_step(test, &SETUP_FACTS[index], 0);
    }
}

CTEST_SUITE("drafting_setup",
            {"a_setting_looks_at_approved_posts_at_once", t_a_setting_looks_at_approved_posts_at_once},
            {"a_setting_without_an_approved_post_wakes_nobody", t_a_setting_without_an_approved_post_wakes_nobody})
