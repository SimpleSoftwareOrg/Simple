#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_PATIENCE_OUTSIDE_PATIENCE_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_PATIENCE_OUTSIDE_PATIENCE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    OUTSIDE_PATIENCE_SHORT_MS = 5000,
    OUTSIDE_PATIENCE_LONG_TRY = 3,
    OUTSIDE_PATIENCE_OPERATIONS = 16
};

__attribute__((warn_unused_result)) uint32_t outside_patience_ms(uint32_t late, uint16_t operation, uint32_t long_ms);
__attribute__((warn_unused_result)) uint32_t outside_patience_after(uint32_t late, uint16_t operation, bool is_late);

#endif
