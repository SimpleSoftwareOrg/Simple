#ifndef LIB_FMT_TREEPACK_TESTS_TREEPACK_FUZZ_RUN_H
#define LIB_FMT_TREEPACK_TESTS_TREEPACK_FUZZ_RUN_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/treepack/tests/treepack_kit.h"

void treepack_fuzz_run(const uint8_t *data, size_t size);

#endif
