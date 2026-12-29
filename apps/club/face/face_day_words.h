#ifndef APPS_CLUB_FACE_FACE_DAY_WORDS_H
#define APPS_CLUB_FACE_FACE_DAY_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/pageblocks/pageblocks.h"

extern const pageblocks_words face_words_my_shifts[1];
extern const pageblocks_words face_words_viewer_shifts[1];
extern const pageblocks_words face_words_night[1];
extern const pageblocks_words face_words_coming[1];
extern const pageblocks_words face_words_coming_later[1];
extern const pageblocks_words face_words_earlier[1];

__attribute__((warn_unused_result)) bool face_day_no_shift(uint32_t days, bool works_tonight, core_buf_t *out);

#endif
