#ifndef SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_HOLD_SRC_PROJECTS_HOLD_GLUE_H
#define SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_HOLD_SRC_PROJECTS_HOLD_GLUE_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/projects/projects_hold/projects_hold.h"

void projects_hold_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

__attribute__((warn_unused_result)) const project_book *projects_hold_read_book(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *projects_hold_emit_held(ev_out *out, const project_held *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *projects_hold_emit_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
