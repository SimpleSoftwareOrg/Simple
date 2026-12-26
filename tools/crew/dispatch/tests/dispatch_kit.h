#ifndef TOOLS_CREW_DISPATCH_TESTS_DISPATCH_KIT_H
#define TOOLS_CREW_DISPATCH_TESTS_DISPATCH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/crew/dispatch/dispatch_count.h"
#include "tools/crew/dispatch/dispatch_read.h"

enum { DISPATCH_KIT_EVENTS = 60 };

typedef struct dispatch_kit_row {
    const char *text;
    uint32_t rule;
} dispatch_kit_row;

typedef struct dispatch_kit_lines {
    const char *text;
    uint32_t times;
} dispatch_kit_lines;

const dispatch_kit_row *dispatch_kit_rows(void);
core_str_t dispatch_kit_whole_day(const char *date);
core_str_t dispatch_kit_text(const char *day_line, const dispatch_kit_lines *lines, uint32_t count);
dispatch_out dispatch_kit_out(uint32_t refused_write);
const char *dispatch_kit_written(void);
void dispatch_kit_require(bool holds);

#endif
