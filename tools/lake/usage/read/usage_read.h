#ifndef TOOLS_LAKE_USAGE_READ_USAGE_READ_H
#define TOOLS_LAKE_USAGE_READ_USAGE_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "tools/lake/usage/record/usage_record.h"

enum { USAGE_PATH_BYTES = 96, USAGE_SCRATCH_BYTES = 96, USAGE_READING_FIELDS = 20 };

typedef enum {
    USAGE_FIELD_MISSING = 0,
    USAGE_FIELD_NULL,
    USAGE_FIELD_TEXT,
    USAGE_FIELD_NUMBER,
    USAGE_FIELD_OBJECT,
    USAGE_FIELD_OTHER
} usage_field_kind;

typedef struct usage_field {
    usage_field_kind kind;
    char text[USAGE_TEXT_BYTES + 1];
} usage_field;

typedef struct usage_field_table {
    const char *const *paths;
    usage_field *fields;
    uint32_t count;
} usage_field_table;

typedef struct usage_fields_work {
    jpull_t parser;
    char scratch[USAGE_SCRATCH_BYTES];
    char path[USAGE_PATH_BYTES];
    uint32_t length;
    uint32_t depth;
    uint32_t lengths[JPULL_DEPTH_CAP + 1];
} usage_fields_work;

bool usage_fields_read(usage_fields_work *work, core_str_t line, const usage_field_table *table);

bool usage_time_read(core_str_t text, int64_t *time_ms);

typedef enum {
    USAGE_LINE_NOTHING = 0,
    USAGE_LINE_ANSWER,
    USAGE_LINE_LIMIT,
    USAGE_LINE_ODD,
    USAGE_LINE_MALFORMED
} usage_line_kind;

typedef struct usage_reading_file {
    char model[USAGE_TEXT_BYTES + 1];
    int64_t time_ms;
} usage_reading_file;

typedef struct usage_reading {
    usage_fields_work work;
    usage_field fields[USAGE_READING_FIELDS];
    usage_answer answer;
    usage_limit limit;
    usage_reading_file file;
    bool odd;
} usage_reading;

bool usage_reading_open(usage_reading *reading, core_str_t model, int64_t file_ms);

usage_line_kind usage_claude_read(usage_reading *reading, core_str_t line);
usage_line_kind usage_agy_read(usage_reading *reading, core_str_t line);
usage_line_kind usage_opencode_read(usage_reading *reading, core_str_t line);

#endif
