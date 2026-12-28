#ifndef LIB_DRV_KEYSTORE_KEYSTORE_H
#define LIB_DRV_KEYSTORE_KEYSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    KEYSTORE_KEYS = KEYBOOK_KEYS,
    KEYSTORE_VALUE_MAX = KEYBOOK_VALUE_MAX,
    KEYSTORE_SOCKET_MAX = 107,
    KEYSTORE_FOLDER_MAX = 64,
    KEYSTORE_LOGIN_MAX = 64,
    KEYSTORE_TOKEN_MAX = 1024,
    KEYSTORE_ASK_BYTES = 2048,
    KEYSTORE_ANSWER_BYTES = 16384,
    KEYSTORE_EVENT_BYTES = 512
};

enum {
    KEYSTORE_LIMIT_MS = 1000,
    KEYSTORE_REST_MS = 5000,
    KEYSTORE_OPEN_EVERY_MS = 10000,
    KEYSTORE_SHUT_EVERY_MS = 5000,
    KEYSTORE_KEYS_EVERY_MS = 300000,
    KEYSTORE_EAGER_MS = 600000
};

typedef enum keystore_rc {
    KEYSTORE_OK = 0,
    KEYSTORE_LOCKED,
    KEYSTORE_ABSENT,
    KEYSTORE_REFUSED,
    KEYSTORE_UNREACHABLE,
    KEYSTORE_BAD_ANSWER
} keystore_rc;

typedef enum keystore_state {
    KEYSTORE_NOT_KNOWN = 0,
    KEYSTORE_IS_OPEN = 1,
    KEYSTORE_IS_LOCKED = 2,
    KEYSTORE_IS_AWAY = 3,
    KEYSTORE_REFUSES_US = 4
} keystore_state;

typedef enum keystore_held {
    KEYSTORE_KEY_NOT_KNOWN = 0,
    KEYSTORE_KEY_THERE = 1,
    KEYSTORE_KEY_MISSING = 2,
    KEYSTORE_KEY_UNUSABLE = 3
} keystore_held;

typedef struct keystore_key {
    uint32_t version;
    keystore_held held;
} keystore_key;

typedef struct keystore_news {
    int64_t at_utc;
    keystore_state state;
    uint32_t reserved;
    keystore_key keys[KEYSTORE_KEYS];
} keystore_news;

typedef struct keystore_events {
    uint16_t system;
    uint16_t kind;
    uint32_t reserved;
    uint32_t (*write)(const keystore_news *news, unsigned char *bytes, uint32_t capacity);
} keystore_events;

typedef struct keystore_ask {
    core_str_t name;
    core_str_t host;
} keystore_ask;

typedef struct keystore_config {
    evhost *host;
    const punix_sys_t *sys;
    void *sys_context;
    ports_clock_t mono;
    ports_wall_t wall;
    core_str_t socket;
    core_str_t folder;
    core_str_t role;
    core_str_t secret;
    const keybook_rule *rules;
    size_t rule_count;
    keystore_events events;
} keystore_config;

typedef struct keystore keystore;

bool keystore_init(keystore *store, const keystore_config *config);
bool keystore_serves(const keystore *store, core_str_t name);
keystore_rc keystore_fetch(keystore *store, const keystore_ask *ask, core_buf_t *value);
keystore_state keystore_state_of(const keystore *store);
drv keystore_driver(keystore *store);
void keystore_wipe(keystore *store);

#endif
