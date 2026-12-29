#ifndef LIB_FMT_GITROWS_TESTS_GITROWS_KIT_H
#define LIB_FMT_GITROWS_TESTS_GITROWS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/gitrows/gitrows.h"

#define GITROWS_KIT_TEN "aaaaaaaaaa"
#define GITROWS_KIT_OBJECT GITROWS_KIT_TEN GITROWS_KIT_TEN GITROWS_KIT_TEN GITROWS_KIT_TEN

enum { GITROWS_KIT_PIECE = 8192, GITROWS_KIT_TEXT = 32768 };

typedef struct gitrows_kit_words {
    const char *mode;
    const char *type;
    const char *object;
    const char *size;
    const char *path;
} gitrows_kit_words;

typedef struct gitrows_kit_parts {
    const core_str_t *parts;
    size_t count;
} gitrows_kit_parts;

typedef bool gitrows_kit_reader(core_str_t text, size_t first, size_t step, core_buf_t *into);

__attribute__((warn_unused_result)) core_str_t gitrows_kit_short_listing(void);
__attribute__((warn_unused_result)) core_str_t gitrows_kit_short_contents(void);
__attribute__((warn_unused_result)) core_str_t gitrows_kit_long_listing(void);
__attribute__((warn_unused_result)) core_str_t gitrows_kit_long_contents(void);
__attribute__((warn_unused_result)) core_str_t gitrows_kit_row(const gitrows_kit_words *words);
__attribute__((warn_unused_result)) gitrows_kit_reader gitrows_kit_read_listing;
__attribute__((warn_unused_result)) gitrows_kit_reader gitrows_kit_read_contents;
__attribute__((warn_unused_result)) bool gitrows_kit_same(gitrows_kit_reader *reader, core_str_t text, size_t first, size_t step);
__attribute__((warn_unused_result)) core_str_t gitrows_kit_spell(const gitrows_kit_parts *from, const uint8_t *data, size_t size);
void gitrows_kit_require(bool holds);

#endif
