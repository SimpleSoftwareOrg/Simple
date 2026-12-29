#ifndef LIB_DRV_KEYSTORE_SRC_KEYSTORE_INTERNAL_H
#define LIB_DRV_KEYSTORE_SRC_KEYSTORE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keystore/keystore.h"

enum {
    KEYSTORE_PAUSE_MOST_MS = 50,
    KEYSTORE_LOOK_LIMIT_MS = 5000
};

typedef enum keystore_motion { KEYSTORE_WAITS_READ = 0, KEYSTORE_WAITS_WRITE, KEYSTORE_ANSWERED, KEYSTORE_BROKE, KEYSTORE_GARBLED } keystore_motion;

void keystore_forget(void *bytes, size_t len);
__attribute__((warn_unused_result)) uint64_t keystore_now(const keystore *store);
__attribute__((warn_unused_result)) bool keystore_ask_build(keystore *store);

__attribute__((warn_unused_result)) keystore_motion keystore_wire_open(keystore *store);
__attribute__((warn_unused_result)) keystore_motion keystore_wire_step(keystore *store);
void keystore_wire_close(keystore *store);

void keystore_job_start(keystore *store, const keystore_job *job);
__attribute__((warn_unused_result)) bool keystore_job_run(keystore *store);
void keystore_job_end(keystore *store, keystore_rc result);
__attribute__((warn_unused_result)) bool keystore_job_wants_write(const keystore *store);

__attribute__((warn_unused_result)) bool keystore_is_gone(keystore *store, keystore_rc result, uint64_t now);
void keystore_goes_away(keystore *store);

#endif
