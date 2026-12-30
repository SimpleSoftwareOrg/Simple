#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { OTHER_PHOTO = 5, OTHER_TURNS = 14, OTHER_TURN_S = 400, OTHER_ROUNDS = 3, OTHER_CHANGES = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE,
       OTHER_SOON = POSTING_BENCH_START_UTC + 50 };

static const char OTHER_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char OTHER_CONTAINER[] = "{\"id\":\"17900000000000001\"}";
static const char OTHER_ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char OTHER_PLACES[] = "17841400000000001-1009998887776";

static void other_places_of_both_services(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + sizeof OTHER_PLACES - 1u];
    const editorial_route_ids_set ids = {.channel = OTHER_PHOTO, .id_count = 2, .kinds = {EDITORIAL_ROUTE_ID_USER, EDITORIAL_ROUTE_ID_CHAT},
                                         .len_0 = 17, .len_1 = 14};
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, OTHER_PLACES, sizeof OTHER_PLACES - 1u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, room, sizeof room), EVSTEP_DONE);
}

static void other_passes(ctest_t *test, uint32_t step_s) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), step_s), EVSTEP_DONE);
}

static void other_runs(ctest_t *test) {
    for (uint32_t round = 0; round < OTHER_ROUNDS; round++) other_passes(test, 1u);
}

static void other_service_takes_the_channel(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = OTHER_PHOTO, .mode = EDITORIAL_MODE_API, .service = CHANNELS_SERVICE_BOT, .flags = OTHER_CHANGES,
                                .image_max = 4, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), OTHER_PHOTO, 1u), EVSTEP_DONE);
}

static void other_container_is_ready(ctest_t *test) {
    approval_kit_open(test, OTHER_PHOTO, 0);
    other_places_of_both_services(test);
    approval_kit_schedule(test, OTHER_PHOTO, OTHER_SOON);
    other_runs(test);
    approval_kit_answer(test, OTHER_QUOTA);
    other_passes(test, 1u);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), OTHER_PHOTO, 0u), EVSTEP_DONE);
    approval_kit_answer(test, OTHER_CONTAINER);
    other_runs(test);
    CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/media_publish"), 0u);
}

static void t_a_ready_container_goes_out_once_by_the_other_service(ctest_t *test) {
    other_container_is_ready(test);
    other_service_takes_the_channel(test);
    other_runs(test);
    CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/sendPhoto"), 1u);
    approval_kit_answer(test, OTHER_ONLINE);
    for (uint32_t turn = 0; turn < OTHER_TURNS; turn++) other_passes(test, OTHER_TURN_S);
    CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/sendPhoto"), 1u);
    CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/media_publish"), 0u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK_EQ_STR(test, approval_kit_says("live") ? "live" : approval_kit_reply(), "live");
}

CTEST_SUITE("posting_other_service",
            {"a_ready_container_goes_out_once_by_the_other_service", t_a_ready_container_goes_out_once_by_the_other_service})
