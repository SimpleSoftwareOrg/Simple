#ifndef LIB_DRV_REQTIME_SRC_REQTIME_INTERNAL_H
#define LIB_DRV_REQTIME_SRC_REQTIME_INTERNAL_H

#include "lib/drv/reqtime/reqtime.h"

extern const plis_sys_t reqtime_line_seam;

void reqtime_spread(timerow *row, const reqtime_mark *from, const reqtime_mark *until);
__attribute__((warn_unused_result)) uint32_t reqtime_between(uint64_t from, uint64_t until);
void reqtime_date(const reqtime *times, timerow *row, uint64_t at_us);

__attribute__((warn_unused_result)) timerow_kind reqtime_page_kind(core_str_t lead);
void reqtime_answer_head(reqtime_conn *conn, core_str_t head);
__attribute__((warn_unused_result)) bool reqtime_tool_failed(core_str_t end);

void reqtime_put(reqtime_store *store, timerow *row);
__attribute__((warn_unused_result)) bool reqtime_store_flush(reqtime_store *store);

#endif
