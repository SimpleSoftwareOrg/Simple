#ifndef LIB_IO_ES256_TESTS_EXAMPLES_H
#define LIB_IO_ES256_TESTS_EXAMPLES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/es256/es256.h"

enum { ES256_EXAMPLES = 10, ES256_EXAMPLE_MESSAGE_BYTES = 69 };

typedef struct es256_example_t {
    const char *name;
    uint8_t x[ES256_COORDINATE_BYTES];
    uint8_t y[ES256_COORDINATE_BYTES];
    uint8_t message[ES256_EXAMPLE_MESSAGE_BYTES];
    uint8_t signature[ES256_SIGNATURE_MAX_BYTES];
    size_t signature_size;
} es256_example_t;

extern const es256_example_t es256_examples[ES256_EXAMPLES];
#endif
