#ifndef LIB_DRV_SECRETS_SECRETS_H
#define LIB_DRV_SECRETS_SECRETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/keybook/keybook.h"

typedef struct secrets_store secrets;

typedef enum { SECRETS_OK = 0, SECRETS_E_ARG, SECRETS_E_FILE, SECRETS_E_FULL, SECRETS_E_TOO_LONG, SECRETS_E_UNREAD } secrets_rc;

enum { SECRETS_KEYS = 96, SECRETS_NAME_MAX = 64, SECRETS_VALUE_MAX = 4096, SECRETS_TAKEN = 8, SECRETS_HOSTS = 4 };

typedef enum {
    SECRETS_KEY_SET = 1,
    SECRETS_KEY_BACK = 2,
    SECRETS_KEY_REMOVE = 3,
    SECRETS_KEY_RENEW = 4
} secrets_key_kind;

typedef enum {
    SECRETS_KEY_OK = 0,
    SECRETS_KEY_E_ARG,
    SECRETS_KEY_E_RULE,
    SECRETS_KEY_E_FORM,
    SECRETS_KEY_E_SAME,
    SECRETS_KEY_E_ABSENT,
    SECRETS_KEY_E_FULL,
    SECRETS_KEY_E_FILE,
    SECRETS_KEY_E_GATE,
    SECRETS_KEY_E_UNSURE,
    SECRETS_KEY_E_TWIN
} secrets_key_rc;

typedef enum {
    SECRETS_BOOK_CLOSED = 0,
    SECRETS_BOOK_READY = 1,
    SECRETS_BOOK_UNUSABLE = 2,
    SECRETS_BOOK_UNSURE = 3
} secrets_book_state;

typedef struct secrets_keys_config {
    ports_kfs_t dir;
    core_str_t file;
    ports_random_t random;
    const keybook_rule *rules;
    size_t rule_count;
} secrets_keys_config;

typedef struct secrets_change {
    secrets_key_kind kind;
    uint32_t number;
    core_str_t value;
    uint64_t person;
    uint64_t seconds;
} secrets_change;

typedef struct secrets_held {
    core_str_t name;
    core_str_t value;
} secrets_held;

typedef struct secrets_gate {
    void *context;
    bool (*passes)(void *context, const keybook_fact *facts);
} secrets_gate;

__attribute__((warn_unused_result)) secrets_rc secrets_load(secrets *store, ports_kfs_t dir, core_str_t file, core_buf_t *why);
__attribute__((warn_unused_result)) core_str_t secrets_local(const secrets *store, core_str_t name);
__attribute__((warn_unused_result)) core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host);
__attribute__((warn_unused_result)) secrets_rc secrets_take(secrets *store, core_str_t name, core_str_t host, core_str_t value);
__attribute__((warn_unused_result)) core_str_t secrets_taken(const secrets *store, core_str_t name, core_str_t host);
__attribute__((warn_unused_result)) core_str_t secrets_for_host_at(const secrets *store, core_str_t host, uint16_t position);
__attribute__((warn_unused_result)) core_str_t secrets_taken_for_host(const secrets *store, core_str_t name, core_str_t host);
__attribute__((warn_unused_result)) secrets_held secrets_held_at(const secrets *store, core_str_t host, uint16_t position);
void secrets_forget(secrets *store);

__attribute__((warn_unused_result)) secrets_rc secrets_keys_open(secrets *store, const secrets_keys_config *config, core_buf_t *why);
__attribute__((warn_unused_result)) bool secrets_keys_keep(secrets *store);
void secrets_keys_apart(secrets *store, const keybook_rule *rules, size_t count);
__attribute__((warn_unused_result)) const keybook_rule *secrets_bot_beside(const secrets *store, core_str_t name, uint16_t position);
__attribute__((warn_unused_result)) bool secrets_bot_yields(const secrets *store, const secrets_held *key, const secrets_held *beside);
__attribute__((warn_unused_result)) bool secrets_keys_shut(secrets *store, const keybook_rule *rules, size_t count);
__attribute__((warn_unused_result)) secrets_key_rc secrets_key_change(secrets *store, const secrets_change *change, keybook_fact *facts);
__attribute__((warn_unused_result)) secrets_key_rc secrets_key_change_if(secrets *store, const secrets_change *change, const secrets_gate *gate,
                                                                         keybook_fact *facts);
__attribute__((warn_unused_result)) secrets_key_rc secrets_key_facts(const secrets *store, uint32_t number, keybook_fact *facts);

typedef struct secrets_slot {
    uint16_t name_len;
    uint16_t host_len;
    uint16_t value_len;
    uint16_t used;
    char name[SECRETS_NAME_MAX];
    char host[CREDFILE_HOST_MAX];
    char value[SECRETS_VALUE_MAX];
} secrets_slot;

typedef struct secrets_keys {
    secrets_keys_config config;
    secrets_book_state state;
    uint32_t blocked;
    keybook book;
    keybook draft;
    uint8_t file[KEYBOOK_FILE_BYTES];
} secrets_keys;

struct secrets_store {
    char bytes[CREDFILE_BYTES];
    credfile index;
    secrets_slot slots[SECRETS_TAKEN];
    secrets_keys keys;
    const keybook_rule *apart;
    size_t apart_count;
};

_Static_assert(SECRETS_KEYS == CREDFILE_KEYS, "the store holds every key of a file");
_Static_assert(SECRETS_NAME_MAX == CREDFILE_KEY_MAX, "a secret's name is a key of the file");
_Static_assert(SECRETS_VALUE_MAX == CREDFILE_VALUE_MAX, "a secret's value is a value of the file");
_Static_assert(SECRETS_HOSTS == CREDFILE_HOSTS, "a secret has the hosts of its host line");
_Static_assert(SECRETS_VALUE_MAX <= UINT16_MAX && CREDFILE_HOST_MAX <= UINT16_MAX, "slot lengths fit 16 bits");
_Static_assert(SECRETS_NAME_MAX == KEYBOOK_NAME_MAX, "a key of the book has a name of the file");
_Static_assert(SECRETS_HOSTS == KEYBOOK_HOSTS, "a rule has as many hosts as a host line");

#endif
