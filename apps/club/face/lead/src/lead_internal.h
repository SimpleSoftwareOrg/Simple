#ifndef APPS_CLUB_FACE_LEAD_SRC_LEAD_INTERNAL_H
#define APPS_CLUB_FACE_LEAD_SRC_LEAD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/lead/lead.h"
#include "lib/base/core/buf.h"

enum {
    LEAD_PLACE_BYTES = 96,
    LEAD_TIME_BYTES = 48,
    LEAD_DAY_BYTES = 80,
    LEAD_SUFFIX_BYTES = 48,
    LEAD_ELLIPSIS_BYTES = 3
};

bool lead_text_valid_utf8(core_str_t text);
void lead_text_put_clean(core_buf_t *target, core_str_t source, size_t room);
core_str_t lead_text_clean_into(core_str_t source, char *storage, size_t capacity);
bool lead_text_in_emoji(core_str_t text, size_t place);

#endif
