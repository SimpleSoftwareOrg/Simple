#ifndef TOOLS_LAKE_NAMES_TESTS_LAKENAMES_KIT_H
#define TOOLS_LAKE_NAMES_TESTS_LAKENAMES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LAKENAMES_CAPTURE_BYTES = 131072 };

typedef struct lakenames_capture {
    char text[LAKENAMES_CAPTURE_BYTES];
    size_t used;
    uint32_t writes;
    uint32_t fail_at;
} lakenames_capture;

bool lakenames_capture_write(void *context, const char *text, size_t length);

#endif
