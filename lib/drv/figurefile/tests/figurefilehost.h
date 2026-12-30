#ifndef LIB_DRV_FIGUREFILE_TESTS_FIGUREFILEHOST_H
#define LIB_DRV_FIGUREFILE_TESTS_FIGUREFILEHOST_H

#include <stdbool.h>
#include <stdint.h>

enum { FIGUREFILEHOST_FILE_BYTES = 1024 * 1024, FIGUREFILEHOST_TURNS = 12, FIGUREFILEHOST_TURN_MS = 2500 };

__attribute__((warn_unused_result)) uint64_t figurefilehost_run(bool with_figures, unsigned char *into);

#endif
