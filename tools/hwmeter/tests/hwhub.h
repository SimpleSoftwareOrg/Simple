#ifndef TOOLS_HWMETER_TESTS_HWHUB_H
#define TOOLS_HWMETER_TESTS_HWHUB_H

#include "tools/hwmeter/hwsend.h"

enum { HWHUB_LINES = 64 };

typedef struct hwhub {
    bool is_there;
    bool takes;
    uint32_t tries;
    uint32_t sources;
    uint32_t count;
    uint32_t wrong;
    measure_source source;
    char program[8];
    hwline line[HWHUB_LINES];
    const char *wish;
    size_t piece;
    uint32_t held;
    unsigned char frame[MEASUREFRAME_MOST_BYTES];
} hwhub;

extern const qmp_sys hwhub_sys;

#endif
