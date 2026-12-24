#ifndef TOOLS_LAKE_USAGE_READ_SRC_USAGE_READING_H
#define TOOLS_LAKE_USAGE_READ_SRC_USAGE_READING_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/read/usage_read.h"

void usage_reading_clear(usage_reading *reading);
usage_line_kind usage_reading_odd(usage_reading *reading);

bool usage_field_is(const usage_field *field, const char *text);
bool usage_field_absent(const usage_field *field);
bool usage_field_filled(const usage_field *field);
bool usage_field_text(const usage_field *field, char *text);
bool usage_field_number(usage_reading *reading, uint32_t place, uint64_t *number);

void usage_reading_tokens(usage_reading *reading, uint32_t place, usage_kind kind);
bool usage_reading_known(const usage_reading *reading, usage_kind kind);
void usage_reading_split_thinking(usage_reading *reading);

#endif
