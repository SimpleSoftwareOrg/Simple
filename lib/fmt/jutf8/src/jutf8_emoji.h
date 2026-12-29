/* lib/fmt/jutf8/src/jutf8_emoji.h: which code points an emoji is built from, by Unicode's own tables. */
#ifndef LIB_FMT_JUTF8_SRC_JUTF8_EMOJI_H
#define LIB_FMT_JUTF8_SRC_JUTF8_EMOJI_H

#include <stdbool.h>
#include <stdint.h>

__attribute__((warn_unused_result)) bool jutf8_takes_look(uint32_t point);
__attribute__((warn_unused_result)) bool jutf8_joins_the_next(uint32_t point);
__attribute__((warn_unused_result)) bool jutf8_joins_the_one_before(uint32_t point);

#endif
