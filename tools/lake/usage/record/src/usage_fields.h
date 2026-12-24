#ifndef TOOLS_LAKE_USAGE_RECORD_SRC_USAGE_FIELDS_H
#define TOOLS_LAKE_USAGE_RECORD_SRC_USAGE_FIELDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef struct usage_fields {
    core_str_t rest;
    bool more;
    bool failed;
} usage_fields;

void usage_fields_start(usage_fields *fields, core_str_t line);
bool usage_fields_done(const usage_fields *fields);
void usage_take_text(usage_fields *fields, char *text, size_t most);
bool usage_take_number(usage_fields *fields, uint64_t most, uint64_t *value);
bool usage_take_time(usage_fields *fields, int64_t *time_ms);
uint8_t usage_take_word(usage_fields *fields, const char *const *words, uint8_t count);

bool usage_text_fits(const char *text, size_t most);
void usage_put_text(core_buf_t *line, const char *text);
void usage_put_number(core_buf_t *line, bool known, uint64_t value);
bool usage_put_end(core_buf_t *line, size_t start);

#endif
