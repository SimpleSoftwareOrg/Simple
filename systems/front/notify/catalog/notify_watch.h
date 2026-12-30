#ifndef SYSTEMS_FRONT_NOTIFY_CATALOG_NOTIFY_WATCH_H
#define SYSTEMS_FRONT_NOTIFY_CATALOG_NOTIFY_WATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum { NOTIFY_WATCH_BEGAN = NOTIFY_SCOPE * EV_SCOPE_KINDS + 8, NOTIFY_WATCH_OVER = NOTIFY_SCOPE * EV_SCOPE_KINDS + 9 };

enum {
    NOTIFY_WATCH_BYTES = 32,
    NOTIFY_WATCH_PROGRAM_BYTES = 6,
    NOTIFY_WATCH_SUBJECT_MAX = 48,
    NOTIFY_WATCH_RESERVED_BYTES = 7
};

enum {
    NOTIFY_WATCH_SLOW = 1,
    NOTIFY_WATCH_TURN = 2,
    NOTIFY_WATCH_OUTSIDE = 3,
    NOTIFY_WATCH_OFFLINE = 4,
    NOTIFY_WATCH_GROWTH = 5,
    NOTIFY_WATCH_ROOM = 6,
    NOTIFY_WATCH_FAILED = 7,
    NOTIFY_WATCH_RULE_LAST = NOTIFY_WATCH_FAILED
};

typedef struct notify_watch {
    int64_t value;
    int64_t limit;
    uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES];
    uint16_t subject_bytes;
    uint8_t rule;
    uint8_t reserved[NOTIFY_WATCH_RESERVED_BYTES];
} notify_watch;

_Static_assert(sizeof(notify_watch) == NOTIFY_WATCH_BYTES, "notify.watch_began and notify.watch_over are 32 bytes");
_Static_assert(offsetof(notify_watch, limit) == 8, "notify_watch.limit is at 8");
_Static_assert(offsetof(notify_watch, program) == 16, "notify_watch.program is at 16");
_Static_assert(offsetof(notify_watch, subject_bytes) == 22, "notify_watch.subject_bytes is at 22");
_Static_assert(offsetof(notify_watch, rule) == 24, "notify_watch.rule is at 24");
_Static_assert(offsetof(notify_watch, reserved) == 25, "notify_watch.reserved is at 25");

extern const ev_entry notify_watch_began_entry;
extern const ev_entry notify_watch_over_entry;

__attribute__((warn_unused_result)) bool notify_watch_valid(const notify_watch *event, uint32_t tail_bytes);

#endif
