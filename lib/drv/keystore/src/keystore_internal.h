#ifndef LIB_DRV_KEYSTORE_SRC_KEYSTORE_INTERNAL_H
#define LIB_DRV_KEYSTORE_SRC_KEYSTORE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keystore/keystore.h"

enum {
    KEYSTORE_FAILS_BEFORE_AWAY = 2,
    KEYSTORE_PAUSE_MOST_MS = 50,
    KEYSTORE_LOOK_LIMIT_MS = 5000
};

typedef enum keystore_motion { KEYSTORE_WAITS_READ = 0, KEYSTORE_WAITS_WRITE, KEYSTORE_ANSWERED, KEYSTORE_BROKE, KEYSTORE_GARBLED } keystore_motion;

void keystore_forget(void *bytes, size_t len);
uint64_t keystore_now(const keystore *store);
bool keystore_ask_build(keystore *store);

keystore_motion keystore_wire_open(keystore *store);
keystore_motion keystore_wire_step(keystore *store);
void keystore_wire_close(keystore *store);

void keystore_job_start(keystore *store, const keystore_job *job);
bool keystore_job_run(keystore *store);
void keystore_job_end(keystore *store, keystore_rc result);
bool keystore_job_wants_write(const keystore *store);

#endif
