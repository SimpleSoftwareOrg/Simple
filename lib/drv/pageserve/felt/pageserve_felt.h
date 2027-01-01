#ifndef LIB_DRV_PAGESERVE_FELT_PAGESERVE_FELT_H
#define LIB_DRV_PAGESERVE_FELT_PAGESERVE_FELT_H

#include <stdint.h>

#include "lib/drv/webhead/webhead.h"
#include "lib/io/reqtime/row/timetap.h"

enum { PAGESERVE_FELT_TAPS = 4, PAGESERVE_FELT_LONGEST_MS = 3600000 };

typedef struct pageserve_felt {
    timetap taps[PAGESERVE_FELT_TAPS];
    uint32_t count;
    uint32_t reserved;
} pageserve_felt;

void pageserve_felt_read(webhead_bytes value, pageserve_felt *felt);
void pageserve_felt_links(webhead_bytes value, pageserve_felt *felt);

#endif
