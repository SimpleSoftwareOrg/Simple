#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_SRC_TASK_ASK_GLUE_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_ASK_SRC_TASK_ASK_GLUE_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

void task_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void task_ask_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out);

void task_ask_refuse(const call_request *call, core_str_t text, ev_out *out);
void task_ask_tool_add(const call_request *call, args_reader *reader, ev_out *out);

__attribute__((warn_unused_result)) unsigned char *task_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *task_ask_emit_task_asked(ev_out *out, const task_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *task_ask_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *task_ask_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes);

#endif
