#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_PATIENCE_TESTS_PATIENCEFX_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_PATIENCE_TESTS_PATIENCEFX_H

#include <stdint.h>

__attribute__((warn_unused_result)) uint32_t patiencefx_limit(uint32_t late, uint16_t operation, uint32_t long_ms);
__attribute__((warn_unused_result)) uint32_t patiencefx_next(uint32_t late, uint16_t operation, uint8_t outcome);

#endif
