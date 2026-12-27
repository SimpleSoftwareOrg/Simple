#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { REPLACED_SERVICES = 3, REPLACED_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct replaced_online {
    const char *body;
    uint8_t channel;
    uint8_t reserved[7];
} replaced_online;

static const replaced_online replaced_onlines[REPLACED_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", 4, {0}},
};

static void replaced_live(ctest_t *test, const replaced_online *online) {
    approval_kit_open(test, online->channel, REPLACED_CAN_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
}

static void replaced_second_edit(ctest_t *test, const char *writer_line) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text by two\""));
    CHECK(test, approval_kit_says(writer_line));
    CHECK(test, approval_kit_says("\nold text:\nFirst text by one\n"));
}

static void replaced_show_names_the_writer(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("\nwritten: by person 20 on "));
    CHECK(test, approval_kit_says("Second text by two"));
    CHECK(test, !approval_kit_says("First text by one"));
}

static void t_replaced_text_comes_back_with_its_writer(ctest_t *test) {
    for (uint32_t row = 0; row < REPLACED_SERVICES * 2u; row++) {
        replaced_live(test, &replaced_onlines[row / 2u]);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"First text by one\""));
        CHECK(test, !approval_kit_says("replaced"));
        if ((row & 1u) != 0) approval_kit_restart(test);
        replaced_second_edit(test, "\nreplaced: this new text takes the place of the one that person 20 wrote on ");
        replaced_show_names_the_writer(test);
    }
}

static void t_replaced_text_of_simple_is_not_repeated(ctest_t *test) {
    for (uint32_t row = 0; row < REPLACED_SERVICES; row++) {
        approval_kit_open(test, replaced_onlines[row].channel, REPLACED_CAN_BOTH);
        approval_kit_draft(test, replaced_onlines[row].channel);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("\nwritten: "));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"First text by one\""));
        CHECK(test, !approval_kit_says("replaced"));
    }
}

static void t_replaced_text_that_was_rejected_comes_back_too(ctest_t *test) {
    for (uint32_t row = 0; row < REPLACED_SERVICES; row++) {
        replaced_live(test, &replaced_onlines[row]);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"First text by one\""));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
        replaced_second_edit(test, "\nreplaced: this new text takes the place of the one that person 20 wrote\n");
    }
}

CTEST_SUITE("posting_replaced_text", {"comes_back_with_its_writer", t_replaced_text_comes_back_with_its_writer},
            {"of_simple_is_not_repeated", t_replaced_text_of_simple_is_not_repeated},
            {"that_was_rejected_comes_back_too", t_replaced_text_that_was_rejected_comes_back_too})
