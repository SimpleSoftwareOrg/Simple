#ifndef LIB_VIEW_BLOCKPAGE_WORDS_BLOCKPAGE_WORDS_H
#define LIB_VIEW_BLOCKPAGE_WORDS_BLOCKPAGE_WORDS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

__attribute__((warn_unused_result)) bool blockpage_says(core_str_t words);
void blockpage_clean(core_buf_t *out, core_str_t words, size_t most);

#endif
