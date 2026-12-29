#ifndef LIB_SIM_PASSKEYSIM_SRC_PASSKEYSIM_INTERNAL_H
#define LIB_SIM_PASSKEYSIM_SRC_PASSKEYSIM_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/passkeysim/passkeysim.h"

enum { PASSKEYSIM_COORDINATE_BYTES = 32 };

typedef struct passkeysim_public {
    uint8_t x[PASSKEYSIM_COORDINATE_BYTES];
    uint8_t y[PASSKEYSIM_COORDINATE_BYTES];
} passkeysim_public;

typedef struct passkeysim_call {
    passkeysim_device *device;
    const passkeysim_request *request;
    passkeysim_answer *answer;
    passkeysim_key key;
    passkeysim_public made;
    uint8_t digest[PASSKEYSIM_HASH_BYTES];
    simrng_t random;
    bool new_key;
} passkeysim_call;

__attribute__((warn_unused_result)) bool passkeysim_curve_make(passkeysim_call *call);

__attribute__((warn_unused_result)) bool passkeysim_curve_sign(passkeysim_call *call);

__attribute__((warn_unused_result)) bool passkeysim_client_write(const passkeysim_call *call);

__attribute__((warn_unused_result)) bool passkeysim_device_write(const passkeysim_call *call);

__attribute__((warn_unused_result)) bool passkeysim_digest_write(passkeysim_call *call);

#endif
