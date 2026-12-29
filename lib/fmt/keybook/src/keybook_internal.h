#ifndef LIB_FMT_KEYBOOK_SRC_KEYBOOK_INTERNAL_H
#define LIB_FMT_KEYBOOK_SRC_KEYBOOK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/keybook/keybook.h"

enum { KEYBOOK_NOT_FOUND = KEYBOOK_KEYS };

void keybook_wipe_bytes(void *memory, size_t bytes);
__attribute__((warn_unused_result)) bool keybook_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool keybook_fingerprint(const keybook *book, const keybook_row *row, uint8_t out[KEYBOOK_FINGERPRINT_BYTES]);
__attribute__((warn_unused_result)) size_t keybook_find(const keybook *book, core_str_t name);
__attribute__((warn_unused_result)) keybook_rc keybook_sound(const keybook *book);

#endif
