#ifndef APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_H
#define APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/face_collect_day.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/press/press.h"

enum { PRESS_ENDS_BYTES = 12288, PRESS_ENDS_MARK_BYTES = 8, PRESS_ENDS_SIGNS_ROOM = 2 * PRESS_ENDS_MARK_BYTES + 1, PRESS_ENDS_TITLE_BYTES = 120 };

typedef struct press_ends_from {
    const press_book *book;
    face_day_from days;
    core_str_t audience;
    bool (*is_off)(const void *closed, const char *page);
    const void *closed;
    bool press_on;
    uint8_t reserved[7];
} press_ends_from;

__attribute__((warn_unused_result)) bool press_ends_is_mark_of(core_str_t audience, uint32_t person, const uint8_t mark[PRESS_ENDS_MARK_BYTES]);
__attribute__((warn_unused_result)) bool press_ends_signs(core_str_t audience, uint32_t person, core_buf_t *signs);
void press_ends_write(core_buf_t *out, const press_ends_from *from, core_str_t was, const face_day_ask *asker);
__attribute__((warn_unused_result)) bool press_ends_fit(const core_buf_t *lines, size_t most, core_str_t ends);
__attribute__((warn_unused_result)) core_str_t press_ends_person(core_str_t ends);
void press_ends_splice(core_buf_t *lines, core_str_t ends);
__attribute__((warn_unused_result)) bool press_ends_goes_with(core_str_t *from);
__attribute__((warn_unused_result)) bool press_ends_is_open(const press_book *book, uint32_t person, core_str_t was);

#endif
