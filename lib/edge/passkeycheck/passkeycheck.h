#ifndef LIB_EDGE_PASSKEYCHECK_PASSKEYCHECK_H
#define LIB_EDGE_PASSKEYCHECK_PASSKEYCHECK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/passkeydata/passkeydata.h"
#include "lib/io/es256/es256.h"

enum {
    PASSKEYCHECK_HASH_BYTES = 32,
    PASSKEYCHECK_CHALLENGE_BYTES = 32,
    PASSKEYCHECK_ID_LEAST = 16,
    PASSKEYCHECK_TOUCH_DEVICE_MOST = 256
};

typedef enum {
    PASSKEYCHECK_OK = 0,
    PASSKEYCHECK_E_ARG,
    PASSKEYCHECK_E_CLIENT,
    PASSKEYCHECK_E_TYPE,
    PASSKEYCHECK_E_CHALLENGE,
    PASSKEYCHECK_E_ORIGIN,
    PASSKEYCHECK_E_FRAME,
    PASSKEYCHECK_E_DEVICE,
    PASSKEYCHECK_E_KEY_FORM,
    PASSKEYCHECK_E_ADDRESS,
    PASSKEYCHECK_E_NOT_PRESENT,
    PASSKEYCHECK_E_NOT_VERIFIED,
    PASSKEYCHECK_E_BACKUP,
    PASSKEYCHECK_E_BACKUP_CHANGED,
    PASSKEYCHECK_E_SIGNATURE,
    PASSKEYCHECK_E_COUNTER,
    PASSKEYCHECK_E_NO_KEY,
    PASSKEYCHECK_E_ID,
    PASSKEYCHECK_E_POINT,
    PASSKEYCHECK_E_INTERNAL
} passkeycheck_code;

typedef struct passkeycheck_passkey {
    es256_key_t key;
    const uint8_t *key_id;
    uint32_t counter;
    uint16_t id_size;
    uint8_t flags;
} passkeycheck_passkey;

typedef struct passkeycheck_question {
    core_str_t address;
    core_str_t origin;
    const uint8_t *challenge;
    const passkeycheck_passkey *stored;
} passkeycheck_question;

typedef struct passkeycheck_answer {
    core_str_t client;
    es256_bytes_t device;
    es256_bytes_t signature;
} passkeycheck_answer;

typedef struct passkeycheck_used {
    uint32_t counter;
    uint8_t flags;
} passkeycheck_used;

typedef struct passkeycheck_work {
    _Alignas(16) uint8_t verify[ES256_WORK_BYTES];
    uint8_t message[PASSKEYCHECK_TOUCH_DEVICE_MOST + PASSKEYCHECK_HASH_BYTES];
    char scratch[PASSKEYDATA_SCRATCH_BYTES];
} passkeycheck_work;

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_touch(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                                                         passkeycheck_work *work, passkeycheck_used *used);

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_new(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                                                       passkeycheck_work *work, passkeycheck_passkey *made);

#endif
