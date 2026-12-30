#ifndef LIB_RT_EVLINK_TESTS_FORWARD_BODY_H
#define LIB_RT_EVLINK_TESTS_FORWARD_BODY_H

#include <stddef.h>
#include <stdint.h>

typedef enum forward_end {
    FORWARD_BROKEN = 0,
    FORWARD_REFUSED,
    FORWARD_DROPPED,
    FORWARD_READ_BACK,
    FORWARD_READ_BY_NEWER
} forward_end;

__attribute__((warn_unused_result)) forward_end forward_body_run(const uint8_t *data, size_t size);

#endif
