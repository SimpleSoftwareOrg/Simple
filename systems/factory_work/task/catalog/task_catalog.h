#ifndef SYSTEMS_FACTORY_WORK_TASK_CATALOG_TASK_CATALOG_H
#define SYSTEMS_FACTORY_WORK_TASK_CATALOG_TASK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    TASK_SCOPE = 1,
    TASK_CALL_ASKED = TASK_SCOPE * EV_SCOPE_KINDS + 0,
    TASK_CALL_REPLY = TASK_SCOPE * EV_SCOPE_KINDS + 1,
    TASK_DECLARE_ROW = TASK_SCOPE * EV_SCOPE_KINDS + 2,
    TASK_CALLER_ASK = TASK_SCOPE * EV_SCOPE_KINDS + 3,
    TASK_CALLER_KNOWN = TASK_SCOPE * EV_SCOPE_KINDS + 4,
    TASK_CALLER_REFUSED = TASK_SCOPE * EV_SCOPE_KINDS + 5,
    TASK_CLOCK_TICK = TASK_SCOPE * EV_SCOPE_KINDS + 6,
    TASK_CLOCK_WAKE = TASK_SCOPE * EV_SCOPE_KINDS + 7,
    TASK_ASKED = TASK_SCOPE * EV_SCOPE_KINDS + 8,
    TASK_CREATED = TASK_SCOPE * EV_SCOPE_KINDS + 9,
    TASK_REFUSED = TASK_SCOPE * EV_SCOPE_KINDS + 10
};

enum { TASK_ASKED_BYTES = 72, TASK_CREATED_BYTES = 88, TASK_REFUSED_BYTES = 56, TASK_HASH_BYTES = 32 };

enum { TASK_ISSUE_REF_MAX = 64, TASK_REPO_MAX = 128, TASK_BRANCH_MAX = 128, TASK_TITLE_MAX = 200, TASK_TEXT_MAX = 520 };

enum { TASK_ASKED_RESERVED = 6, TASK_CREATED_RESERVED = 6, TASK_REFUSED_RESERVED = 7 };

enum { TASK_PRIORITY_LOW = 0, TASK_PRIORITY_NORMAL = 1, TASK_PRIORITY_HIGH = 2, TASK_PRIORITY_URGENT = 3 };

enum { TASK_SOURCE_ISSUE = 1, TASK_SOURCE_CLI = 2, TASK_SOURCE_RETRY = 3, TASK_SOURCE_INTERNAL = 4 };

enum {
    TASK_REFUSED_CAPACITY = 1,
    TASK_REFUSED_DUPLICATE = 2,
    TASK_REFUSED_BAD_REPO = 3,
    TASK_REFUSED_BAD_BRANCH = 4,
    TASK_REFUSED_BAD_SPEC = 5,
    TASK_REFUSED_POLICY = 6
};

enum { TASK_TOOL_STATUS = 0, TASK_TOOL_ADD = 1 };

typedef struct task_asked {
    uint64_t parent_task_id;
    uint64_t caller_id;
    uint8_t spec_hash[TASK_HASH_BYTES];
    uint64_t spec_bytes;
    uint16_t issue_ref_bytes;
    uint16_t repo_bytes;
    uint16_t branch_bytes;
    uint16_t title_bytes;
    uint8_t priority;
    uint8_t source;
    uint8_t reserved[TASK_ASKED_RESERVED];
} task_asked;

typedef struct task_created {
    uint64_t task_id;
    uint64_t parent_task_id;
    uint64_t request_seq;
    uint64_t caller_id;
    uint8_t spec_hash[TASK_HASH_BYTES];
    uint64_t spec_bytes;
    uint16_t issue_ref_bytes;
    uint16_t repo_bytes;
    uint16_t branch_bytes;
    uint16_t title_bytes;
    uint8_t priority;
    uint8_t source;
    uint8_t reserved[TASK_CREATED_RESERVED];
} task_created;

typedef struct task_refused {
    uint64_t task_id;
    uint64_t request_seq;
    uint8_t detail_hash[TASK_HASH_BYTES];
    uint8_t reason;
    uint8_t reserved[TASK_REFUSED_RESERVED];
} task_refused;

_Static_assert(sizeof(task_asked) == TASK_ASKED_BYTES, "task.asked is 72 bytes");
_Static_assert(offsetof(task_asked, issue_ref_bytes) == 56, "task.asked parts start at 56");
_Static_assert(sizeof(task_created) == TASK_CREATED_BYTES, "task.created is 88 bytes");
_Static_assert(offsetof(task_created, priority) == 80, "task.created priority is at 80");
_Static_assert(sizeof(task_refused) == TASK_REFUSED_BYTES, "task.refused is 56 bytes");
_Static_assert(offsetof(task_refused, reason) == 48, "task.refused reason is at 48");

extern const ev_entry task_asked_entry;
extern const ev_entry task_created_entry;
extern const ev_entry task_refused_entry;
extern const ev_catalog factory_task_catalog;

#endif
