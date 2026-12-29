#ifndef LIB_EDGE_DOORSIGN_DOORSIGN_H
#define LIB_EDGE_DOORSIGN_DOORSIGN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/doorsign/doortalk.h"
#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum { DOORSIGN_BESIDE_MOST = 16, DOORSIGN_WORDS_MOST = 160 };

typedef struct doorsign_words {
    core_str_t asker;
    const core_str_t *beside;
    size_t beside_count;
} doorsign_words;

typedef bool (*doorsign_words_fn)(void *context, const acts_open *act, doorsign_words *words);

typedef struct doorsign_setup {
    core_str_t address;
    core_str_t origin;
    acts_rights rights;
    const passkeys_sessions *sessions;
    const acts_waiting *acts;
    doorsign_words_fn words;
    void *context;
    doortalk_numbers *numbers;
} doorsign_setup;

typedef struct doorsign_parts {
    uint8_t key_id[PASSKEYS_ID_MOST];
    uint8_t client[ACTS_CLIENT_MOST];
    uint8_t device[ACTS_DEVICE_MOST];
    uint8_t signature[ACTS_SIGNATURE_MOST];
    uint8_t user[DOORTALK_PERSON_BYTES];
    size_t key_id_bytes;
    size_t client_bytes;
    size_t device_bytes;
    size_t signature_bytes;
    size_t user_bytes;
} doorsign_parts;

typedef struct doorsign_memory {
    doortalk_table table;
    doortalk_work work;
    doorsign_parts parts;
    doortalk_result result;
} doorsign_memory;

typedef struct doorsign_act {
    uint64_t act;
    const uint8_t *subject_digest;
    core_str_t text;
    uint16_t kind;
} doorsign_act;

typedef struct doorsign_proof {
    core_str_t address;
    core_str_t origin;
    const uint8_t *random;
    es256_bytes_t device;
    core_str_t client;
    es256_bytes_t signature;
} doorsign_proof;

void doorsign_begin(const doorsign_setup *setup, const doortalk_request *request, doorsign_memory *memory);
void doorsign_finish(const doorsign_setup *setup, const doortalk_request *request, doorsign_memory *memory);
void doorsign_not_counted(uint8_t why, doortalk_result *result);

__attribute__((warn_unused_result)) bool doorsign_challenge(const doorsign_act *act, const uint8_t random[DOORTALK_RANDOM_BYTES],
                                                            uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES]);
__attribute__((warn_unused_result)) bool doorsign_proof_ok(const doorsign_act *act, const es256_key_t *key, const doorsign_proof *proof,
                                                           passkeycheck_work *work);

#endif
