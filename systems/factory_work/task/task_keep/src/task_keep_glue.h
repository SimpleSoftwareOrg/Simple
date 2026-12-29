#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_SRC_TASK_KEEP_GLUE_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_SRC_TASK_KEEP_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

enum { TASK_KEEP_TURN_RESERVED = 7 };

typedef struct task_keep_sizes {
    uint32_t issue;
    uint32_t repo;
    uint32_t branch;
    uint32_t title;
} task_keep_sizes;

typedef struct task_keep_parts {
    ev_bytes issue;
    ev_bytes title;
} task_keep_parts;

typedef struct task_keep_turn {
    const ev_head *head;
    task_asked asked;
    ev_bytes tail;
    task_keep_parts parts;
    uint64_t task_id;
    uint8_t reason;
    uint8_t reserved[TASK_KEEP_TURN_RESERVED];
} task_keep_turn;

void task_keep_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void task_keep_on_task_asked(const ev_view *view, const ev_head *head, const task_asked *event, ev_out *out);

void task_keep_book_on_created(void *state, const ev_head *head, const task_created *event, ev_bytes tail);
void task_keep_book_on_refused(void *state, const ev_head *head, const task_refused *event);
void task_keep_waits_on_call_asked(void *state, const ev_head *head, const call_request *event);

__attribute__((warn_unused_result)) const task_book *task_keep_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const task_waits *task_keep_read_waits(const ev_view *view);

__attribute__((warn_unused_result)) bool task_keep_split(const task_keep_sizes *sizes, ev_bytes tail, task_keep_parts *parts);
void task_keep_list(const task_book *book, uint64_t conn, ev_out *out);
void task_keep_answer(const task_keep_turn *turn, uint64_t conn, ev_out *out);

__attribute__((warn_unused_result)) unsigned char *task_keep_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *task_keep_emit_task_created(ev_out *out, const task_created *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool task_keep_emit_task_refused(ev_out *out, const task_refused *event);

#endif
