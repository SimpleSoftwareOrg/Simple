#ifndef LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_TWIN_H
#define LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_TWIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/tests/endpoints_bench.h"

enum { TWIN_MISMATCH = 0, TWIN_SILENT = 255 };

__attribute__((warn_unused_result)) bool twin_open(call_address own, uint16_t system_number);
__attribute__((warn_unused_result)) bool twin_open_front(void);
__attribute__((warn_unused_result)) uint8_t twin_send(const bench_record *record);
__attribute__((warn_unused_result)) uint8_t twin_step(const bench_record *record);

#endif
