#ifndef LIB_FMT_VERWIRE_TESTS_VERWIREKIT_H
#define LIB_FMT_VERWIRE_TESTS_VERWIREKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/verwire/verwire.h"

enum { VERWIREKIT_SAMPLE_BYTES = 144, VERWIREKIT_COUNTED = 96 };

typedef struct verwirekit_head {
    uint32_t length;
    uint16_t type;
    uint16_t zero;
    uint64_t number;
} verwirekit_head;

__attribute__((warn_unused_result)) uint32_t verwirekit_fixed(uint32_t type);
void verwirekit_sample(verwire_type type, verwire_message *message);
__attribute__((warn_unused_result)) uint32_t verwirekit_seal(uint8_t *bytes, const verwirekit_head *head, uint32_t body);
__attribute__((warn_unused_result)) uint32_t verwirekit_force(const verwire_message *message, uint8_t *bytes);
__attribute__((warn_unused_result)) bool verwirekit_same(const verwire_message *left, const verwire_message *right);
__attribute__((warn_unused_result)) bool verwirekit_zeros(const verwire_message *message);

#endif
