#ifndef LIB_FMT_LANDQUESTION_SRC_LANDQUESTION_ROWS_H
#define LIB_FMT_LANDQUESTION_SRC_LANDQUESTION_ROWS_H

#include "lib/fmt/landquestion/landquestion.h"

void landquestion_rows_put(core_buf_t *into, const landquestion *question);
__attribute__((warn_unused_result)) landquestion_refusal landquestion_rows_take(core_str_t text, landquestion *question);

#endif
