#ifndef LIB_FMT_PASSKEYDATA_TESTS_EXAMPLES_H
#define LIB_FMT_PASSKEYDATA_TESTS_EXAMPLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PASSKEYDATA_EXAMPLES = 20 };

typedef struct passkeydata_example {
    const uint8_t *device;
    size_t device_size;
    const char *client;
    const char *challenge;
    uint16_t id_size;
    uint8_t flags;
    bool cross_origin;
    bool top_origin;
} passkeydata_example;

extern const passkeydata_example passkeydata_examples[PASSKEYDATA_EXAMPLES];

#endif
