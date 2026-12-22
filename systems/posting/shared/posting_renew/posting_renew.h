#ifndef SYSTEMS_POSTING_SHARED_POSTING_RENEW_POSTING_RENEW_H
#define SYSTEMS_POSTING_SHARED_POSTING_RENEW_POSTING_RENEW_H

#include <stdbool.h>
#include <stdint.h>

enum {
    POSTING_RENEW_NO_TOKEN = 0,
    POSTING_RENEW_KEY_MISSING = 1,
    POSTING_RENEW_CLIENT_REFUSED = 2,
    POSTING_RENEW_SIGN_IN_REFUSED = 3
};

uint8_t posting_renew_reason(bool key_missing, uint16_t http_status);
const char *posting_renew_word(uint8_t reason);
const char *posting_renew_step(uint8_t reason);

#endif
