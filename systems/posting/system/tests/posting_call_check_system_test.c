#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    CHECK_SOON = POSTING_BENCH_START_UTC + 50,
    CHECK_TWO_STEPS = 8 | 32,
    CHECK_PHOTO_NET = 5,
    CHECK_PLACES = 7,
    CHECK_ANSWERS = 5,
    CHECK_ONE_CALL = 4
};

typedef enum check_change {
    CHECK_NOTHING = 0,
    CHECK_CANCELLED = 1,
    CHECK_MOVED = 2,
    CHECK_REMOVED = 3,
    CHECK_WITHDRAWN = 4,
    CHECK_CHANGES = 5
} check_change;

typedef enum check_way {
    CHECK_AT_ONCE = 0,
    CHECK_AFTER_RESTART = 1,
    CHECK_AFTER_SWITCH_ON = 2,
    CHECK_WAYS = 3
} check_way;

typedef struct check_place {
    const char *answers[CHECK_ANSWERS];
    const char *last_call;
    uint8_t channel;
    uint8_t pictures;
    uint8_t is_story;
    uint8_t steps;
    uint8_t flags;
    uint8_t reserved[3];
} check_place;

static const char CHECK_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";

static const check_place CHECK_TABLE[CHECK_PLACES] = {
    {.channel = 1, .pictures = 1, .last_call = "/sendPhoto"},
    {.channel = 2, .pictures = 1, .last_call = "poster.jpg"},
    {.channel = 3, .pictures = 1, .last_call = "/localPosts"},
    {.channel = 4, .pictures = 1, .last_call = "/photos"},
    {.channel = 5, .pictures = 1, .steps = 2, .flags = CHECK_TWO_STEPS, .answers = {CHECK_QUOTA, "{\"id\":\"ctr_1\"}"},
     .last_call = "media_publish"},
    {.channel = 5, .pictures = 1, .is_story = 1, .steps = 2, .flags = CHECK_TWO_STEPS,
     .answers = {CHECK_QUOTA, "{\"id\":\"ctr_1\"}"}, .last_call = "media_publish"},
    {.channel = 5, .pictures = 3, .steps = 5, .flags = CHECK_TWO_STEPS, .last_call = "media_publish",
     .answers = {CHECK_QUOTA, "{\"id\":\"ctr_1\"}", "{\"id\":\"ctr_2\"}", "{\"id\":\"ctr_3\"}", "{\"id\":\"ctr_4\"}"}}
};

static uint32_t check_stop_after(ctest_t *test, const check_place *place, uint8_t steps) {
    approval_kit_open(test, place->channel, place->flags);
    if (place->is_story != 0) {
        CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 1, place->channel, "en"), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 1, place->channel, 1), EVSTEP_DONE);
    }
    approval_kit_schedule_pictures(test, place->channel, place->pictures, CHECK_SOON);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    for (uint8_t step = 0; step < steps; step++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        approval_kit_answer(test, place->answers[step]);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), steps);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), place->last_call));
    return approval_kit_calls();
}

static void check_make_change(ctest_t *test, check_change change) {
    if (change == CHECK_CANCELLED) approval_kit_event(test, APPROVAL_KIT_START, 3);
    if (change == CHECK_MOVED) approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    if (change == CHECK_REMOVED) approval_kit_remove_event(test);
    if (change == CHECK_WITHDRAWN) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
}

static void check_change_on_the_way(ctest_t *test, uint8_t channel, check_change change, check_way way) {
    uint32_t before = approval_kit_calls();
    if (way == CHECK_AFTER_SWITCH_ON) {
        CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), channel, 0), EVSTEP_DONE);
    }
    check_make_change(test, change);
    if (way == CHECK_AFTER_RESTART) approval_kit_restart(test);
    if (way != CHECK_AFTER_SWITCH_ON) return;
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), channel, 1), EVSTEP_DONE);
}

static uint32_t check_harmless_question(ctest_t *test, const check_place *place) {
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "content_publishing_limit"));
    approval_kit_answer(test, place->answers[0]);
    approval_kit_run_to_call(test);
    return 1;
}

static void check_nothing_more(ctest_t *test, const check_place *place, uint8_t steps, uint32_t before) {
    approval_kit_run_to_call(test);
    if (steps == 0 && place->steps != 0) before = check_harmless_question(test, place);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), place->last_call));
}

static void check_one_more(ctest_t *test, const check_place *place, uint8_t steps, uint32_t before) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), place->last_call) == (steps == place->steps));
}

static void check_one_way(ctest_t *test, check_change change, check_way way) {
    for (uint8_t place = 0; place < CHECK_PLACES; place++) {
        for (uint8_t steps = 0; steps <= CHECK_TABLE[place].steps; steps++) {
            uint32_t before = check_stop_after(test, &CHECK_TABLE[place], steps);
            check_change_on_the_way(test, CHECK_TABLE[place].channel, change, way);
            if (change == CHECK_NOTHING) check_one_more(test, &CHECK_TABLE[place], steps, before);
            if (change != CHECK_NOTHING) check_nothing_more(test, &CHECK_TABLE[place], steps, before);
        }
    }
}

static void t_every_call_goes_out_while_nothing_changed(ctest_t *test) {
    for (check_way way = CHECK_AT_ONCE; way < CHECK_WAYS; way++) check_one_way(test, CHECK_NOTHING, way);
}

static void t_no_call_follows_a_change_at_any_step(ctest_t *test) {
    for (check_change change = CHECK_CANCELLED; change < CHECK_CHANGES; change++) check_one_way(test, change, CHECK_AT_ONCE);
}

static void t_no_call_follows_a_change_and_a_restart(ctest_t *test) {
    for (check_change change = CHECK_CANCELLED; change < CHECK_CHANGES; change++) {
        check_one_way(test, change, CHECK_AFTER_RESTART);
    }
}

static void t_no_call_follows_a_change_while_switched_off(ctest_t *test) {
    for (check_change change = CHECK_CANCELLED; change < CHECK_CHANGES; change++) {
        check_one_way(test, change, CHECK_AFTER_SWITCH_ON);
    }
}

static void check_repeat(ctest_t *test, const check_place *place, uint16_t operation) {
    for (check_change change = CHECK_NOTHING; change < CHECK_CHANGES; change++) {
        uint32_t before = check_stop_after(test, place, place->steps);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
        check_make_change(test, change);
        CHECK(test, approval_kit_repeat_call(operation));
        CHECK_EQ_U64(test, approval_kit_calls(), change == CHECK_NOTHING ? before + 2u : before + 1u);
    }
}

static void t_the_channel_itself_checks_every_call(ctest_t *test) {
    for (uint8_t place = 0; place < CHECK_PLACES; place++) {
        check_repeat(test, &CHECK_TABLE[place], place < CHECK_ONE_CALL ? CHANNELS_OP_SEND : CHANNELS_OP_PUBLISH_STEP);
    }
}

CTEST_SUITE("posting_call_check_system",
            {"every_call_goes_out_while_nothing_changed", t_every_call_goes_out_while_nothing_changed},
            {"no_call_follows_a_change_at_any_step", t_no_call_follows_a_change_at_any_step},
            {"no_call_follows_a_change_and_a_restart", t_no_call_follows_a_change_and_a_restart},
            {"no_call_follows_a_change_while_switched_off", t_no_call_follows_a_change_while_switched_off},
            {"the_channel_itself_checks_every_call", t_the_channel_itself_checks_every_call})
