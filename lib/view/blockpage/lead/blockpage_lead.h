#ifndef LIB_VIEW_BLOCKPAGE_LEAD_BLOCKPAGE_LEAD_H
#define LIB_VIEW_BLOCKPAGE_LEAD_BLOCKPAGE_LEAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenframe/screenframe.h"

typedef struct blockpage_lead_sum {
    uint64_t total;
    bool all_read;
    bool unknown;
    uint8_t reserved[6];
} blockpage_lead_sum;

__attribute__((warn_unused_result)) uint64_t blockpage_lead_add(uint64_t left, uint64_t right);
void blockpage_lead_tally(const screenframe_source *sources, uint32_t count, blockpage_lead_sum *sum);
void blockpage_lead_words(core_buf_t *out, const core_str_t leads[2], const blockpage_lead_sum *sum, size_t limit);
void blockpage_lead_box(core_buf_t *parts, core_str_t key, bool quiet);
__attribute__((warn_unused_result)) uint32_t blockpage_lead_calm(core_buf_t *data, core_str_t key, const screenframe_source *sources, uint32_t count);

#endif
