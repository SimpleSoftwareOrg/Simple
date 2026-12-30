#ifndef LIB_DRV_FIGUREFILE_SRC_FIGUREFILE_PARTS_H
#define LIB_DRV_FIGUREFILE_SRC_FIGUREFILE_PARTS_H

#include "lib/drv/figurefile/figurefile.h"

void figurefile_look(figurefile *files, uint32_t file);
__attribute__((warn_unused_result)) int64_t figurefile_ms(int64_t seconds, int64_t milliseconds);

#endif
