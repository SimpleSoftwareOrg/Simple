#ifndef LIB_FMT_LANDQUESTION_SRC_LANDQUESTION_VALUES_H
#define LIB_FMT_LANDQUESTION_SRC_LANDQUESTION_VALUES_H

#include <stddef.h>

#include "lib/fmt/landquestion/landquestion.h"

typedef enum landquestion_shape {
    LANDQUESTION_AS_NOTHING = 0,
    LANDQUESTION_AS_USE,
    LANDQUESTION_AS_TREE,
    LANDQUESTION_AS_NUMBER,
    LANDQUESTION_AS_DIGEST
} landquestion_shape;

typedef struct landquestion_part {
    landquestion_shape shape;
    size_t offset;
} landquestion_part;

__attribute__((warn_unused_result)) landquestion_refusal landquestion_values_check(const landquestion *question);
void landquestion_value_put(core_buf_t *into, const landquestion *question, landquestion_part part);
__attribute__((warn_unused_result)) landquestion_refusal landquestion_value_take(core_str_t value, landquestion *question, landquestion_part part);

#endif
