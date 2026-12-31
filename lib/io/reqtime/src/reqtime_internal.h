#ifndef LIB_IO_REQTIME_SRC_REQTIME_INTERNAL_H
#define LIB_IO_REQTIME_SRC_REQTIME_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/io/reqtime/reqtime.h"

void reqtime_spread(timerow *row, const reqtime_mark *from, const reqtime_mark *until);
__attribute__((warn_unused_result)) uint32_t reqtime_between(uint64_t from, uint64_t until);

__attribute__((warn_unused_result)) timerow_kind reqtime_conn_kind(const reqtime_conn *conn);
void reqtime_ahead_add(reqtime_conn *conn, core_str_t bytes);
void reqtime_answer_head(reqtime_conn *conn, core_str_t head);
void reqtime_tool_ends(reqtime_conn *conn, core_str_t offered);
void reqtime_tail_add(reqtime_tail *tail, core_str_t bytes);
void reqtime_say_add(reqtime_say *say, core_str_t bytes);

void reqtime_put(reqtime_store *store, timerow *row, uint16_t layout);
void reqtime_lose(reqtime_store *store, uint32_t count);
__attribute__((warn_unused_result)) reqtime_kept reqtime_store_flush(reqtime_store *store);

__attribute__((warn_unused_result)) bool reqtime_tap_has_room(const reqtime *times, int64_t told_us);

__attribute__((warn_unused_result)) bool reqtime_day_name(int64_t day, core_buf_t *name);

#endif
