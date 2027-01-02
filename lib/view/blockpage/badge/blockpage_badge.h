#ifndef LIB_VIEW_BLOCKPAGE_BADGE_BLOCKPAGE_BADGE_H
#define LIB_VIEW_BLOCKPAGE_BADGE_BLOCKPAGE_BADGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

void blockpage_badge_part(core_buf_t *out, uint32_t index);
void blockpage_badge_word(core_buf_t *out, uint32_t index, uint32_t badge, bool marked);
__attribute__((warn_unused_result)) uint32_t blockpage_badge_sum(uint32_t sum, uint32_t badge);

#endif
