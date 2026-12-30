#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_KEYS_LOOK_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_KEYS_LOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/keybook/keybook.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    KEYS_LOOK_KEYS = 32,
    KEYS_LOOK_JSON_BYTES = 49152,
    KEYS_LOOK_WORDS_BYTES = 512,
    KEYS_LOOK_SCREEN_BYTES = 65536
};

typedef struct keys_look_key {
    core_str_t service;
    core_str_t title;
    core_str_t hint;
    core_str_t used_by;
    uint64_t change;
    uint64_t person;
    uint64_t seconds;
    uint32_t number;
    uint32_t account;
    uint32_t form;
    uint32_t source;
    uint8_t fingerprint[KEYBOOK_FINGERPRINT_BYTES];
    bool set;
    bool removed;
    bool has_previous;
    bool used_stopped;
} keys_look_key;

typedef struct keys_look_ask {
    core_str_t email;
    core_str_t run;
    const keys_look_key *keys;
    size_t key_count;
    uint64_t person;
    posting_zone_setting zone;
    bool has_zone;
    bool again;
} keys_look_ask;

typedef struct keys_look_words {
    core_buf_t buf;
    char bytes[KEYS_LOOK_WORDS_BYTES];
} keys_look_words;

typedef struct keys_look_room {
    a2ui_out_scratch_t scratch;
    json_writer_t writer;
    keys_look_words words;
    const keys_look_key *order[KEYS_LOOK_KEYS];
    char json[KEYS_LOOK_JSON_BYTES];
    char screen[KEYS_LOOK_SCREEN_BYTES];
} keys_look_room;

__attribute__((warn_unused_result)) bool keys_look_write(const keys_look_ask *ask, keys_look_room *room, core_buf_t *text);

#endif
