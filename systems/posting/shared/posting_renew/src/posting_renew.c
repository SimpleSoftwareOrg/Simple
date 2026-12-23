#include "systems/posting/shared/posting_renew/posting_renew.h"

enum {
    RENEW_REASONS = 4,
    RENEW_HTTP_BAD_REQUEST = 400,
    RENEW_HTTP_UNAUTHORIZED = 401,
    RENEW_HTTP_FORBIDDEN = 403
};

static const char *const renew_words[RENEW_REASONS] = {
    "the platform gave no access token",
    "a key is missing: the client id, the client secret or the refresh token",
    "the client id or the client secret was refused, or the refresh token belongs to another client id",
    "the refresh token was refused: it has run out or was taken back"
};

static const char *const renew_steps[RENEW_REASONS] = {
    "check the client id, the client secret and the refresh token",
    "put the client id, the client secret and the refresh token in place",
    "put the client id, the client secret and the refresh token of one sign-in in place",
    "sign in at the platform again and put the new refresh token in place"
};

uint8_t posting_renew_reason(bool key_missing, uint16_t http_status) {
    if (key_missing) return POSTING_RENEW_KEY_MISSING;
    if (http_status == RENEW_HTTP_UNAUTHORIZED) return POSTING_RENEW_CLIENT_REFUSED;
    if (http_status == RENEW_HTTP_BAD_REQUEST || http_status == RENEW_HTTP_FORBIDDEN) return POSTING_RENEW_SIGN_IN_REFUSED;
    return POSTING_RENEW_NO_TOKEN;
}

const char *posting_renew_word(uint8_t reason) {
    return reason < RENEW_REASONS ? renew_words[reason] : renew_words[POSTING_RENEW_NO_TOKEN];
}

const char *posting_renew_step(uint8_t reason) {
    return reason < RENEW_REASONS ? renew_steps[reason] : renew_steps[POSTING_RENEW_NO_TOKEN];
}
