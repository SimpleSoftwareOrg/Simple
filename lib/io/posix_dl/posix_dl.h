#ifndef LIB_IO_POSIX_DL_POSIX_DL_H
#define LIB_IO_POSIX_DL_POSIX_DL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/sha256/sha256_steps.h"

enum { PDL_DIGEST_BYTES = 32, PDL_REASON_CAP = 160, PDL_FILE_MAX = 16777216, PDL_TURN_BYTES = 262144, PDL_PARTS = 8 };

typedef enum pdl_result {
    PDL_OK = 0,
    PDL_ARG,
    PDL_STATIC,
    PDL_COPY,
    PDL_SIZE,
    PDL_DIGEST,
    PDL_SHAPE,
    PDL_LOAD,
    PDL_SYMBOL,
    PDL_NUMBERS,
    PDL_CLOSE,
    PDL_GOING
} pdl_result;

typedef struct pdl_order {
    int32_t source;
    const uint8_t *digest;
    const char *symbol;
    const char *label;
    const uint32_t *numbers;
    uint32_t number_count;
} pdl_order;

typedef struct pdl_file {
    void *handle;
    const void *exported;
    size_t size;
    size_t hashed;
    unsigned char *mapped;
    sha256_steps hash;
    int32_t copy;
    uint32_t found;
    char reason[PDL_REASON_CAP];
} pdl_file;

typedef struct pdl_span {
    uintptr_t start;
    uintptr_t end;
} pdl_span;

typedef struct pdl_parts {
    pdl_span spans[PDL_PARTS];
    uint32_t count;
} pdl_parts;

__attribute__((warn_unused_result)) int32_t pdl_folder(const char *path);
__attribute__((warn_unused_result)) int32_t pdl_step(int32_t folder, const char *name);
__attribute__((warn_unused_result)) int32_t pdl_source(int32_t folder, const char *name);
__attribute__((warn_unused_result)) pdl_result pdl_open(pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_begin(pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_turn(pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_close(pdl_file *file);
__attribute__((warn_unused_result)) bool pdl_range(const pdl_file *file, pdl_span *span);
__attribute__((warn_unused_result)) bool pdl_parts_of(const pdl_file *file, pdl_parts *parts);
__attribute__((warn_unused_result)) const char *pdl_result_name(pdl_result result);
__attribute__((warn_unused_result)) bool pdl_may_pass(const pdl_file *file, pdl_result result);

#endif
