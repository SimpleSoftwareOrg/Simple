#ifndef TOOLS_EVNAMES_TESTS_EVNAMES_KIT_H
#define TOOLS_EVNAMES_TESTS_EVNAMES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { EVNAMES_CAPTURE_BYTES = 131072 };

typedef struct evnames_capture {
    char text[EVNAMES_CAPTURE_BYTES];
    size_t used;
    uint32_t writes;
    uint32_t fail_at;
} evnames_capture;

bool evnames_capture_write(void *context, const char *text, size_t length);

#endif
