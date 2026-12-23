#ifndef APPS_FACTORY_SCAN_SCAN_H
#define APPS_FACTORY_SCAN_SCAN_H

#include <stdbool.h>
#include <stddef.h>

enum { SCAN_KEY_MIN = 8, SCAN_KEY_MAX = 4096, SCAN_STRETCH = 16, SCAN_BYTES_MAX = 1048576 };

enum {
    SCAN_TOKEN_MIN = 16,
    SCAN_TOKEN_MAX = 4096,
    SCAN_TOKENS_MAX = 8,
    SCAN_LOGIN_FILE_MAX = 65536,
    SCAN_LOGIN_DEPTH = 16
};

enum { SCAN_CLEAN = 0, SCAN_FOUND = 1, SCAN_UNCHECKED = 2 };

typedef struct scan_key {
    size_t len;
    unsigned char bytes[SCAN_KEY_MAX];
} scan_key;

typedef struct scan_tokens {
    size_t count;
    bool has_refresh;
    scan_key items[SCAN_TOKENS_MAX];
} scan_tokens;

bool scan_key_take(const unsigned char *file, size_t len, scan_key *key);
bool scan_holds(const scan_key *key, const unsigned char *bytes, size_t len);
bool scan_tokens_hold(const scan_tokens *tokens, const unsigned char *bytes, size_t len);

#endif
