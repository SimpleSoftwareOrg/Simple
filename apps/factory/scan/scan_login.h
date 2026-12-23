#ifndef APPS_FACTORY_SCAN_SCAN_LOGIN_H
#define APPS_FACTORY_SCAN_SCAN_LOGIN_H

#include <stdbool.h>
#include <stddef.h>

#include "apps/factory/scan/scan.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    SCAN_LOGIN_GOOD = 0,
    SCAN_LOGIN_NO_FILE = 10,
    SCAN_LOGIN_TOO_LONG = 11,
    SCAN_LOGIN_NO_JSON = 12,
    SCAN_LOGIN_NO_REFRESH = 13,
    SCAN_LOGIN_BAD_TOKEN = 14,
    SCAN_LOGIN_TOO_MANY = 15
};

typedef struct scan_login_room {
    jpull_t parser;
    char scratch[SCAN_TOKEN_MAX];
    uint8_t fault;
} scan_login_room;

bool scan_login_take(const unsigned char *file, size_t len, scan_login_room *room, scan_tokens *tokens);

#endif
