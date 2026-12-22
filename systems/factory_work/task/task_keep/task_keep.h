#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_TASK_KEEP_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_TASK_KEEP_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

enum { TASK_KEEP_ROWS = 64, TASK_KEEP_WAITS = 8, TASK_KEEP_ROW_RESERVED = 4 };

typedef struct task_row {
    uint64_t task_id;
    uint16_t issue_bytes;
    uint16_t title_bytes;
    uint8_t reserved[TASK_KEEP_ROW_RESERVED];
    char issue[TASK_ISSUE_REF_MAX];
    char title[TASK_TITLE_MAX];
} task_row;

typedef struct task_book {
    uint32_t count;
    uint32_t refused;
    uint64_t last_id;
    task_row rows[TASK_KEEP_ROWS];
} task_book;

typedef struct task_wait {
    uint64_t seq;
    uint64_t conn;
} task_wait;

typedef struct task_waits {
    uint32_t next;
    uint32_t reserved;
    task_wait waits[TASK_KEEP_WAITS];
} task_waits;

typedef struct task_keep_state {
    task_book book;
    task_waits waits;
} task_keep_state;

_Static_assert(sizeof(task_row) == 280, "a task row is 280 bytes");
_Static_assert(sizeof(task_book) == 17936, "the book is 17,936 bytes");
_Static_assert(sizeof(task_waits) == 136, "the ring is 136 bytes");
_Static_assert(sizeof(task_keep_state) == 18072, "the keep state is 18,072 bytes");

extern const ev_module task_keep_module;

#endif
