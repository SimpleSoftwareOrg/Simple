#ifndef LIB_DS_STEPKEY_STEPKEY_H
#define LIB_DS_STEPKEY_STEPKEY_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"
#include "lib/fmt/boxargs/boxargs.h"

enum { STEPKEY_FORM = 1, STEPKEY_DIGEST_BYTES = 32 };

typedef enum stepkey_refusal {
    STEPKEY_FINE = 0,
    STEPKEY_OTHER_FORM,
    STEPKEY_NO_KIND,
    STEPKEY_NO_LIMIT,
    STEPKEY_NO_DIGEST,
    STEPKEY_BAD_TEXT,
    STEPKEY_BAD_NAME,
    STEPKEY_BAD_PATH,
    STEPKEY_BAD_MODE,
    STEPKEY_NOT_SORTED,
    STEPKEY_TWICE,
    STEPKEY_NO_ROOM,
    STEPKEY_BROKEN,
    STEPKEY_NO_HASH
} stepkey_refusal;

typedef struct stepkey_digest {
    uint8_t bytes[STEPKEY_DIGEST_BYTES];
} stepkey_digest;

typedef struct stepkey_pair {
    core_str_t name;
    core_str_t value;
} stepkey_pair;

typedef struct stepkey_file {
    core_str_t path;
    uint64_t mode;
    stepkey_digest digest;
} stepkey_file;

typedef struct stepkey_step {
    uint64_t form;
    uint64_t kind;
    core_str_t *arguments;
    size_t argument_count;
    stepkey_pair *environment;
    size_t environment_count;
    stepkey_file *inputs;
    size_t input_count;
    core_str_t *outputs;
    size_t output_count;
    stepkey_digest box;
    stepkey_digest filter;
    stepkey_digest tools;
    boxargs_limits limits;
} stepkey_step;

typedef struct stepkey_result {
    stepkey_file *outputs;
    size_t output_count;
    uint64_t exit_code;
    stepkey_digest texts;
} stepkey_result;

typedef struct stepkey_store {
    char *room;
    size_t room_bytes;
    core_str_t bytes;
} stepkey_store;

void stepkey_sort(stepkey_step *step);
__attribute__((warn_unused_result)) stepkey_refusal stepkey_make(const stepkey_step *step, stepkey_store *store, stepkey_digest *key);
__attribute__((warn_unused_result)) stepkey_refusal stepkey_read(core_str_t bytes, stepkey_step *step);

void stepkey_result_sort(stepkey_result *result);
__attribute__((warn_unused_result)) stepkey_refusal stepkey_result_digest(const stepkey_result *result, stepkey_store *store, stepkey_digest *digest);

#endif
