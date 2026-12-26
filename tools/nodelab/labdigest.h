#ifndef TOOLS_NODELAB_LABDIGEST_H
#define TOOLS_NODELAB_LABDIGEST_H

#include "lib/base/core/buf.h"

enum { LAB_OUTPUT_BYTES = 128, LAB_DIGEST_BYTES = 80, LAB_DIGITS = 64 };

bool labdigest_output(uint64_t job, core_str_t key, core_buf_t *output);
bool labdigest_of(core_str_t output, core_buf_t *digest);

#endif
