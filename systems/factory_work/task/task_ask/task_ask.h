#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_TASK_ASK_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_TASK_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum { TASK_ASK_TOOLS = 2, TASK_ASK_PERSON_FIRST = 1 };

enum { TASK_ASK_ARENA_BYTES = 262144, TASK_ASK_TEXT_BYTES = 4096, TASK_ASK_ISSUE_MAX = 99999999 };

typedef struct task_ask_scratch {
    _Alignas(16) unsigned char arena[TASK_ASK_ARENA_BYTES];
    char text[TASK_ASK_TEXT_BYTES];
} task_ask_scratch;

_Static_assert(sizeof(task_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");

extern const declare_tool task_ask_rows[];
extern const declare_table task_ask_table;
extern const ev_module task_ask_module;

#endif
