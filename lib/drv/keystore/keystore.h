#ifndef LIB_DRV_KEYSTORE_KEYSTORE_H
#define LIB_DRV_KEYSTORE_KEYSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/fmt/baoread/baoread.h"
#include "lib/fmt/httpresp/httpresp.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    KEYSTORE_KEYS = KEYBOOK_KEYS,
    KEYSTORE_VALUE_MAX = KEYBOOK_VALUE_MAX,
    KEYSTORE_SOCKET_MAX = 107,
    KEYSTORE_FOLDER_MAX = 64,
    KEYSTORE_LOGIN_MAX = 64,
    KEYSTORE_TOKEN_MAX = BAOREAD_TEXT_MAX,
    KEYSTORE_ASK_BYTES = 2048,
    KEYSTORE_PIECE_BYTES = 4096,
    KEYSTORE_ANSWER_MOST = 262144,
    KEYSTORE_EVENT_BYTES = 512
};

enum {
    KEYSTORE_LIMIT_MS = 1000,
    KEYSTORE_REST_MS = 5000,
    KEYSTORE_SOON_MS = 1000,
    KEYSTORE_AWAY_MS = 1000,
    KEYSTORE_OPEN_EVERY_MS = 10000,
    KEYSTORE_SHUT_EVERY_MS = 5000,
    KEYSTORE_KEYS_EVERY_MS = 300000,
    KEYSTORE_WANTED_EVERY_MS = 30000
};

enum {
    KEYSTORE_HOLD_WINDOW_MS = 5000,
    KEYSTORE_HOLD_MOST_MS = 2600,
    KEYSTORE_HOLD_SHARE = 5,
    KEYSTORE_HOLD_AHEAD_MS = 4000,
    KEYSTORE_TURN_STEPS = 16
};

typedef enum keystore_rc {
    KEYSTORE_OK = 0,
    KEYSTORE_LOCKED,
    KEYSTORE_ABSENT,
    KEYSTORE_REFUSED,
    KEYSTORE_UNREACHABLE,
    KEYSTORE_BAD_ANSWER,
    KEYSTORE_UNUSABLE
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
    KEYSTORE_KEY_UNUSABLE = 3,
    KEYSTORE_KEY_REFUSED = 4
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

typedef enum keystore_stage {
    KEYSTORE_IDLE = 0,
    KEYSTORE_ASK_SEAL,
    KEYSTORE_ASK_TOKEN,
    KEYSTORE_ASK_VERSION,
    KEYSTORE_ASK_VALUE
} keystore_stage;

typedef struct keystore_wire {
    int32_t descriptor;
    bool open;
    bool sending;
    bool ended;
    uint8_t reserved;
    uint16_t status;
    uint16_t reserved_more;
    uint32_t received;
    size_t ask_len;
    size_t ask_sent;
    char ask[KEYSTORE_ASK_BYTES];
    char piece[KEYSTORE_PIECE_BYTES];
    http_parser_t head;
    baoread body;
} keystore_wire;

typedef struct keystore_job {
    keystore_stage stage;
    keystore_rc ended;
    uint32_t row;
    uint32_t version;
    uint64_t deadline_ms;
    core_buf_t *value;
    uint32_t steps;
    bool looks;
    bool with_keys;
    bool doubts;
    uint8_t reserved;
} keystore_job;

typedef struct keystore_clockwork {
    uint64_t look_ms;
    uint64_t keys_ms;
    uint64_t rest_ms;
    uint64_t held_ms;
    uint64_t silent_ms;
    uint32_t pause_ms;
    bool silent;
    bool owed;
    bool keys_due;
    bool dirty;
} keystore_clockwork;

typedef struct keystore {
    keystore_config config;
    keystore_wire wire;
    keystore_job job;
    keystore_clockwork clockwork;
    keystore_news now;
    keystore_news told;
    keystore_key seen[KEYSTORE_KEYS];
    drv_inlet inlet;
    size_t token_len;
    char token[KEYSTORE_TOKEN_MAX];
    char socket[KEYSTORE_SOCKET_MAX + 1];
    unsigned char held[KEYSTORE_EVENT_BYTES];
    unsigned char event[KEYSTORE_EVENT_BYTES];
} keystore;

__attribute__((warn_unused_result)) bool keystore_init(keystore *store, const keystore_config *config);
__attribute__((warn_unused_result)) bool keystore_serves(const keystore *store, core_str_t name);
__attribute__((warn_unused_result)) bool keystore_allows(const keystore *store, const keystore_ask *ask);
__attribute__((warn_unused_result)) keystore_rc keystore_fetch(keystore *store, const keystore_ask *ask, core_buf_t *value);
__attribute__((warn_unused_result)) keystore_state keystore_state_of(const keystore *store);
__attribute__((warn_unused_result)) drv keystore_driver(keystore *store);
void keystore_wipe(keystore *store);

#endif
