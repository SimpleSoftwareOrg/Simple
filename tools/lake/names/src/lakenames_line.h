#ifndef TOOLS_LAKE_NAMES_SRC_LAKENAMES_LINE_H
#define TOOLS_LAKE_NAMES_SRC_LAKENAMES_LINE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/names/lakenames.h"

typedef struct lakenames_line {
    lakenames_write_fn write;
    void *context;
    bool failed;
} lakenames_line;

void lakenames_put_text(lakenames_line *line, const char *text);
void lakenames_next_text(lakenames_line *line, const char *text);
void lakenames_next_number(lakenames_line *line, uint32_t value);

#endif
