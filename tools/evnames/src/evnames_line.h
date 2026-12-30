#ifndef TOOLS_EVNAMES_SRC_EVNAMES_LINE_H
#define TOOLS_EVNAMES_SRC_EVNAMES_LINE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/evnames/evnames.h"

typedef struct evnames_line {
    evnames_write_fn write;
    void *context;
    bool failed;
} evnames_line;

void evnames_put_text(evnames_line *line, const char *text);
void evnames_next_text(evnames_line *line, const char *text);
void evnames_next_number(evnames_line *line, uint32_t value);

#endif
