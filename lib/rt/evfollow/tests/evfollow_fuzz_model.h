#ifndef LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_FUZZ_MODEL_H
#define LIB_RT_EVFOLLOW_TESTS_EVFOLLOW_FUZZ_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool evfollow_fuzz_run(const uint8_t *data, size_t size);

#endif
