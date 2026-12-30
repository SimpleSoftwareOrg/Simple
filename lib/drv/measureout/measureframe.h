#ifndef LIB_DRV_MEASUREOUT_MEASUREFRAME_H
#define LIB_DRV_MEASUREOUT_MEASUREFRAME_H

#include <stdint.h>

#include "lib/mod/measure/catalog/measure_catalog.h"

enum {
    MEASUREFRAME_HEAD_BYTES = 16,
    MEASUREFRAME_BODY_MOST = sizeof(measure_machine) + MEASURE_FIGURES_MOST * sizeof(measure_figure),
    MEASUREFRAME_MOST_BYTES = MEASUREFRAME_HEAD_BYTES + MEASUREFRAME_BODY_MOST
};

typedef enum measureframe_rc {
    MEASUREFRAME_OK = 0,
    MEASUREFRAME_LENGTH,
    MEASUREFRAME_ZERO,
    MEASUREFRAME_ENTRY,
    MEASUREFRAME_BODY
} measureframe_rc;

typedef struct measureframe_record {
    const ev_entry *entry;
    const unsigned char *bytes;
    int64_t time_us;
    uint32_t len;
} measureframe_record;

__attribute__((warn_unused_result)) measureframe_rc measureframe_write(unsigned char frame[MEASUREFRAME_MOST_BYTES], uint32_t *len,
                                                                       const measureframe_record *record);
__attribute__((warn_unused_result)) measureframe_rc measureframe_read(const unsigned char *frame, uint32_t len, measureframe_record *record);

#endif
