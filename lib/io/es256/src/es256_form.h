#ifndef LIB_IO_ES256_SRC_ES256_FORM_H
#define LIB_IO_ES256_SRC_ES256_FORM_H

#include <stdbool.h>

#include "lib/io/es256/es256.h"

__attribute__((warn_unused_result)) bool es256_form_read(es256_bytes_t signature, es256_bytes_t *first, es256_bytes_t *second);
#endif
