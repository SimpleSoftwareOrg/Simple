#ifndef LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_FUZZ_MODEL_H
#define LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_FUZZ_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((warn_unused_result)) bool evfollow_fuzz_run(const uint8_t *data, size_t size);

#endif
