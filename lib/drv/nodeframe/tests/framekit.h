#ifndef LIB_DRV_NODEFRAME_TESTS_FRAMEKIT_H
#define LIB_DRV_NODEFRAME_TESTS_FRAMEKIT_H

#include <stdint.h>

#include "lib/drv/nodeframe/nodeframe.h"

enum { FRAMEKIT_ENTRIES = 4, FRAMEKIT_REPORT_BYTES = 64, FRAMEKIT_TRY_BYTES = 96, FRAMEKIT_TRIES = 32, FRAMEKIT_BODY_BYTES = 3136 };

__attribute__((warn_unused_result)) uint32_t framekit_least(unsigned char body[FRAMEKIT_BODY_BYTES], uint16_t entry);
__attribute__((warn_unused_result)) uint32_t framekit_most(unsigned char body[FRAMEKIT_BODY_BYTES], uint16_t entry);

#endif
