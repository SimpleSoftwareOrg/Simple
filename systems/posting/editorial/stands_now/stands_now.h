#ifndef SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H
#define SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef enum stands_now_outcome {
    STANDS_NOW_NONE = 0,
    STANDS_NOW_WRITTEN = 1,
    STANDS_NOW_NO_ROOM = 2
} stands_now_outcome;

typedef struct stands_now_format {
    const char *prefix;
    const char *end;
    bool for_schedule;
    bool use_keys_gone;
    uint8_t reserved[6];
} stands_now_format;

uint32_t stands_now_keys_gone(void);
stands_now_outcome stands_now_write_with(posting_view_buf *buf, const goes_out_facts *facts,
                                         const goes_out_plan *plan, const stands_now_format *format);
stands_now_outcome stands_now_write(posting_view_buf *buf, const goes_out_facts *facts,
                                    const goes_out_plan *plan, bool for_schedule);
stands_now_outcome stands_now_put(posting_view_buf *buf, const goes_out_facts *facts,
                                  const goes_out_plan *plan, bool is_where);
stands_now_outcome stands_now_put_schedule(posting_view_buf *buf, const goes_out_facts *facts,
                                           const goes_out_plan *plan);

#endif
