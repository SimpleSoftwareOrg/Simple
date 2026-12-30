#ifndef LIB_DRV_MEASUREOUT_TESTS_MEASUREFRAME_KIT_H
#define LIB_DRV_MEASUREOUT_TESTS_MEASUREFRAME_KIT_H

#include <stdbool.h>

#include "lib/drv/measureout/measureframe.h"

enum { MEASUREFRAME_KIT_ENTRIES = 11 };

__attribute__((warn_unused_result)) measureframe_record measureframe_kit_record(uint16_t place, bool most);

#endif
