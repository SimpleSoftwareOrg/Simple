#ifndef TOOLS_LAKE_COMMAND_KIND_COMMAND_KIND_H
#define TOOLS_LAKE_COMMAND_KIND_COMMAND_KIND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    COMMAND_TEXT_BYTES = 65536,
    COMMAND_PASS_WORDS = 16,
    COMMAND_WORD_BYTES = 24,
    COMMAND_NAME_BYTES = 2 * COMMAND_WORD_BYTES + 1,
    COMMAND_KIND_BYTES = 6 + 2 * COMMAND_NAME_BYTES + 1,
    COMMAND_DEPTH = 32,
    COMMAND_HEREDOCS = 8,
    COMMAND_PICKS = 2
};

typedef struct command_words {
    const core_str_t *words;
    size_t count;
} command_words;

typedef struct command_name {
    char text[COMMAND_NAME_BYTES];
    uint8_t length;
} command_name;

typedef struct command_picks {
    command_name names[COMMAND_PICKS];
    uint32_t count;
} command_picks;

typedef struct command_heredoc {
    core_str_t end;
    bool tabs;
} command_heredoc;

typedef struct command_frame {
    const struct command_rule *rule;
    command_name program;
    size_t word;
    size_t index_end;
    uint32_t parens;
    uint32_t cases;
    uint8_t mode;
    uint8_t stage;
    uint8_t redirect;
    uint8_t operands;
    bool in_word;
    bool phrase;
    bool skip;
    bool text_next;
} command_frame;

typedef struct command_scan {
    const command_words *pass;
    core_str_t text;
    core_str_t outer_text;
    size_t position;
    size_t outer_position;
    uint32_t depth;
    uint32_t inner_depth;
    uint32_t collect;
    uint32_t loops;
    uint32_t heredoc_base;
    uint32_t heredoc_count;
    bool lost;
    bool waits;
    command_picks heavy;
    command_picks light;
    command_heredoc heredocs[COMMAND_HEREDOCS];
    command_frame frames[COMMAND_DEPTH];
    core_buf_t inner;
    char inner_text[COMMAND_TEXT_BYTES];
} command_scan;

typedef bool (*command_write_fn)(void *context, const char *text, size_t length);

typedef struct command_kinds {
    const command_words *pass;
    command_write_fn write;
    void *context;
    size_t length;
    char line[COMMAND_TEXT_BYTES + 1];
    command_scan scan;
} command_kinds;

bool command_word_ok(core_str_t word);
bool command_kind(command_scan *scan, const command_words *pass, core_str_t command, core_buf_t *kind);

void command_kinds_start(command_kinds *kinds, const command_words *pass, command_write_fn write, void *context);
bool command_kinds_feed(command_kinds *kinds, core_str_t bytes);
bool command_kinds_end(command_kinds *kinds);

#endif
