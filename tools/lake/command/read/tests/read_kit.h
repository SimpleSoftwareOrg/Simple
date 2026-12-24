#ifndef TOOLS_LAKE_COMMAND_READ_TESTS_READ_KIT_H
#define TOOLS_LAKE_COMMAND_READ_TESTS_READ_KIT_H

#include "tools/lake/command/read/command_read.h"

const char *rows_of_bytes(const char *line, size_t length);
const char *rows_of(const char *line);
const char *rows_in(const char *before, const char *content);
const char *rows_of_calls(const char *content);
const char *rows_of_results(const char *content);
const char *notice_of(const char *before, const char *rest);
const command_counts *counts_of_last(void);

#endif
