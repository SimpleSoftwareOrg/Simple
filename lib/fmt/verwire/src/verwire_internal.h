#ifndef LIB_FMT_VERWIRE_SRC_VERWIRE_INTERNAL_H
#define LIB_FMT_VERWIRE_SRC_VERWIRE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/verwire/verwire.h"

typedef struct verwire_head {
    uint32_t length;
    uint16_t type;
    uint16_t zero;
    uint64_t number;
    uint32_t body_sum;
    uint32_t head_sum;
} verwire_head;

typedef struct verwire_row {
    size_t offset;
    uint32_t fixed;
    uint32_t least;
    uint32_t most;
    bool numbered;
} verwire_row;

const verwire_row *verwire_row_of(uint32_t type);
bool verwire_values_ok(const verwire_message *message);
uint32_t verwire_crc32c(const uint8_t *bytes, size_t length);

#endif
