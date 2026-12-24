#include "systems/posting/system/tests/posting_composed_kit.h"

enum {
    CHECK_SOON = POSTING_BENCH_START_UTC + 50,
    CHECK_TWO_STEPS = 8 | 32,
    CHECK_PHOTO_NET = 5,
    CHECK_PLACES = 11,
    CHECK_ANSWERS = 5
};

typedef enum check_change {
    CHECK_NOTHING = 0,
    CHECK_CANCELLED = 1,
    CHECK_MOVED = 2,
    CHECK_REMOVED = 3,
    CHECK_WITHDRAWN = 4,
    CHECK_REPLACED = 5,
    CHECK_PLACE_MOVED = 6,
    CHECK_FORM_CHANGED = 7,
    CHECK_BASE_KEEPS_PICTURE = 8,
    CHECK_BASE_LOSES_PICTURE = 9,
    CHECK_PREFIX_CHANGED = 10,
    CHECK_CHANGES = 11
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
    const char *picture;
    uint8_t channel;
    uint8_t pictures;
    uint8_t is_story;
    uint8_t steps;
    uint8_t flags;
    uint8_t is_composed;
    uint8_t reserved[2];
} check_place;

static const char CHECK_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";

static const char CHECK_PICTURE[] = "https://media.example.test/poster/One_1.jpg";
static const char CHECK_PICTURE_IN_A_FORM[] = "https%3A%2F%2Fmedia.example.test%2Fposter%2FOne_1.jpg";
static const char CHECK_OTHER_PICTURE[] = "https://media.example.test/poster/Two_2.jpg";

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
     .answers = {CHECK_QUOTA, "{\"id\":\"ctr_1\"}", "{\"id\":\"ctr_2\"}", "{\"id\":\"ctr_3\"}", "{\"id\":\"ctr_4\"}"}},
    {.channel = 1, .pictures = 1, .is_composed = 1, .picture = CHECK_PICTURE, .last_call = "/sendPhoto"},
    {.channel = 2, .pictures = 1, .is_composed = 1, .picture = CHECK_PICTURE, .last_call = "One_1.jpg"},
    {.channel = 4, .pictures = 1, .is_composed = 1, .picture = CHECK_PICTURE_IN_A_FORM, .last_call = "/photos"},
    {.channel = 5, .pictures = 1, .is_composed = 1, .picture = CHECK_PICTURE_IN_A_FORM, .steps = 2, .flags = CHECK_TWO_STEPS,
     .answers = {CHECK_QUOTA, "{\"id\":\"ctr_1\"}"}, .last_call = "media_publish"}
};

static void check_schedule(ctest_t *test, const check_place *place) {
    if (place->is_composed == 0) {
        approval_kit_schedule_pictures(test, place->channel, place->pictures, CHECK_SOON);
        return;
    }
    composed_kit_draft(test, place->channel);
    CHECK_EQ_I64(test, composed_kit_picture(CHECK_PICTURE), EVSTEP_DONE);
    composed_kit_schedule(test, CHECK_SOON);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 100), EVSTEP_DONE);
}

static uint32_t check_stop_after(ctest_t *test, const check_place *place, uint8_t steps) {
    approval_kit_open(test, place->channel, place->flags);
    if (place->is_story != 0) {
        CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 1, place->channel, "en"), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 1, place->channel, 1), EVSTEP_DONE);
    }
    check_schedule(test, place);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1);
    for (uint8_t step = 0; step < steps; step++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        approval_kit_answer(test, place->answers[step]);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), steps);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), place->last_call));
    return approval_kit_calls();
}

static bool check_stops(const check_place *place, check_change change) {
    if (place->is_composed != 0) return change >= CHECK_WITHDRAWN && change != CHECK_PREFIX_CHANGED;
    return change != CHECK_NOTHING;
}

static void check_replace_picture(ctest_t *test, const check_place *place) {
    const e2e_image_spec rows[] = {{"poster", CHECK_OTHER_PICTURE},
                                   {"wide", "https://media.example.test/wide.jpg"},
                                   {"square", "https://media.example.test/square.jpg"}};
    if (place->is_composed != 0) {
        CHECK_EQ_I64(test, composed_kit_picture(CHECK_OTHER_PICTURE), EVSTEP_DONE);
    } else {
        CHECK_EQ_I64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, rows, place->pictures), EVSTEP_DONE);
    }
}

static void check_change_setup(ctest_t *test, const check_place *place, check_change change) {
    posting_bench *bench = approval_kit_bench();
    if (change == CHECK_PLACE_MOVED) approval_kit_move_place(test);
    if (change == CHECK_FORM_CHANGED && place->is_story != 0) {
        CHECK_EQ_I64(test, e2e_set_route_story(bench, 1, place->channel, 0), EVSTEP_DONE);
    } else if (change == CHECK_FORM_CHANGED) {
        CHECK_EQ_I64(test, e2e_set_route_story(bench, 0, place->channel, 1), EVSTEP_DONE);
    }
    if (change == CHECK_BASE_KEEPS_PICTURE) {
        CHECK_EQ_I64(test, e2e_set_image_base(bench, "https://media.example.test"), EVSTEP_DONE);
    }
    if (change == CHECK_BASE_LOSES_PICTURE) {
        CHECK_EQ_I64(test, e2e_set_image_base(bench, "https://other.example.test/"), EVSTEP_DONE);
    }
    if (change == CHECK_PREFIX_CHANGED) {
        CHECK_EQ_I64(test, e2e_set_image_prefix(bench, place->channel, "as=jpeg/"), EVSTEP_DONE);
    }
}

static void check_make_change(ctest_t *test, const check_place *place, check_change change) {
    if (change == CHECK_CANCELLED) approval_kit_event(test, APPROVAL_KIT_START, 3);
    if (change == CHECK_MOVED) approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    if (change == CHECK_REMOVED) approval_kit_remove_event(test);
    if (change == CHECK_WITHDRAWN) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    if (change == CHECK_REPLACED) check_replace_picture(test, place);
    check_change_setup(test, place, change);
}

static void check_change_on_the_way(ctest_t *test, const check_place *place, check_change change, check_way way) {
    uint32_t before = approval_kit_calls();
    if (way == CHECK_AFTER_SWITCH_ON) {
        CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), place->channel, 0), EVSTEP_DONE);
    }
    check_make_change(test, place, change);
    if (way == CHECK_AFTER_RESTART) approval_kit_restart(test);
    if (way != CHECK_AFTER_SWITCH_ON) return;
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), place->channel, 1), EVSTEP_DONE);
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
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Two_2"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), place->last_call));
}

static void check_one_more(ctest_t *test, const check_place *place, uint8_t steps, uint32_t before) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), place->last_call) == (steps == place->steps));
    if (place->is_composed == 0 || steps != place->steps) return;
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), place->picture));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Two_2"));
}

static void check_one_way(ctest_t *test, check_change change, check_way way) {
    for (uint8_t place = 0; place < CHECK_PLACES; place++) {
        for (uint8_t steps = 0; steps <= CHECK_TABLE[place].steps; steps++) {
            uint32_t before = check_stop_after(test, &CHECK_TABLE[place], steps);
            check_change_on_the_way(test, &CHECK_TABLE[place], change, way);
            if (!check_stops(&CHECK_TABLE[place], change)) check_one_more(test, &CHECK_TABLE[place], steps, before);
            if (check_stops(&CHECK_TABLE[place], change)) check_nothing_more(test, &CHECK_TABLE[place], steps, before);
        }
    }
}

static void t_every_call_goes_out_while_nothing_changed(ctest_t *test) {
    for (check_way way = CHECK_AT_ONCE; way < CHECK_WAYS; way++) check_one_way(test, CHECK_NOTHING, way);
}

static void check_post_changes(ctest_t *test, check_way way) {
    for (check_change change = CHECK_CANCELLED; change < CHECK_PLACE_MOVED; change++) check_one_way(test, change, way);
}

static void check_setup_changes(ctest_t *test, check_way way) {
    for (check_change change = CHECK_PLACE_MOVED; change < CHECK_CHANGES; change++) check_one_way(test, change, way);
}

static void t_no_call_follows_a_change_of_the_post_at_any_step(ctest_t *test) {
    check_post_changes(test, CHECK_AT_ONCE);
}

static void t_no_call_follows_a_change_of_the_setup_at_any_step(ctest_t *test) {
    check_setup_changes(test, CHECK_AT_ONCE);
}

static void t_no_call_follows_a_change_of_the_post_and_a_restart(ctest_t *test) {
    check_post_changes(test, CHECK_AFTER_RESTART);
}

static void t_no_call_follows_a_change_of_the_setup_and_a_restart(ctest_t *test) {
    check_setup_changes(test, CHECK_AFTER_RESTART);
}

static void t_no_call_follows_a_change_of_the_post_while_switched_off(ctest_t *test) {
    check_post_changes(test, CHECK_AFTER_SWITCH_ON);
}

static void t_no_call_follows_a_change_of_the_setup_while_switched_off(ctest_t *test) {
    check_setup_changes(test, CHECK_AFTER_SWITCH_ON);
}

static void check_repeat(ctest_t *test, const check_place *place, uint16_t operation) {
    for (check_change change = CHECK_NOTHING; change < CHECK_CHANGES; change++) {
        uint32_t before = check_stop_after(test, place, place->steps);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
        check_make_change(test, place, change);
        CHECK(test, approval_kit_repeat_call(operation));
        CHECK_EQ_U64(test, approval_kit_calls(), check_stops(place, change) ? before + 1u : before + 2u);
    }
}

static void t_the_channel_itself_checks_every_call(ctest_t *test) {
    for (uint8_t place = 0; place < CHECK_PLACES; place++) {
        check_repeat(test, &CHECK_TABLE[place], CHECK_TABLE[place].steps == 0 ? CHANNELS_OP_SEND : CHANNELS_OP_PUBLISH_STEP);
    }
}

CTEST_SUITE("posting_call_check_system",
            {"every_call_goes_out_while_nothing_changed", t_every_call_goes_out_while_nothing_changed},
            {"no_call_follows_a_change_of_the_post_at_any_step", t_no_call_follows_a_change_of_the_post_at_any_step},
            {"no_call_follows_a_change_of_the_setup_at_any_step", t_no_call_follows_a_change_of_the_setup_at_any_step},
            {"no_call_follows_a_change_of_the_post_and_a_restart", t_no_call_follows_a_change_of_the_post_and_a_restart},
            {"no_call_follows_a_change_of_the_setup_and_a_restart", t_no_call_follows_a_change_of_the_setup_and_a_restart},
            {"no_call_follows_a_change_of_the_post_while_switched_off",
             t_no_call_follows_a_change_of_the_post_while_switched_off},
            {"no_call_follows_a_change_of_the_setup_while_switched_off",
             t_no_call_follows_a_change_of_the_setup_while_switched_off},
            {"the_channel_itself_checks_every_call", t_the_channel_itself_checks_every_call})
