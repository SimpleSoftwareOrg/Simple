#ifndef LIB_SIM_PASSKEYSIM_PASSKEYSIM_H
#define LIB_SIM_PASSKEYSIM_PASSKEYSIM_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/sim/simrng/simrng.h"

enum {
    PASSKEYSIM_DEVICES = 16,
    PASSKEYSIM_KEYS = 8,
    PASSKEYSIM_HASH_BYTES = 32,
    PASSKEYSIM_MODEL_BYTES = 16,
    PASSKEYSIM_ID_BYTES = 32,
    PASSKEYSIM_SECRET_BYTES = 32,
    PASSKEYSIM_CHALLENGE_MAX = 64,
    PASSKEYSIM_CLIENT_MAX = 512,
    PASSKEYSIM_DEVICE_DATA_MAX = 164,
    PASSKEYSIM_SIGNATURE_MAX = 72
};

typedef enum { PASSKEYSIM_SYNCED = 0, PASSKEYSIM_SINGLE } passkeysim_kind;

typedef enum {
    PASSKEYSIM_NO_FAULT = 0,
    PASSKEYSIM_OTHER_ORIGIN,
    PASSKEYSIM_OTHER_ADDRESS,
    PASSKEYSIM_NOT_VERIFIED,
    PASSKEYSIM_COUNTER_STILL,
    PASSKEYSIM_WRONG_BACKUP,
    PASSKEYSIM_SIGNATURE_BIT,
    PASSKEYSIM_OLD_CHALLENGE,
    PASSKEYSIM_FOREIGN_FRAME,
    PASSKEYSIM_NO_ANSWER,
    PASSKEYSIM_FAULTS
} passkeysim_fault;

typedef enum {
    PASSKEYSIM_OK = 0,
    PASSKEYSIM_SILENT,
    PASSKEYSIM_E_ARG,
    PASSKEYSIM_E_FULL,
    PASSKEYSIM_E_NO_KEY,
    PASSKEYSIM_E_FAULT,
    PASSKEYSIM_E_CRYPTO
} passkeysim_code;

typedef struct passkeysim_key {
    uint8_t address_hash[PASSKEYSIM_HASH_BYTES];
    uint8_t id[PASSKEYSIM_ID_BYTES];
    uint8_t secret[PASSKEYSIM_SECRET_BYTES];
    uint32_t counter;
} passkeysim_key;

typedef struct passkeysim_device {
    passkeysim_key keys[PASSKEYSIM_KEYS];
    uint8_t model[PASSKEYSIM_MODEL_BYTES];
    uint8_t challenge[PASSKEYSIM_CHALLENGE_MAX];
    size_t challenge_size;
    size_t key_count;
    passkeysim_kind kind;
} passkeysim_device;

typedef struct passkeysim {
    simrng_t random;
    size_t device_count;
    passkeysim_device devices[PASSKEYSIM_DEVICES];
} passkeysim;

typedef struct passkeysim_request {
    core_str_t address;
    core_str_t origin;
    const uint8_t *challenge;
    size_t challenge_size;
    const uint8_t *id;
    passkeysim_fault fault;
} passkeysim_request;

typedef struct passkeysim_answer {
    uint8_t id[PASSKEYSIM_ID_BYTES];
    char client[PASSKEYSIM_CLIENT_MAX];
    uint8_t device[PASSKEYSIM_DEVICE_DATA_MAX];
    uint8_t signature[PASSKEYSIM_SIGNATURE_MAX];
    size_t client_size;
    size_t device_size;
    size_t signature_size;
} passkeysim_answer;

void passkeysim_init(passkeysim *sim, uint64_t seed);

__attribute__((warn_unused_result)) passkeysim_code passkeysim_add(passkeysim *sim, passkeysim_kind kind, size_t *device);

__attribute__((warn_unused_result)) passkeysim_code passkeysim_make(passkeysim *sim, size_t device, const passkeysim_request *request,
                                                                    passkeysim_answer *answer);

__attribute__((warn_unused_result)) passkeysim_code passkeysim_touch(passkeysim *sim, size_t device, const passkeysim_request *request,
                                                                     passkeysim_answer *answer);

#endif
