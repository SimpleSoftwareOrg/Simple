#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/said/said_work.h"
#include "ctest/ctest.h"

enum { LONG_BYTES = 13000, MANY = 450, KEY_CUT = 9, KEY_SHARE = 16, SPELLED_BYTES = 512 };

static const char fake[] = "fake-model-key-0123456789>?";

enum { KEY_LETTERS = sizeof fake - 1 };

static const char first_text[] = "{\"type\":\"text\",\"part\":{\"type\":\"text\",\"text\":\"I look at the files.\"}}\n";
static const char last_text[] = "{\"type\":\"text\",\"part\":{\"text\":\"Done: \\u00fc and\\n5 met\"},\"sessionID\":\"a\"}\n";
static const char key_text[] = "{\"type\":\"text\",\"part\":{\"text\":\"The key is fake-model-key-0123456789>? here\"}}\n";
static const char good[] =
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"completed\",\"input\":{\"command\":\"make test\"},"
    "\"output\":\"secret output\",\"metadata\":{\"metadata\":{\"exit\":0}},\"time\":{\"start\":1000,\"end\":3500}}}}\n";
static const char bad[] =
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"bash\",\"state\":{\"status\":\"completed\",\"input\":{\"command\":\"make lint\"},"
    "\"metadata\":{\"exit\":2},\"time\":{\"start\":5,\"end\":1}}}}\n";
static const char killed[] =
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"completed\",\"input\":{\"command\":\"make all\"},"
    "\"metadata\":{\"exit\":-9},\"time\":{\"start\":5,\"end\":5}}}}\n";
static const char stuck[] =
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"status\":\"error\",\"input\":{\"command\":\"sleep 999\"}}}}\n";
static const char key_command[] =
    "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"input\":{\"command\":\"curl -H fake-model-key-0123456789>?\"}}}}\n";
static const char other[] = "{\"type\":\"tool_use\",\"part\":{\"tool\":\"read\",\"state\":{\"input\":{\"filePath\":\"a.md\"}}}}\n";

typedef struct key_part {
    size_t from;
    size_t count;
    size_t escaped;
    bool hidden;
} key_part;

static said_work work;
static said_text said;
static scan_key key;
static char room[SAID_BYTES_MAX + 1];
static char long_line[LONG_BYTES + sizeof first_text];

static void begin(ctest_t *test, uint8_t whole, uint8_t ended) {
    const said_list_head head = {.mark = said_list_mark, .whole = whole, .ended = ended};
    CHECK(test, scan_key_take((const unsigned char *)fake, sizeof fake - 1u, &key));
    said_begin(&work, &key, &head);
}

static void feed(const char *text) {
    said_feed(&work, text, strlen(text));
}

static void feed_cut(ctest_t *test, const char *text) {
    const char *place = strstr(text, fake);
    size_t cut;
    CHECK(test, place != NULL);
    if (place == NULL) return;
    cut = (size_t)(place - text) + KEY_CUT;
    said_feed(&work, text, cut);
    feed(text + cut);
}

static void finish(ctest_t *test) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    CHECK(test, said_finish(&work, &text));
    CHECK(test, said_open(core_buf_str(&text), &said));
}

static bool holds(const char *part) {
    size_t len = strlen(part);
    for (size_t index = 0; index + len <= sizeof room; index++) {
        if (memcmp(room + index, part, len) == 0) return true;
    }
    return false;
}

static void t_the_last_message_is_taken_whole(ctest_t *test) {
    static const char wanted[] = "Done: \xC3\xBC and\n5 met";
    begin(test, 1, 1);
    feed(first_text);
    feed(good);
    feed(last_text);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE && said.facts.whole == 1u);
    CHECK_EQ_MEM(test, said.message.ptr, said.message.len, wanted, sizeof wanted - 1u);
    CHECK_EQ_U64(test, said.facts.message_bytes, sizeof wanted - 1u);
}

static bool next_is(const char *want, uint8_t ending, int32_t code, uint32_t millis) {
    said_command command;
    core_str_t text;
    if (!said_next(&said, &command, &text) || !core_str_eq(text, core_str_from_cstr(want))) return false;
    return command.ending == ending && command.code == code && command.millis == millis;
}

static void t_commands_carry_their_ending_and_time_but_no_output(ctest_t *test) {
    begin(test, 1, 1);
    feed(good);
    feed(other);
    feed(bad);
    feed(stuck);
    finish(test);
    CHECK(test, said.facts.message == SAID_NO_MESSAGE && said.facts.whole == 1u);
    CHECK(test, said.facts.commands == 3u && said.facts.failed == 2u && said.facts.listed == 3u);
    CHECK(test, next_is("make test", SAID_EXITED, 0, 2500u));
    CHECK(test, next_is("make lint", SAID_EXITED, 2, UINT32_MAX));
    CHECK(test, next_is("sleep 999", SAID_FAILED, 0, UINT32_MAX));
    CHECK(test, !holds("secret output"));
}

static void t_a_negative_exit_code_keeps_its_sign(ctest_t *test) {
    begin(test, 1, 1);
    feed(killed);
    finish(test);
    CHECK(test, next_is("make all", SAID_EXITED, -9, 0u) && said.facts.failed == 1u);
}

static void t_the_key_is_found_when_two_chunks_hold_it(ctest_t *test) {
    said_command command;
    core_str_t text;
    begin(test, 1, 1);
    feed_cut(test, key_command);
    feed_cut(test, key_text);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE_HIDDEN && said.message.len == 0u);
    CHECK(test, said_next(&said, &command, &text) && command.hidden == 1u && text.len == 0u);
    CHECK(test, !holds("fake-model") && !holds("The key is") && !holds("curl"));
}

static void put_spelled(core_buf_t *line, const key_part *part) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = part->from; index < part->from + part->count; index++) {
        unsigned char letter = (unsigned char)fake[index];
        if (index - part->from >= part->escaped) {
            core_buf_put_char(line, fake[index]);
            continue;
        }
        core_buf_put_str(line, core_str_from_cstr("\\u00"));
        core_buf_put_char(line, digits[letter >> 4u]);
        core_buf_put_char(line, digits[letter & 15u]);
    }
}

static void feed_spelled(const char *start, const key_part *part, const char *end) {
    static char line[SPELLED_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, line, sizeof line);
    core_buf_put_str(&text, core_str_from_cstr(start));
    put_spelled(&text, part);
    core_buf_put_str(&text, core_str_from_cstr(end));
    said_feed(&work, line, core_buf_len(&text));
}

static void t_a_key_is_found_as_it_reads_not_as_it_is_written(ctest_t *test) {
    static const key_part parts[] = {
        {0, KEY_LETTERS, KEY_LETTERS, true}, {0, KEY_LETTERS, 1, true},       {0, KEY_SHARE, 0, true},
        {5, KEY_SHARE, KEY_SHARE, true},     {KEY_LETTERS - KEY_SHARE, KEY_SHARE, 3, true}, {0, KEY_SHARE - 1, 0, false}};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        said_command command = {.hidden = 0};
        core_str_t text;
        begin(test, 1, 1);
        feed_spelled("{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"input\":{\"command\":\"echo ", &parts[index], "\"}}}}\n");
        feed_spelled("{\"type\":\"text\",\"part\":{\"text\":\"It is ", &parts[index], " here\"}}\n");
        finish(test);
        CHECK_EQ_U64(test, said.facts.message == SAID_MESSAGE_HIDDEN, parts[index].hidden);
        CHECK(test, said_next(&said, &command, &text) && command.hidden == (parts[index].hidden ? 1u : 0u));
    }
}

static void t_a_key_past_the_cut_still_hides_the_message(ctest_t *test) {
    static const char head[] = "{\"type\":\"text\",\"part\":{\"text\":\"";
    begin(test, 1, 1);
    feed(head);
    memset(long_line, 'a', LONG_BYTES);
    said_feed(&work, long_line, LONG_BYTES);
    feed(fake);
    feed("\"}}\n");
    finish(test);
    CHECK_EQ_U64(test, said.facts.message, SAID_MESSAGE_HIDDEN);
    begin(test, 1, 1);
    feed(head);
    said_feed(&work, long_line, SAID_MESSAGE_MAX - 1u);
    feed("\xC3\xBC\"}}\n");
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE && said.facts.message_bytes == SAID_MESSAGE_MAX + 1u);
    CHECK_EQ_U64(test, said.message.len, SAID_MESSAGE_MAX - 1u);
}

static void t_a_line_that_cannot_be_read_takes_the_message_away(ctest_t *test) {
    begin(test, 1, 1);
    feed(first_text);
    feed("{\"type\":\"text\",\"part\":{\"te");
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE_LOST && said.facts.whole == 0u && said.message.len == 0u);
    begin(test, 1, 1);
    feed("noise\n");
    feed(last_text);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE && said.facts.whole == 0u);
}

static void t_a_missing_start_or_end_is_said(ctest_t *test) {
    begin(test, 0, 1);
    feed("tail of a line\n");
    feed(good);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE_LOST && said.facts.whole == 0u && said.facts.commands == 1u);
    begin(test, 0, 1);
    feed("tail of a line\n");
    feed(last_text);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE && said.facts.whole == 0u);
    begin(test, 1, 0);
    feed(last_text);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE_LOST && said.facts.whole == 0u);
}

static void t_a_line_over_the_limit_is_lost(ctest_t *test) {
    begin(test, 1, 1);
    feed(first_text);
    memset(long_line, 'a', LONG_BYTES);
    for (size_t used = 0; used <= SAID_LINE_MAX; used += LONG_BYTES) said_feed(&work, long_line, LONG_BYTES);
    feed("\n");
    feed(good);
    finish(test);
    CHECK(test, said.facts.message == SAID_MESSAGE_LOST && said.facts.whole == 0u && said.facts.commands == 1u);
}

static void t_the_newest_commands_are_kept(ctest_t *test) {
    static const char start[] = "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"input\":{\"command\":\"";
    said_command command;
    core_str_t text;
    uint32_t listed = 0;
    begin(test, 1, 1);
    memset(long_line, 'b', SAID_COMMAND_MAX + 1u);
    long_line[SAID_COMMAND_MAX + 1u] = '\0';
    for (uint32_t index = 0; index < MANY; index++) {
        feed(start);
        if (index + SAID_COMMANDS_MAX >= MANY) feed(long_line);
        feed("\"}}}}\n");
    }
    feed(last_text);
    finish(test);
    CHECK(test, said.facts.commands == MANY && said.facts.failed == 0u && said.facts.listed <= SAID_COMMANDS_MAX);
    while (said_next(&said, &command, &text)) listed += text.len == SAID_COMMAND_MAX && command.bytes == SAID_COMMAND_MAX + 1u;
    CHECK(test, listed == said.facts.listed && listed > SAID_COMMANDS_MAX - 10u);
}

CTEST_SUITE("said_work", {"the_last_message_is_taken_whole", t_the_last_message_is_taken_whole},
            {"commands_carry_their_ending_and_time_but_no_output", t_commands_carry_their_ending_and_time_but_no_output},
            {"a_negative_exit_code_keeps_its_sign", t_a_negative_exit_code_keeps_its_sign},
            {"the_key_is_found_when_two_chunks_hold_it", t_the_key_is_found_when_two_chunks_hold_it},
            {"a_key_is_found_as_it_reads_not_as_it_is_written", t_a_key_is_found_as_it_reads_not_as_it_is_written},
            {"a_key_past_the_cut_still_hides_the_message", t_a_key_past_the_cut_still_hides_the_message},
            {"a_line_that_cannot_be_read_takes_the_message_away", t_a_line_that_cannot_be_read_takes_the_message_away},
            {"a_missing_start_or_end_is_said", t_a_missing_start_or_end_is_said},
            {"a_line_over_the_limit_is_lost", t_a_line_over_the_limit_is_lost},
            {"the_newest_commands_are_kept", t_the_newest_commands_are_kept})
