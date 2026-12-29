#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_LOOK_DISK_LOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_LOOK_DISK_LOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_book/disk_book.h"

enum {
    DISK_LOOK_ITEMS = 32,
    DISK_LOOK_HURRY_ITEMS = 8,
    DISK_LOOK_SUM_S = 1800,
    DISK_LOOK_SECONDS = 900,
    DISK_LOOK_TEXT_MAX = 1024,
    DISK_LOOK_PLAN_BYTES = 12,
    DISK_LOOK_PLAN_RESERVED = 2
};

typedef struct disk_look_plan {
    uint32_t items;
    uint32_t waiting;
    uint8_t hurry;
    uint8_t root;
    uint8_t reserved[DISK_LOOK_PLAN_RESERVED];
} disk_look_plan;

typedef struct disk_look_ask {
    const disk_book *book;
    disk_book_due_item *room;
    int64_t now_us;
    int64_t last_read_us;
} disk_look_ask;

_Static_assert(sizeof(disk_look_plan) == DISK_LOOK_PLAN_BYTES, "disk_look_plan is 12 bytes");
_Static_assert(offsetof(disk_look_plan, items) == 0, "disk_look_plan.items at 0");
_Static_assert(offsetof(disk_look_plan, waiting) == 4, "disk_look_plan.waiting at 4");
_Static_assert(offsetof(disk_look_plan, hurry) == 8, "disk_look_plan.hurry at 8");
_Static_assert(offsetof(disk_look_plan, root) == 9, "disk_look_plan.root at 9");
_Static_assert(offsetof(disk_look_plan, reserved) == 10, "disk_look_plan.reserved at 10");

__attribute__((warn_unused_result)) bool disk_look_write(const disk_look_ask *ask, core_buf_t *into, disk_look_plan *plan);
__attribute__((warn_unused_result)) bool disk_look_fell(const disk_book_root *root, int64_t now_us);

#endif
