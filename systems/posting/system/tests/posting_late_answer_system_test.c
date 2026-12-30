#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { LATE_SERVICES = 4, LATE_EDITS = 3, LATE_ROUNDS = 10, LATE_DAY_S = 86400, LATE_PUBLISHED = 1,
       LATE_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct late_service {
    const char *online;
    uint8_t channel;
    uint8_t pictures;
    uint8_t number_bytes;
    uint8_t reserved[5];
} late_service;

static const late_service late_services[LATE_SERVICES] = {
    {.online = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", .channel = 1,
     .pictures = 1, .number_bytes = 17},
    {.online = "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", .channel = 3, .pictures = 1,
     .number_bytes = 6},
    {.online = "{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", .channel = 4, .pictures = 1, .number_bytes = 15},
    {.online = "{\"id\":\"100000000001_42\"}", .channel = 4, .pictures = 0, .number_bytes = 15},
};

static const char *const late_edits[LATE_EDITS] = {
    NULL, ",\"text\":\"Come and dance till late\"", ",\"text\":\"Come and dance till late\",\"images\":[\"poster\"]"};

static void late_leaves(ctest_t *test, const late_service *service) {
    approval_kit_open(test, service->channel, LATE_CAN_BOTH);
    approval_kit_schedule_pictures(test, service->channel, service->pictures, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void late_changes(ctest_t *test, const char *edit) {
    approval_kit_event(test, APPROVAL_KIT_START + LATE_DAY_S, LATE_PUBLISHED);
    for (uint32_t round = 0; round < LATE_ROUNDS; round++) approval_kit_run_to_call(test);
    if (edit != NULL) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, edit));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void late_is_online(ctest_t *test, const late_service *service) {
    const publications_record *sent = publications_at(posting_bench_pubs(approval_kit_bench()), 0);
    CHECK_EQ_U64(test, sent->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, sent->remote_id_bytes, service->number_bytes);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("answer was lost"));
    CHECK(test, !approval_kit_says("gave no clear answer"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("may already be online"));
}

static void t_a_live_answer_after_a_new_text_is_live(ctest_t *test) {
    for (uint32_t row = 0; row < LATE_SERVICES * LATE_EDITS; row++) {
        const late_service *service = &late_services[row / LATE_EDITS];
        late_leaves(test, service);
        late_changes(test, late_edits[row % LATE_EDITS]);
        approval_kit_answer(test, service->online);
        late_is_online(test, service);
    }
}

CTEST_SUITE("posting_late_answer", {"a_live_answer_after_a_new_text_is_live", t_a_live_answer_after_a_new_text_is_live})
