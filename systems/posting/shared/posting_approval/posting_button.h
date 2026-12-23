#ifndef SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_BUTTON_H
#define SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_BUTTON_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POSTING_BUTTON_BASE_MAX = 64,
    POSTING_BUTTON_SLUG_MAX = 56,
    POSTING_BUTTON_ADDRESS_MAX = 121
};

typedef enum posting_content_button_status {
    POSTING_CONTENT_BUTTON_NONE = 0,
    POSTING_CONTENT_BUTTON_ADDRESS = 1,
    POSTING_CONTENT_BUTTON_BAD_BASE = 2,
    POSTING_CONTENT_BUTTON_NO_SLUG = 3,
    POSTING_CONTENT_BUTTON_BAD_SLUG = 4
} posting_content_button_status;

typedef struct posting_content_button {
    uint8_t status;
    uint8_t len;
    char address[POSTING_BUTTON_ADDRESS_MAX];
} posting_content_button;

void posting_content_button_of(core_str_t base, core_str_t slug, posting_content_button *out);

#endif
