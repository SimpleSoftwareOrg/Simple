#ifndef LIB_DS_STEPKEY_TESTS_STEPKEYKIT_H
#define LIB_DS_STEPKEY_TESTS_STEPKEYKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/stepkey/stepkey.h"

enum { STEPKEYKIT_ROWS = 8, STEPKEYKIT_ROOM = 4096 };

typedef struct stepkeykit_step {
    stepkey_step step;
    core_str_t arguments[STEPKEYKIT_ROWS];
    stepkey_pair environment[STEPKEYKIT_ROWS];
    stepkey_file inputs[STEPKEYKIT_ROWS];
    core_str_t outputs[STEPKEYKIT_ROWS];
} stepkeykit_step;

typedef struct stepkeykit_store {
    stepkey_store store;
    char room[STEPKEYKIT_ROOM];
} stepkeykit_store;

__attribute__((warn_unused_result)) stepkey_digest stepkeykit_digest(uint8_t byte);
__attribute__((warn_unused_result)) stepkey_file stepkeykit_file(const char *path, treerows_mode mode, uint8_t byte);
void stepkeykit_empty(stepkeykit_step *into);
void stepkeykit_compile(stepkeykit_step *into);
__attribute__((warn_unused_result)) stepkey_store *stepkeykit_open(stepkeykit_store *store);
__attribute__((warn_unused_result)) stepkey_digest stepkeykit_key(const stepkey_step *step);
__attribute__((warn_unused_result)) bool stepkeykit_same_digest(const stepkey_digest *left, const stepkey_digest *right);
__attribute__((warn_unused_result)) bool stepkeykit_no_digest(const stepkey_digest *digest);
__attribute__((warn_unused_result)) bool stepkeykit_same_step(const stepkey_step *left, const stepkey_step *right);

#endif
