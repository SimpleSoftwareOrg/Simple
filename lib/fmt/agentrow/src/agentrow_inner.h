#ifndef LIB_FMT_AGENTROW_SRC_AGENTROW_INNER_H
#define LIB_FMT_AGENTROW_SRC_AGENTROW_INNER_H

#include <stdbool.h>

#include "lib/fmt/agentrow/agentrow.h"

void agentrow_path_begin(agentrow_scan *scan);
void agentrow_path_key(agentrow_scan *scan, const jpull_tok_t *key);
void agentrow_path_open(agentrow_scan *scan, bool object);
void agentrow_path_close(agentrow_scan *scan);
__attribute__((warn_unused_result)) bool agentrow_path_seen(const agentrow_scan *scan);

__attribute__((warn_unused_result)) bool agentrow_marks_valid(const agentrow *row);
__attribute__((warn_unused_result)) const char *agentrow_marks_take(const agentrow *row);
void agentrow_marks_value(agentrow_scan *scan, const jpull_tok_t *value);
void agentrow_marks_read(const agentrow_scan *scan, agentrow_line *line);

#endif
