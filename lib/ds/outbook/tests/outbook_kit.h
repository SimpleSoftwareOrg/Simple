#ifndef LIB_DS_OUTBOOK_TESTS_OUTBOOK_KIT_H
#define LIB_DS_OUTBOOK_TESTS_OUTBOOK_KIT_H

#include <stdint.h>

#include "lib/ds/outbook/outbook.h"

enum { OUTBOOK_KIT_ROWS = 4096, OUTBOOK_KIT_BYTES = 100 };

__attribute__((warn_unused_result)) outbook_digest outbook_kit_digest(uint32_t number);
__attribute__((warn_unused_result)) uint32_t outbook_kit_number(const outbook_digest *digest);
void outbook_kit_begin(outbook *book, uint32_t rows, uint64_t memory, uint64_t disk);
__attribute__((warn_unused_result)) outbook_output outbook_kit_output(uint32_t number, outbook_place place, uint64_t workspace, uint64_t used_s);
__attribute__((warn_unused_result)) outbook_rc outbook_kit_put(outbook *book, outbook_output output);
__attribute__((warn_unused_result)) const char *outbook_kit_settle(outbook *book, uint64_t now_s);

#endif
