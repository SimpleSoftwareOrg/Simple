#ifndef TOOLS_LAKE_COMMAND_READ_COMMAND_READ_H
#define TOOLS_LAKE_COMMAND_READ_COMMAND_READ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jpull/jpull.h"
#include "tools/lake/command/kind/command_kind.h"
#include "tools/lake/usage/read/usage_read.h"

enum {
    COMMAND_LINE_BYTES = 8388608,
    COMMAND_ROWS_BYTES = 65536,
    COMMAND_ID_BYTES = 64,
    COMMAND_VALUE_BYTES = COMMAND_KIND_BYTES + 1,
    COMMAND_COLUMNS = 11,
    COMMAND_LINE_FIELDS = 4
};

typedef struct command_counts {
    uint64_t lines;
    uint64_t rows;
    uint64_t malformed;
    uint64_t too_long;
    uint64_t without_digest;
} command_counts;

typedef struct command_item {
    char values[COMMAND_COLUMNS][COMMAND_VALUE_BYTES];
    uint32_t type;
    uint32_t tool;
    bool failed;
    bool opened;
    bool opening_lost;
    bool notice;
} command_item;

typedef struct command_reading {
    const command_words *pass;
    command_counts counts;
    core_buf_t *rows;
    uint32_t row_count;
    uint32_t line_type;
    usage_fields_work work;
    usage_field fields[COMMAND_LINE_FIELDS];
    jpull_t parser;
    jpull_tok_t token;
    command_item item;
    size_t letter_count;
    bool letters_lost;
    char scratch[COMMAND_TEXT_BYTES];
    char letters[COMMAND_TEXT_BYTES];
    command_scan scan;
} command_reading;

typedef struct command_rows {
    command_reading reading;
    command_write_fn write;
    void *context;
    size_t length;
    char line[COMMAND_LINE_BYTES + 1];
    char text[COMMAND_ROWS_BYTES];
} command_rows;

void command_reading_start(command_reading *reading, const command_words *pass);
uint32_t command_read(command_reading *reading, core_str_t line, core_buf_t *rows);

void command_rows_start(command_rows *rows, const command_words *pass, command_write_fn write, void *context);
bool command_rows_feed(command_rows *rows, core_str_t bytes);
bool command_rows_end(command_rows *rows);

#endif
