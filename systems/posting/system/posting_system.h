#ifndef SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H
#define SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    POSTING_SYSTEM_NUMBER = 7,
    POSTING_EDITORIAL_SLOT = 1,
    POSTING_CHANNELS_SLOT = 2,
    POSTING_ASSIST_SLOT = 4,
    POSTING_EDITORIAL_INSTANCES = 20,
    POSTING_CHANNELS_INSTANCES = 17,
    POSTING_ASSIST_INSTANCES = 7,
    POSTING_SHARED_INSTANCES = 1,
    POSTING_SHARED_CONTENT_AT = 0,
    POSTING_EDITORIAL_NOTICES_AT = 18,
    POSTING_CHANNELS_SYNC_AT = 0,
    POSTING_CHANNELS_SETUP_AT = 10,
    POSTING_CHANNELS_KEYS_AT = 13,
    POSTING_EDITORIAL_TOOLS = 24,
    POSTING_CHANNELS_TOOLS = 5,
    POSTING_ASSIST_TOOLS = 13,
    POSTING_STEP_BYTES = 4194304,
    POSTING_INBOX_BYTES = 65536,
    POSTING_INBOX_INPUTS = 8
};

enum { POSTING_KEY_CHECK_BYTES = 4, POSTING_KEY_ROWS_MAX = 32 };

typedef struct posting_key_row {
    core_str_t service;
    core_str_t title;
    core_str_t hint;
    uint64_t change;
    uint64_t person;
    uint64_t seconds;
    uint32_t number;
    uint32_t account;
    uint32_t form;
    uint32_t source;
    uint8_t check_code[POSTING_KEY_CHECK_BYTES];
    bool set;
    bool removed;
    bool has_previous;
} posting_key_row;

typedef struct posting_key_room posting_key_room;

typedef struct posting_key_ask {
    core_str_t email;
    core_str_t run;
    const posting_key_row *rows;
    posting_key_room *room;
    size_t row_count;
    uint64_t person;
    bool again;
} posting_key_ask;

enum {
    POSTING_KEY_STORE_NONE = 0,
    POSTING_KEY_STORE_OPEN = 1,
    POSTING_KEY_STORE_LOCKED = 2,
    POSTING_KEY_STORE_AWAY = 3,
    POSTING_KEY_STORE_REFUSES = 4
};

enum {
    POSTING_KEY_HELD_NOT_KNOWN = 0,
    POSTING_KEY_HELD_THERE = 1,
    POSTING_KEY_HELD_MISSING = 2,
    POSTING_KEY_HELD_UNUSABLE = 3,
    POSTING_KEY_HELD_REFUSED = 4
};

typedef struct posting_key_look {
    int64_t seen_utc;
    uint8_t store;
    uint8_t held;
    uint8_t has_channel;
    uint8_t channel_on;
    uint8_t post_waits;
    uint8_t stays_off;
    uint8_t reserved[2];
    uint32_t late_limit_s;
    uint32_t reserved_end;
} posting_key_look;

extern const ev_system posting_system;
extern const declare_table posting_editorial_tools_table;
extern const declare_table posting_channels_tools_table;
extern const declare_table posting_assist_tools_table;

__attribute__((warn_unused_result)) uint32_t posting_key_owner(const void *context, core_str_t email);
__attribute__((warn_unused_result)) uint32_t posting_key_change(const void *context, uint32_t number);
__attribute__((warn_unused_result)) core_str_t posting_key_page(const void *context);
__attribute__((warn_unused_result)) const keybook_rule *posting_key_rules(size_t *count);
__attribute__((warn_unused_result)) bool posting_key_look_of(const void *context, uint32_t number, posting_key_look *look);
__attribute__((warn_unused_result)) bool posting_key_screen(const void *context, const posting_key_ask *ask, core_buf_t *text);

#endif
