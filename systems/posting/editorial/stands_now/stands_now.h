#ifndef SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H
#define SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

uint32_t stands_now_keys_gone(void);
bool stands_now_write(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan,
                      bool for_schedule);
void stands_now_put(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan, bool is_where);
void stands_now_put_schedule(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan);

#endif
