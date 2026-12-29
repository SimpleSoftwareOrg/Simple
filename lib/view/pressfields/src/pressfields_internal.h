#ifndef LIB_VIEW_PRESSFIELDS_SRC_PRESSFIELDS_INTERNAL_H
#define LIB_VIEW_PRESSFIELDS_SRC_PRESSFIELDS_INTERNAL_H

#include "lib/fmt/jw/jw.h"
#include "lib/view/pressfields/pressfields.h"

enum { PRESSFIELDS_CENTS = 100, PRESSFIELDS_THOUSANDTHS = 1000, PRESSFIELDS_NUMBER_BYTES = 32 };

typedef struct pressfields_put {
    json_writer_t *writer;
    core_buf_t *clean;
    form_sentence *said;
} pressfields_put;

__attribute__((warn_unused_result)) form_rc pressfields_value(const pressfields_field *field, core_str_t typed, const pressfields_put *put);
__attribute__((warn_unused_result)) bool pressfields_hundredths(core_buf_t *out, int64_t hundredths);

#endif
