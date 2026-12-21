#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_TASK_ASK_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_TASK_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum { TASK_ASK_TOOLS = 1, TASK_ASK_PERSON_FIRST = 1 };

extern const declare_tool task_ask_rows[];
extern const declare_table task_ask_table;
extern const ev_module task_ask_module;

#endif
