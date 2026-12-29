#ifndef LIB_FMT_SAID_SAID_H
#define LIB_FMT_SAID_SAID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    SAID_HASH_BYTES = 32,
    SAID_CHUNKS_MAX = 240,
    SAID_LIST_HEAD = 8,
    SAID_LIST_MAX = SAID_LIST_HEAD + SAID_CHUNKS_MAX * SAID_HASH_BYTES,
    SAID_FACTS_BYTES = 28,
    SAID_COMMAND_BYTES = 16,
    SAID_MESSAGE_MAX = 12000,
    SAID_COMMANDS_MAX = 200,
    SAID_COMMAND_MAX = 240,
    SAID_BYTES_MAX = 61440
};

enum { SAID_NO_MESSAGE = 0, SAID_MESSAGE = 1, SAID_MESSAGE_HIDDEN = 2, SAID_MESSAGE_LOST = 3 };

enum { SAID_EXITED = 0, SAID_FAILED = 1, SAID_NO_EXIT = 2 };

typedef struct said_list_head {
    uint32_t mark;
    uint16_t chunks;
    uint8_t whole;
    uint8_t ended;
} said_list_head;

typedef struct said_facts {
    uint32_t mark;
    uint32_t message_bytes;
    uint32_t message_shown;
    uint32_t commands;
    uint32_t failed;
    uint32_t listed;
    uint8_t message;
    uint8_t whole;
    uint8_t pad[2];
} said_facts;

typedef struct said_command {
    int32_t code;
    uint32_t millis;
    uint32_t bytes;
    uint16_t shown;
    uint8_t ending;
    uint8_t hidden;
} said_command;

_Static_assert(sizeof(said_list_head) == SAID_LIST_HEAD, "the head of a chunk list is 8 bytes");
_Static_assert(sizeof(said_facts) == SAID_FACTS_BYTES, "the facts are 28 bytes");
_Static_assert(sizeof(said_command) == SAID_COMMAND_BYTES, "a command is 16 bytes and its text");

typedef struct said_text {
    said_facts facts;
    core_str_t message;
    core_str_t rest;
} said_text;

extern const uint32_t said_list_mark;
extern const uint32_t said_facts_mark;

__attribute__((warn_unused_result)) bool said_list_open(core_str_t stored, said_list_head *head);
__attribute__((warn_unused_result)) bool said_open(core_str_t stored, said_text *said);
__attribute__((warn_unused_result)) bool said_next(said_text *said, said_command *command, core_str_t *text);
__attribute__((warn_unused_result)) bool said_failed(const said_command *command);
void said_put_facts(core_buf_t *into, const said_facts *facts, const char *message);
void said_put_command(core_buf_t *into, const said_command *command, const char *text);

#endif
