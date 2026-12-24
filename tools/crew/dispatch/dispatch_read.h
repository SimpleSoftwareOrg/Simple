#ifndef TOOLS_CREW_DISPATCH_DISPATCH_READ_H
#define TOOLS_CREW_DISPATCH_DISPATCH_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/dispatchrule/dispatchrule.h"

enum { DISPATCH_EVENTS_MOST = 65536, DISPATCH_FIRST_LINE = 3 };

typedef struct dispatch_case {
    dispatchrule_event event;
    dispatchrule_answer did;
} dispatch_case;

typedef struct dispatch_day {
    int32_t date;
    bool whole;
    uint32_t count;
    dispatch_case rows[DISPATCH_EVENTS_MOST];
} dispatch_day;

uint32_t dispatch_read(core_str_t text, dispatch_day *day);
const char *dispatch_what_name(dispatchrule_what what);
const char *dispatch_answer_name(dispatchrule_answer answer);

#endif
