#ifndef LIB_VIEW_FACE_FACE_WORDS_H
#define LIB_VIEW_FACE_FACE_WORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { FACE_WORDS_BYTES = 40, FACE_WORDS_CLOCK_MINUTES = 1440, FACE_WORDS_DECIMALS_MOST = 3 };

typedef struct face_words {
    int32_t today;
    int32_t base_offset_s;
    char place[FACE_WORDS_BYTES];
} face_words;

__attribute__((warn_unused_result)) core_str_t face_words_number(face_words *words, int64_t value);
__attribute__((warn_unused_result)) core_str_t face_words_decimal(face_words *words, int64_t value, uint32_t decimals);
__attribute__((warn_unused_result)) core_str_t face_words_money(face_words *words, int64_t cents);
__attribute__((warn_unused_result)) core_str_t face_words_day(face_words *words, int64_t day);
__attribute__((warn_unused_result)) core_str_t face_words_clock(face_words *words, int64_t minutes);
__attribute__((warn_unused_result)) core_str_t face_words_moment(face_words *words, int64_t utc);
__attribute__((warn_unused_result)) core_str_t face_words_told(void *context, uint8_t kind, int64_t value);
__attribute__((warn_unused_result)) core_str_t face_words_plain(void *context, uint8_t kind, int64_t value);

#endif
