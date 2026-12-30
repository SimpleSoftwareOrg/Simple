#ifndef LIB_EDGE_PASSKEYCHECK_TESTS_PASSKEYCHECK_KIT_H
#define LIB_EDGE_PASSKEYCHECK_TESTS_PASSKEYCHECK_KIT_H

#include <stdbool.h>

#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/edge/passkeycheck/tests/examples.h"

enum {
    PASSKEYCHECK_KIT_CLIENT = PASSKEYDATA_CLIENT_MAX_BYTES + 8,
    PASSKEYCHECK_KIT_DEVICE = 1400,
    PASSKEYCHECK_KIT_SIGNATURE = ES256_SIGNATURE_MAX_BYTES + 8,
    PASSKEYCHECK_KIT_COUNTER = 41,
    PASSKEYCHECK_KIT_FLAGS_AT = 32,
    PASSKEYCHECK_KIT_ID_AT = 55
};

typedef struct passkeycheck_wish {
    const char *type;
    const char *challenge;
    const char *origin;
    const char *behind;
    uint32_t counter;
    uint32_t id_size;
    uint32_t more;
    uint8_t flags;
} passkeycheck_wish;

typedef struct passkeycheck_kit {
    char client[PASSKEYCHECK_KIT_CLIENT];
    uint8_t device[PASSKEYCHECK_KIT_DEVICE];
    uint8_t signature[PASSKEYCHECK_KIT_SIGNATURE];
    uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES];
    size_t client_size;
    size_t device_size;
    size_t signature_size;
    passkeycheck_passkey stored;
    passkeycheck_question question;
    passkeycheck_answer answer;
    passkeycheck_used used;
    passkeycheck_passkey made;
} passkeycheck_kit;

extern passkeycheck_kit passkeycheck_kit_now;

extern const passkeycheck_wish passkeycheck_kit_good_touch;

extern const passkeycheck_wish passkeycheck_kit_good_new;

__attribute__((warn_unused_result)) size_t passkeycheck_kit_bytes(const char *digits, uint8_t *bytes, size_t room);

void passkeycheck_kit_build(const passkeycheck_wish *wish);

void passkeycheck_kit_sign(void);

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_kit_touch(void);

__attribute__((warn_unused_result)) passkeycheck_code passkeycheck_kit_new(void);

void passkeycheck_kit_used_example(const passkeycheck_example *example);

void passkeycheck_kit_made_example(const passkeycheck_example *example);

#endif
