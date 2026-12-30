#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/said/said.h"

const uint32_t said_list_mark = 0x4C444153u;
const uint32_t said_facts_mark = 0x31444153u;

bool said_list_open(core_str_t stored, said_list_head *head) {
    if (stored.ptr == NULL || stored.len < sizeof *head) return false;
    memcpy(head, stored.ptr, sizeof *head);
    if (head->mark != said_list_mark || head->chunks > SAID_CHUNKS_MAX || head->whole > 1u || head->ended > 1u) return false;
    return stored.len == sizeof *head + (size_t)head->chunks * SAID_HASH_BYTES;
}

static bool facts_ok(const said_facts *facts) {
    if (facts->mark != said_facts_mark || facts->message > SAID_MESSAGE_LOST || facts->whole > 1u) return false;
    if (facts->message_shown > SAID_MESSAGE_MAX || facts->message_shown > facts->message_bytes) return false;
    if (facts->message != SAID_MESSAGE && facts->message_bytes > 0u) return false;
    return facts->listed <= SAID_COMMANDS_MAX && facts->listed <= facts->commands && facts->failed <= facts->commands;
}

static void pass(core_str_t *rest, size_t len) {
    *rest = (core_str_t){rest->ptr + len, rest->len - len};
}

static core_str_t take(core_str_t *rest, size_t len) {
    core_str_t taken = {rest->ptr, len};
    pass(rest, len);
    return taken;
}

bool said_next(said_text *said, said_command *command, core_str_t *text) {
    if (said->rest.len < sizeof *command) return false;
    memcpy(command, said->rest.ptr, sizeof *command);
    if (command->ending > SAID_NO_EXIT || command->hidden > 1u) return false;
    if (command->shown > SAID_COMMAND_MAX || command->shown > command->bytes) return false;
    if (command->hidden == 1u && command->bytes > 0u) return false;
    if (command->shown > said->rest.len - sizeof *command) return false;
    pass(&said->rest, sizeof *command);
    *text = take(&said->rest, command->shown);
    return true;
}

static bool commands_ok(said_text rest) {
    said_command command;
    core_str_t text;
    for (uint32_t index = 0; index < rest.facts.listed; index++) {
        if (!said_next(&rest, &command, &text)) return false;
    }
    return rest.rest.len == 0u;
}

bool said_open(core_str_t stored, said_text *said) {
    memset(said, 0, sizeof *said);
    if (stored.ptr == NULL || stored.len < sizeof said->facts || stored.len > SAID_BYTES_MAX) return false;
    memcpy(&said->facts, stored.ptr, sizeof said->facts);
    said->rest = stored;
    pass(&said->rest, sizeof said->facts);
    if (!facts_ok(&said->facts) || said->facts.message_shown > said->rest.len) return false;
    said->message = take(&said->rest, said->facts.message_shown);
    return commands_ok(*said);
}

bool said_failed(const said_command *command) {
    return command->ending == SAID_FAILED || (command->ending == SAID_EXITED && command->code != 0);
}

void said_put_facts(core_buf_t *into, const said_facts *facts, const char *message) {
    core_buf_put(into, facts, sizeof *facts);
    core_buf_put(into, message, facts->message_shown);
}

void said_put_command(core_buf_t *into, const said_command *command, const char *text) {
    core_buf_put(into, command, sizeof *command);
    core_buf_put(into, text, command->shown);
}
