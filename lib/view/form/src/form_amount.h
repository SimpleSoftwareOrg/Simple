#ifndef LIB_VIEW_FORM_SRC_FORM_AMOUNT_H
#define LIB_VIEW_FORM_SRC_FORM_AMOUNT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum form_amount_rc {
    FORM_AMOUNT_READ = 0,
    FORM_AMOUNT_UNREADABLE,
    FORM_AMOUNT_PARTED,
    FORM_AMOUNT_HUGE
} form_amount_rc;

typedef struct form_amount {
    int64_t units;
    bool minus;
    uint8_t reserved[7];
} form_amount;

__attribute__((warn_unused_result)) form_amount_rc form_amount_parse(core_str_t text, uint8_t places, form_amount *amount);

#endif
