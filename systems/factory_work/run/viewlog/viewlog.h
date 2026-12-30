#ifndef SYSTEMS_FACTORY_WORK_RUN_VIEWLOG_VIEWLOG_H
#define SYSTEMS_FACTORY_WORK_RUN_VIEWLOG_VIEWLOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { VIEWLOG_APPEND_MAX = 60000, VIEWLOG_TAIL_BYTES = 4, VIEWLOG_PIECE_MAX = 100 };

typedef enum viewlog_said { VIEWLOG_SAID_NONE = 0, VIEWLOG_SAID_UNIT, VIEWLOG_SAID_ROOM } viewlog_said;

typedef struct viewlog_text {
    uint64_t key;
    uint64_t first;
    uint64_t end;
    const char *text;
    uint32_t bytes;
    bool plain;
} viewlog_text;

typedef struct viewlog_cursor {
    uint64_t key;
    uint64_t sent_end;
    uint8_t dirty;
    uint8_t reserved[7];
} viewlog_cursor;

typedef struct viewlog_out {
    char *bytes;
    uint32_t cap;
    uint32_t room;
    uint32_t len;
} viewlog_out;

__attribute__((warn_unused_result)) viewlog_said viewlog_append(const viewlog_text *viewlog, viewlog_cursor *cursor, viewlog_out *sink);
void viewlog_forget(viewlog_cursor *cursor);
__attribute__((warn_unused_result)) bool viewlog_inside(core_str_t text, size_t place);

#endif
