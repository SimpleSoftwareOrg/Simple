#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/said/said.h"

static const char message[] = "All five items are met.";
static const char command_text[] = "make test";

static char room[SAID_BYTES_MAX + 1];
static core_buf_t into;
static said_text said;

static said_facts facts_of(void) {
    said_facts facts = {.mark = said_facts_mark, .message = SAID_MESSAGE, .whole = 1, .commands = 5, .failed = 1, .listed = 1,
                        .message_bytes = sizeof message - 1u, .message_shown = sizeof message - 1u};
    return facts;
}

static said_command command_of(void) {
    said_command command = {.code = 2, .millis = 1500, .bytes = 300, .shown = sizeof command_text - 1u};
    return command;
}

static bool write_and_open(const said_facts *facts, const said_command *command) {
    (void)core_buf_init(&into, room, sizeof room);
    said_put_facts(&into, facts, message);
    said_put_command(&into, command, command_text);
    return said_open(core_buf_str(&into), &said);
}

static void t_what_is_written_is_read_back(ctest_t *test) {
    said_facts facts = facts_of();
    said_command command = command_of();
    said_command read;
    core_str_t text;
    CHECK(test, write_and_open(&facts, &command));
    CHECK_EQ_MEM(test, said.message.ptr, said.message.len, message, sizeof message - 1u);
    CHECK(test, said.facts.commands == 5u && said.facts.failed == 1u);
    CHECK(test, said_next(&said, &read, &text) && read.code == 2 && read.millis == 1500u && read.bytes == 300u);
    CHECK_EQ_MEM(test, text.ptr, text.len, command_text, sizeof command_text - 1u);
    CHECK(test, said_failed(&read) && !said_next(&said, &read, &text));
}

static void t_a_cut_or_longer_text_is_refused(ctest_t *test) {
    said_facts facts = facts_of();
    said_command command = command_of();
    core_str_t stored;
    CHECK(test, write_and_open(&facts, &command));
    stored = core_buf_str(&into);
    for (size_t len = 0; len < stored.len; len++) CHECK(test, !said_open((core_str_t){stored.ptr, len}, &said));
    CHECK(test, !said_open((core_str_t){stored.ptr, stored.len + 1u}, &said));
    CHECK(test, !said_open((core_str_t){NULL, 0}, &said));
}

static void t_facts_that_do_not_fit_are_refused(ctest_t *test) {
    said_command command = command_of();
    said_facts facts = facts_of();
    facts.message = SAID_MESSAGE_HIDDEN;
    CHECK(test, !write_and_open(&facts, &command));
    facts = facts_of();
    facts.commands = 0;
    CHECK(test, !write_and_open(&facts, &command));
    facts = facts_of();
    facts.mark = said_list_mark;
    CHECK(test, !write_and_open(&facts, &command));
    facts = facts_of();
    command.hidden = 1;
    CHECK(test, !write_and_open(&facts, &command));
    command = command_of();
    command.bytes = 1;
    CHECK(test, !write_and_open(&facts, &command));
}

static void t_a_list_of_chunks_has_its_exact_size(ctest_t *test) {
    said_list_head head = {.mark = said_list_mark, .chunks = 2, .whole = 1, .ended = 1};
    said_list_head read;
    memset(room, 0, sizeof room);
    memcpy(room, &head, sizeof head);
    CHECK(test, said_list_open((core_str_t){room, sizeof head + 2u * SAID_HASH_BYTES}, &read) && read.chunks == 2u);
    CHECK(test, !said_list_open((core_str_t){room, sizeof head + SAID_HASH_BYTES}, &read));
    CHECK(test, !said_list_open((core_str_t){room, sizeof head - 1u}, &read));
    head.chunks = SAID_CHUNKS_MAX + 1;
    memcpy(room, &head, sizeof head);
    CHECK(test, !said_list_open((core_str_t){room, sizeof head + (SAID_CHUNKS_MAX + 1u) * SAID_HASH_BYTES}, &read));
}

CTEST_SUITE("said", {"what_is_written_is_read_back", t_what_is_written_is_read_back},
            {"a_cut_or_longer_text_is_refused", t_a_cut_or_longer_text_is_refused},
            {"facts_that_do_not_fit_are_refused", t_facts_that_do_not_fit_are_refused},
            {"a_list_of_chunks_has_its_exact_size", t_a_list_of_chunks_has_its_exact_size})
