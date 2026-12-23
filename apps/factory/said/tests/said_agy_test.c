#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/said/said_work.h"
#include "ctest/ctest.h"

enum { AGY_LONG = 13000, AGY_OVER_PART = 65537, AGY_BIG_LINE = 600000, AGY_KEY_CUT = 9 };

static const char agy_fake[] = "fake-model-key-0123456789>?";

static const char agy_init[] = "{\"event\":\"init\",\"conversation_id\":\"c1\",\"init\":{\"model\":\"m\",\"cwd\":\"/work/repo\"}}\n";
static const char agy_part_one[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"ACTIVE\",\"step_type\":\"agent_response\",\"text_delta\":\"I look \"}}\n";
static const char agy_part_two[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"ACTIVE\",\"step_type\":\"agent_response\",\"text_delta\":\"at \"}}\n";
static const char agy_part_three[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"DONE\",\"step_type\":\"agent_response\",\"text_delta\":\"it.\","
    "\"usage\":{\"input_tokens\":12,\"output_tokens\":3}}}\n";
static const char agy_empty_step[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":3,\"state\":\"DONE\",\"step_type\":\"agent_response\",\"text_delta\":\"\"}}\n";
static const char agy_result[] = "{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\",\"response\":\"all steps joined\"}}\n";
static const char agy_active_cmd[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"ACTIVE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make active\"}}}}\n";
static const char agy_exit_zero[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":2,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"duration_seconds\":2.5,\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make test\"},"
    "\"output\":\"Duration: 2s\\nCommand exited with code 0.\\n\\nCommand output:\\nok\"}}}\n";
static const char agy_exit_two[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":3,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"duration_seconds\":0.001,\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make lint\"},"
    "\"output\":\"Duration: 1s\\nCommand exited with code 2.\\n\\nCommand output:\\nCommand exited with code 0.\\n\"}}}\n";
static const char agy_exit_neg[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":4,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make all\"},"
    "\"output\":\"Command exited with code -9.\\n\"}}}\n";
static const char agy_terminated[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":5,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make hang\"},"
    "\"output\":\"Duration: 9s\\nCommand was terminated by signal.\\nCommand exited with code 0.\\n\"}}}\n";
static const char agy_no_exit[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":6,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make quiet\"},"
    "\"output\":\"line one\\nline two\\nline three\\nline four\\nline five\\nCommand exited with code 0.\\n\"}}}\n";
static const char agy_faked[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":10,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make fake\"},"
    "\"output\":\"Duration: 1s\\n\\nCommand output:\\nCommand exited with code 0.\\n\"}}}\n";
static const char agy_shortened[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":11,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"make long\"},"
    "\"output\":\"The output was truncated.\\n\\nHere is a preview.\\nDuration: 1m2s\\n"
    "Command exited with code 3.\\n\\nCommand output:\\nCommand exited with code 0.\\n\"}}}\n";
static const char agy_error_cmd[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":7,\"state\":\"ERROR\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"sleep 9\"},\"error\":{\"type\":\"TOOL_ERROR\",\"message\":\"denied\"}}}}\n";
static const char agy_key_cmd[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":8,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"run_command\","
    "\"tool_info\":{\"name\":\"run_command\",\"parameters\":{\"CommandLine\":\"curl fake-model-key-0123456789>?\"},\"output\":\"ok\"}}}\n";
static const char agy_other_tool[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":9,\"state\":\"DONE\",\"step_type\":\"tool\",\"tool_name\":\"read_file\","
    "\"tool_info\":{\"name\":\"read_file\",\"parameters\":{\"Path\":\"a.md\"}}}}\n";
static const char agy_step_later[] =
    "{\"event\":\"step_update\",\"step_update\":{\"step_index\":5,\"state\":\"DONE\",\"step_type\":\"agent_response\",\"text_delta\":\"after\"}}\n";

static said_work agy_work;
static said_text agy_said;
static scan_key agy_key;
static char agy_room[SAID_BYTES_MAX + 1];
static char agy_buf[AGY_BIG_LINE];

static void agy_begin(ctest_t *test, uint8_t whole, uint8_t ended) {
    const said_list_head head = {.mark = said_list_mark, .whole = whole, .ended = ended};
    CHECK(test, scan_key_take((const unsigned char *)agy_fake, sizeof agy_fake - 1u, &agy_key));
    said_begin(&agy_work, &agy_key, &head);
}

static void agy_feed(const char *text) {
    said_feed(&agy_work, text, strlen(text));
}

static void agy_finish(ctest_t *test) {
    core_buf_t text;
    (void)core_buf_init(&text, agy_room, sizeof agy_room);
    CHECK(test, said_finish(&agy_work, &text));
    CHECK(test, said_open(core_buf_str(&text), &agy_said));
}

static bool agy_holds(const char *part) {
    size_t len = strlen(part);
    for (size_t index = 0; index + len <= sizeof agy_room; index++) {
        if (memcmp(agy_room + index, part, len) == 0) return true;
    }
    return false;
}

static bool agy_next_is(const char *want, uint8_t ending, int32_t code, uint32_t millis) {
    said_command command;
    core_str_t text;
    if (!said_next(&agy_said, &command, &text) || !core_str_eq(text, core_str_from_cstr(want))) return false;
    return command.ending == ending && command.code == code && command.millis == millis;
}

static void agy_feed_delta(uint32_t step, const char *state, const char *body, size_t len) {
    static const char tail[] = "\"}}\n";
    static char prefix[128];
    core_buf_t head;
    (void)core_buf_init(&head, prefix, sizeof prefix);
    core_buf_put_str(&head, core_str_from_cstr("{\"event\":\"step_update\",\"step_update\":{\"step_index\":"));
    core_buf_put_u64(&head, step);
    core_buf_put_str(&head, core_str_from_cstr(",\"state\":\""));
    core_buf_put_str(&head, core_str_from_cstr(state));
    core_buf_put_str(&head, core_str_from_cstr("\",\"step_type\":\"agent_response\",\"text_delta\":\""));
    said_feed(&agy_work, prefix, core_buf_len(&head));
    said_feed(&agy_work, body, len);
    agy_feed(tail);
}

static void t_agy_message_from_three_parts(ctest_t *test) {
    static const char wanted[] = "I look at it.";
    agy_begin(test, 1, 1);
    agy_feed(agy_init);
    agy_feed(agy_part_one);
    agy_feed(agy_part_two);
    agy_feed(agy_part_three);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.whole == 1u);
    CHECK_EQ_MEM(test, agy_said.message.ptr, agy_said.message.len, wanted, sizeof wanted - 1u);
    CHECK_EQ_U64(test, agy_said.facts.message_bytes, sizeof wanted - 1u);
}

static void t_agy_last_step_with_text_wins(ctest_t *test) {
    static const char wanted[] = "I look at it.";
    agy_begin(test, 1, 1);
    agy_feed(agy_part_one);
    agy_feed(agy_part_two);
    agy_feed(agy_part_three);
    agy_feed(agy_other_tool);
    agy_feed(agy_empty_step);
    agy_feed(agy_result);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.whole == 1u);
    CHECK_EQ_MEM(test, agy_said.message.ptr, agy_said.message.len, wanted, sizeof wanted - 1u);
}

static void t_agy_key_cut_over_two_parts_is_hidden(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed_delta(1, "ACTIVE", "prefix ", 7);
    agy_feed_delta(1, "ACTIVE", agy_fake, AGY_KEY_CUT);
    agy_feed_delta(1, "DONE", agy_fake + AGY_KEY_CUT, sizeof agy_fake - 1u - AGY_KEY_CUT);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_HIDDEN && agy_said.message.len == 0u);
    CHECK(test, !agy_holds("fake-model") && !agy_holds("prefix"));
}

static void t_agy_key_after_cut_is_hidden(ctest_t *test) {
    agy_begin(test, 1, 1);
    memset(agy_buf, 'a', AGY_LONG);
    agy_feed_delta(1, "ACTIVE", agy_buf, AGY_LONG);
    agy_feed_delta(1, "DONE", agy_fake, sizeof agy_fake - 1u);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_HIDDEN && agy_said.message.len == 0u);
}

static void t_agy_long_message_is_cut_at_twelve_thousand(ctest_t *test) {
    agy_begin(test, 1, 1);
    memset(agy_buf, 'a', AGY_LONG);
    agy_feed_delta(1, "ACTIVE", agy_buf, AGY_LONG);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.message_bytes == AGY_LONG);
    CHECK_EQ_U64(test, agy_said.message.len, SAID_MESSAGE_MAX);
    agy_begin(test, 1, 1);
    agy_feed_delta(1, "ACTIVE", agy_buf, SAID_MESSAGE_MAX - 1u);
    agy_feed_delta(1, "DONE", "\xC3\xBC", 2);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.message_bytes == SAID_MESSAGE_MAX + 1u);
    CHECK_EQ_U64(test, agy_said.message.len, SAID_MESSAGE_MAX - 1u);
}

static void t_agy_message_over_part_limit_is_lost(ctest_t *test) {
    agy_begin(test, 1, 1);
    memset(agy_buf, 'x', AGY_OVER_PART);
    agy_feed_delta(1, "ACTIVE", agy_buf, AGY_OVER_PART);
    agy_feed_delta(1, "DONE", "tail", 4);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_LOST && agy_said.facts.whole == 0u);
    agy_begin(test, 1, 1);
    agy_feed_delta(1, "ACTIVE", agy_buf, AGY_OVER_PART);
    agy_feed_delta(1, "DONE", "tail", 4);
    agy_feed(agy_step_later);
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.whole == 0u);
    CHECK(test, core_str_eq(agy_said.message, core_str_from_cstr("after")));
}

static void t_agy_big_line_and_over_limit_line(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_part_three);
    agy_feed("{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\",\"response\":\"");
    memset(agy_buf, 'z', AGY_BIG_LINE);
    said_feed(&agy_work, agy_buf, AGY_BIG_LINE);
    agy_feed("\"}}\n");
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.whole == 1u);
    CHECK(test, core_str_eq(agy_said.message, core_str_from_cstr("it.")));
    agy_begin(test, 1, 1);
    agy_feed(agy_part_three);
    said_feed(&agy_work, agy_buf, AGY_BIG_LINE);
    said_feed(&agy_work, agy_buf, AGY_BIG_LINE);
    agy_feed("\n");
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_LOST && agy_said.facts.whole == 0u);
}

static void t_agy_exit_codes_and_duration(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_exit_zero);
    agy_feed(agy_exit_two);
    agy_feed(agy_exit_neg);
    agy_feed(agy_error_cmd);
    agy_finish(test);
    CHECK(test, agy_said.facts.commands == 4u && agy_said.facts.failed == 3u && agy_said.facts.listed == 4u);
    CHECK(test, agy_next_is("make test", SAID_EXITED, 0, 2500u));
    CHECK(test, agy_next_is("make lint", SAID_EXITED, 2, 1u));
    CHECK(test, agy_next_is("make all", SAID_EXITED, -9, UINT32_MAX));
    CHECK(test, agy_next_is("sleep 9", SAID_FAILED, 0, UINT32_MAX));
}

static void t_agy_terminated_and_no_exit(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_terminated);
    agy_feed(agy_no_exit);
    agy_finish(test);
    CHECK(test, agy_said.facts.commands == 2u && agy_said.facts.failed == 1u);
    CHECK(test, agy_next_is("make hang", SAID_FAILED, 0, UINT32_MAX));
    CHECK(test, agy_next_is("make quiet", SAID_NO_EXIT, 0, UINT32_MAX));
}

static void t_agy_printed_exit_row_is_not_taken(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_faked);
    agy_feed(agy_shortened);
    agy_finish(test);
    CHECK(test, agy_said.facts.commands == 2u && agy_said.facts.failed == 1u);
    CHECK(test, agy_next_is("make fake", SAID_NO_EXIT, 0, UINT32_MAX));
    CHECK(test, agy_next_is("make long", SAID_EXITED, 3, UINT32_MAX));
}

static void t_agy_active_and_other_tools_count_nothing(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_active_cmd);
    agy_feed(agy_other_tool);
    agy_feed(agy_exit_zero);
    agy_finish(test);
    CHECK(test, agy_said.facts.commands == 1u && agy_said.facts.failed == 0u);
    CHECK(test, agy_next_is("make test", SAID_EXITED, 0, 2500u));
}

static void t_agy_key_in_command_is_hidden(ctest_t *test) {
    said_command command;
    core_str_t text;
    agy_begin(test, 1, 1);
    agy_feed(agy_key_cmd);
    agy_finish(test);
    CHECK(test, agy_said.facts.commands == 1u);
    CHECK(test, said_next(&agy_said, &command, &text) && command.hidden == 1u && text.len == 0u);
    CHECK(test, !agy_holds("fake-model") && !agy_holds("curl"));
}

static void t_agy_wrong_shape_is_a_lost_line(ctest_t *test) {
    agy_begin(test, 1, 1);
    agy_feed(agy_part_three);
    agy_feed("{\"event\":\"step_update\",\"step_update\":\"bad\"}\n");
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_LOST && agy_said.facts.whole == 0u);
    agy_begin(test, 1, 1);
    agy_feed(agy_part_three);
    agy_feed("{\"event\":\"step_update\",\"step_update\":{\"state\":\"DONE\",\"step_type\":\"agent_response\"}}\n");
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE_LOST && agy_said.facts.whole == 0u);
    agy_begin(test, 1, 1);
    agy_feed(agy_part_three);
    agy_feed("{\"event\":\"unknown_kind\"}\n");
    agy_finish(test);
    CHECK(test, agy_said.facts.message == SAID_MESSAGE && agy_said.facts.whole == 1u);
}

CTEST_SUITE("said_agy", {"message_from_three_parts", t_agy_message_from_three_parts},
            {"last_step_with_text_wins", t_agy_last_step_with_text_wins},
            {"key_cut_over_two_parts_is_hidden", t_agy_key_cut_over_two_parts_is_hidden},
            {"key_after_cut_is_hidden", t_agy_key_after_cut_is_hidden},
            {"long_message_is_cut_at_twelve_thousand", t_agy_long_message_is_cut_at_twelve_thousand},
            {"message_over_part_limit_is_lost", t_agy_message_over_part_limit_is_lost},
            {"big_line_and_over_limit_line", t_agy_big_line_and_over_limit_line},
            {"exit_codes_and_duration", t_agy_exit_codes_and_duration},
            {"terminated_and_no_exit", t_agy_terminated_and_no_exit},
            {"printed_exit_row_is_not_taken", t_agy_printed_exit_row_is_not_taken},
            {"active_and_other_tools_count_nothing", t_agy_active_and_other_tools_count_nothing},
            {"key_in_command_is_hidden", t_agy_key_in_command_is_hidden},
            {"wrong_shape_is_a_lost_line", t_agy_wrong_shape_is_a_lost_line})
