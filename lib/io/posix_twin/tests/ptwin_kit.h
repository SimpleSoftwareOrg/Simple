#ifndef POSIX_TWIN_TESTS_PTWIN_KIT_H
#define POSIX_TWIN_TESTS_PTWIN_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_twin/posix_twin.h"

enum { PTWIN_KIT_PAGE = PTWIN_PAGE_BYTES, PTWIN_KIT_WRITE_MOST = 64 };

typedef struct ptwin_kit_write {
    size_t offset;
    size_t len;
    uint8_t byte;
} ptwin_kit_write;

__attribute__((warn_unused_result)) uint64_t ptwin_kit_random(uint64_t *seed, uint64_t below);
__attribute__((warn_unused_result)) ptwin_kit_write ptwin_kit_any_write(uint64_t *seed, size_t view_bytes);
void ptwin_kit_put(uint8_t *view, ptwin_kit_write what);

#endif
