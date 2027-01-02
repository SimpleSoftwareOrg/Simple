#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

static void expect_bad_data_after_greeting(ctest_t *test, const char *text) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, pageline_kit_feed_text(client, text));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1007u);
}

static void t_greeting_ask_unknown_fields_and_sequence(ctest_t *test) {
    pageline_kit_client *client;
    size_t offset;
    pageline_kit_frame frame;
    CHECK(test, pageline_kit_start());
    pageline_kit_state.mark = 7u;
    client = pageline_kit_greet("page01", "{\"v\":1,\"extra\":{\"a\":[1,2]},\"hello\":{\"mark\":\"5\",\"x\":true,\"held\":[]}}");
    CHECK(test, pageline_kit_feed_text(client, "{\"other\":123}"));
    CHECK(test, pageline_kit_feed_text(client, "{\"ask\":false}"));
    CHECK(test, pageline_kit_feed_text(client, "{\"ask\":true,\"unused\":null}"));
    pageline_kit_turns(3);
    offset = pageline_kit_ws_offset(client);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "{\"n\":1,\"hello\":{\"v\":1,\"mark\":\"7\",\"every\":20}}"));
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "{\"n\":2,\"alive\":true,\"mark\":\"7\"}"));
    CHECK(test, !pageline_kit_next_frame(client, &offset, &frame));
}

static void t_held_and_ask_in_one_message_are_answered_once(ctest_t *test) {
    pageline_kit_client *client;
    size_t offset;
    pageline_kit_frame frame;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    offset = client->out_len;
    CHECK(test, pageline_kit_feed_text(client, "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}],\"ask\":true}"));
    pageline_kit_turns(3);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "{\"n\":2,\"alive\":true,\"mark\":\"1\"}"));
    CHECK(test, !pageline_kit_next_frame(client, &offset, &frame));
    pageline_kit_set_page("/nights", 2u, false);
    pageline_kit_state.mark = 2u;
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_turns(4);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "{\"n\":3,\"changed\":[\"/nights\"],\"mark\":\"2\"}"));
    CHECK(test, !pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, !client->closed);
}

static void t_hello_names_the_person_when_the_application_does(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\"}}";
    CHECK(test, pageline_kit_start());
    CHECK(test, pageline_kit_output_contains(pageline_kit_greet("page01", hello), "\"every\":20}}"));
    pageline_kit_state.signs = "0123456789abcde";
    CHECK(test, pageline_kit_output_contains(pageline_kit_greet("page02", hello), "\"every\":20,\"me\":\"0123456789abcde2\"}}"));
    pageline_kit_state.signs = "0123456789abcdef";
    CHECK(test, pageline_kit_output_contains(pageline_kit_greet("page03", hello), "\"every\":20}}"));
}

static void t_invalid_messages_close_1007_and_binary_1003(ctest_t *test) {
    static const char *const bad_inputs[] = {"", "not json", "[]", "{\"ask\":true} 1", "{\"v\":1,\"v\":1}",
                                             "{\"held\":[{\"at\":\"nights\",\"mark\":\"1\"}]}",
                                             "{\"held\":[{\"at\":\"/nights\",\"mark\":\"-1\"}]}",
                                             "{\"held\":[{\"at\":\"/nights\",\"mark\":1}]}",
                                             "{\"alive\":\"1\"}"};
    pageline_kit_client *client;
    for (size_t index = 0; index < sizeof bad_inputs / sizeof bad_inputs[0]; index++) {
        expect_bad_data_after_greeting(test, bad_inputs[index]);
    }
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, pageline_kit_feed_frame(client, 2u, "bin", 3u));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1003u);
}

static void t_no_answer_before_greeting(ctest_t *test) {
    pageline_kit_client *client;
    size_t offset;
    pageline_kit_frame frame;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_open("page01");
    CHECK(test, pageline_kit_feed_text(client, "{\"ask\":true}"));
    pageline_kit_turns(2);
    offset = pageline_kit_ws_offset(client);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK_EQ_U64(test, frame.opcode, 8u);
    CHECK_EQ_U64(test, frame.close_code, 1007u);
    CHECK(test, client->closed);
}

static void t_ping_pong_and_client_close_echo(ctest_t *test) {
    pageline_kit_client *client;
    size_t offset;
    pageline_kit_frame frame;
    static const unsigned char close_body[2] = {0x03u, 0xE8u};
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    offset = client->out_len;
    CHECK(test, pageline_kit_feed_frame(client, 9u, "hi", 2u));
    pageline_kit_turns(2);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK_EQ_U64(test, frame.opcode, 10u);
    CHECK(test, pageline_kit_frame_contains(&frame, "hi"));
    CHECK(test, pageline_kit_feed_frame(client, 8u, close_body, sizeof close_body));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1000u);
    CHECK(test, client->closed);
}

static void t_messages_cut_at_every_byte_offset(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}]}}";
    static unsigned char frame[256];
    size_t frame_len = pageline_kit_build_frame(1u, hello, sizeof hello - 1u, (pageline_kit_buf){frame, sizeof frame});
    for (size_t cut = 1u; cut < frame_len; cut++) {
        pageline_kit_client *client;
        CHECK(test, pageline_kit_start());
        client = pageline_kit_open("page01");
        CHECK(test, pageline_kit_feed(client, frame, cut));
        pageline_kit_turns(1);
        CHECK(test, !pageline_kit_output_contains(client, "\"hello\""));
        CHECK(test, pageline_kit_feed(client, frame + cut, frame_len - cut));
        pageline_kit_turns(2);
        CHECK(test, pageline_kit_output_contains(client, "\"n\":1,\"hello\":{\"v\":1,\"mark\":\"1\",\"every\":20}"));
    }
}

static void t_cut_in_middle_of_message_and_held_replace(ctest_t *test) {
    static const char msg[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}]}";
    static unsigned char frame[128];
    size_t frame_len = pageline_kit_build_frame(1u, msg, sizeof msg - 1u, (pageline_kit_buf){frame, sizeof frame});
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/old\",\"mark\":\"1\"}]}}");
    CHECK(test, pageline_kit_feed_text(client, "{\"held\":[{\"at\":\"/new\",\"mark\":\"1\"}]}"));
    pageline_kit_set_page("/old", 2u, false);
    pageline_kit_state.mark = 2u;
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_turns(4);
    CHECK(test, !pageline_kit_output_contains(client, "/old"));
    CHECK(test, pageline_kit_feed(client, frame, frame_len / 2u));
    pageline_kit_turns(1);
    client->gone = true;
    pageline_kit_turns(1);
    CHECK(test, client->closed);
    CHECK(test, pageline_kit_slots_clean());
}

CTEST_SUITE("pageline_protocol",
            {"greeting_ask_unknown_fields_and_sequence", t_greeting_ask_unknown_fields_and_sequence},
            {"held_and_ask_in_one_message_are_answered_once", t_held_and_ask_in_one_message_are_answered_once},
            {"hello_names_the_person_when_the_application_does", t_hello_names_the_person_when_the_application_does},
            {"invalid_messages_close_1007_and_binary_1003", t_invalid_messages_close_1007_and_binary_1003},
            {"no_answer_before_greeting", t_no_answer_before_greeting},
            {"ping_pong_and_client_close_echo", t_ping_pong_and_client_close_echo},
            {"messages_cut_at_every_byte_offset", t_messages_cut_at_every_byte_offset},
            {"cut_in_middle_of_message_and_held_replace", t_cut_in_middle_of_message_and_held_replace})
