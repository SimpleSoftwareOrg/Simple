#ifndef LIB_DRV_BLOBS_TESTS_CRASH_KIT_H
#define LIB_DRV_BLOBS_TESTS_CRASH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/tests/fixture.h"

enum { CRASH_PART = 40, CRASH_PARTS = 3, CRASH_BODY = 200, CRASH_DURABLE_STREAM = 1, CRASH_STREAM = 4, CRASH_BODY_SEED = 9 };

__attribute__((warn_unused_result)) bool crash_prepare(void);
__attribute__((warn_unused_result)) bool crash_parts(uint32_t from);
__attribute__((warn_unused_result)) bool crash_close(void);
__attribute__((warn_unused_result)) bool crash_put(void);
__attribute__((warn_unused_result)) bool crash_stream_durable(void);
__attribute__((warn_unused_result)) bool crash_body_durable(void);
__attribute__((warn_unused_result)) bool crash_recovered(bool pushed_stream, bool pushed_body);

#endif
