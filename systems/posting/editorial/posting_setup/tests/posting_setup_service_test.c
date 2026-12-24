#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

enum { SERVICE_TOOL = 11, SERVICE_CHANNEL = 1, SERVICE_BOT = 1, SERVICE_GOOGLE = 3, SERVICE_START = 1900000000, SERVICE_ARGS = 256,
       SERVICE_REASON_BUSY = 10 };

typedef struct service_change {
    uint8_t has_desc;
    uint8_t mode;
    uint8_t service;
    uint8_t enabled;
    uint8_t refused;
    uint8_t reserved[3];
} service_change;

typedef struct service_post {
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t is_busy;
    uint8_t reserved[5];
} service_post;

static posting_setup_bench service_bench;

static const service_change SERVICE_CHANGES[] = {
    {.has_desc = 1, .mode = EDITORIAL_MODE_API, .service = SERVICE_GOOGLE, .enabled = 1, .refused = 1},
    {.has_desc = 1, .mode = EDITORIAL_MODE_MANUAL, .service = 0, .enabled = 1, .refused = 1},
    {.has_desc = 1, .mode = EDITORIAL_MODE_API, .service = SERVICE_BOT, .enabled = 1},
    {.has_desc = 1, .mode = EDITORIAL_MODE_API, .service = SERVICE_BOT, .enabled = 0},
    {.has_desc = 0, .mode = EDITORIAL_MODE_API, .service = SERVICE_GOOGLE, .enabled = 1}
};

static const service_post SERVICE_POSTS[] = {
    {.post_state = EDITORIAL_POST_APPROVED_STATE},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_DUE_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_IN_FLIGHT_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_UNKNOWN_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_WITHDRAWN_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE, .is_busy = 1},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_FAILED_STATE}
};

static void service_open(ctest_t *test, const service_post *post, uint8_t has_desc) {
    static const char *const owner[1] = {"owner@venue-example.test"};
    posting_content_state *content;
    CHECK(test, posting_setup_bench_open(&service_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&service_bench, 1u, "Owner", owner[0]), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&service_bench, owner, 1u, 100), EVTEST_OK);
    content = posting_setup_bench_content();
    content->channels[0].has_desc = has_desc;
    content->channels[0].desc = (editorial_channel_desc){.channel = SERVICE_CHANNEL, .mode = EDITORIAL_MODE_API, .service = SERVICE_BOT, .enabled = 1};
    content->posts[0] = (posting_content_post){.post_id = {0xAB}, .event_id = {7}, .event_start_utc = SERVICE_START, .revision = 1,
                                               .channel = SERVICE_CHANNEL, .state = post->post_state, .used = 1};
    content->pubs[0] = (posting_content_pub){.pub_id = {5}, .post_id = {0xAB}, .due_utc = 1, .revision = 1, .channel = SERVICE_CHANNEL,
                                             .mode = EDITORIAL_MODE_API, .state = post->pub_state, .used = post->pub_state != 0 ? 1 : 0};
}

static void service_ask(ctest_t *test, const service_change *change) {
    char args[SERVICE_ARGS];
    posting_setup_bench_call call = {.tool = SERVICE_TOOL, .caller = 1u, .person = 1u, .args = args};
    (void)snprintf(args, sizeof args, "{\"channel\":1,\"mode\":%u,\"outcome_class\":0,\"service\":%u,\"enabled\":%s,\"langs\":[\"en\"],\"name\":\"main\"}",
                   change->mode, change->service, change->enabled != 0 ? "true" : "false");
    CHECK_EQ_I64(test, posting_setup_bench_ask(&service_bench, &call), EVTEST_OK);
}

static void service_expect(ctest_t *test, bool is_refused) {
    editorial_setup_audited audit;
    CHECK_EQ_U64(test, posting_setup_bench_count(&service_bench, EDITORIAL_CHANNEL_DESC), is_refused ? 0u : 1u);
    CHECK_EQ_U64(test, service_bench.reply_error, is_refused ? 1u : 0u);
    CHECK(test, (strstr(service_bench.reply_text, "A channel keeps its service while posts of it are under way. 1 ") != NULL) == is_refused);
    CHECK(test, (strstr(service_bench.reply_text, "call show with post_id=ab000000000000000000000000000000.\n") != NULL) == is_refused);
    CHECK(test, posting_setup_bench_audit(&service_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, is_refused ? EDITORIAL_SETUP_OUTCOME_REFUSED : EDITORIAL_SETUP_OUTCOME_ALLOWED);
    CHECK_EQ_U64(test, audit.reason, is_refused ? SERVICE_REASON_BUSY : 0u);
}

static void t_every_change_while_a_post_is_sent(ctest_t *test) {
    const service_post flying = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_IN_FLIGHT_STATE};
    for (size_t index = 0; index < sizeof SERVICE_CHANGES / sizeof SERVICE_CHANGES[0]; index++) {
        service_open(test, &flying, SERVICE_CHANGES[index].has_desc);
        service_ask(test, &SERVICE_CHANGES[index]);
        service_expect(test, SERVICE_CHANGES[index].refused != 0);
    }
}

static void t_every_state_of_a_post_against_another_service(ctest_t *test) {
    for (size_t index = 0; index < sizeof SERVICE_POSTS / sizeof SERVICE_POSTS[0]; index++) {
        service_open(test, &SERVICE_POSTS[index], 1);
        service_ask(test, &SERVICE_CHANGES[0]);
        service_expect(test, SERVICE_POSTS[index].is_busy != 0);
    }
}

CTEST_SUITE("posting_setup_service",
            {"every_change_while_a_post_is_sent", t_every_change_while_a_post_is_sent},
            {"every_state_of_a_post_against_another_service", t_every_state_of_a_post_against_another_service})
