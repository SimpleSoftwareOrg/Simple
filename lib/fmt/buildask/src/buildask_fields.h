#ifndef LIB_FMT_BUILDASK_SRC_BUILDASK_FIELDS_H
#define LIB_FMT_BUILDASK_SRC_BUILDASK_FIELDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buildask/buildask.h"

typedef enum buildask_shape { BUILDASK_AS_DIGEST, BUILDASK_AS_NUMBER, BUILDASK_AS_WORD, BUILDASK_AS_NAME, BUILDASK_AS_TEXT } buildask_shape;

typedef struct buildask_field {
    const char *mark;
    size_t offset;
    size_t most;
    const char *const *words;
    buildask_shape shape;
    bool goes_on;
} buildask_field;

typedef struct buildask_line {
    const buildask_field *fields;
    size_t count;
} buildask_line;

__attribute__((warn_unused_result)) bool buildask_put(core_buf_t *into, const void *record, buildask_line line);
__attribute__((warn_unused_result)) bool buildask_take(core_str_t *rest, void *record, buildask_line line);
__attribute__((warn_unused_result)) bool buildask_digest_set(const buildask_digest *digest);
__attribute__((warn_unused_result)) bool buildask_digest_same(const buildask_digest *left, const buildask_digest *right);

#endif
