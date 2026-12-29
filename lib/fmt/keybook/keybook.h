#ifndef LIB_FMT_KEYBOOK_KEYBOOK_H
#define LIB_FMT_KEYBOOK_KEYBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    KEYBOOK_KEYS = 32,
    KEYBOOK_NAME_MAX = 64,
    KEYBOOK_VALUE_MAX = 1024,
    KEYBOOK_HOSTS = 4,
    KEYBOOK_TEXT_MAX = 80,
    KEYBOOK_SALT_BYTES = 32,
    KEYBOOK_FINGERPRINT_BYTES = 8,
    KEYBOOK_FILE_BYTES = 69848
};

typedef enum {
    KEYBOOK_OK = 0,
    KEYBOOK_SAME,
    KEYBOOK_FULL,
    KEYBOOK_ABSENT,
    KEYBOOK_NO_PREVIOUS,
    KEYBOOK_SPENT,
    KEYBOOK_BAD_ARG,
    KEYBOOK_BAD_NAME,
    KEYBOOK_BAD_VALUE,
    KEYBOOK_BAD_BOOK,
    KEYBOOK_SHORT,
    KEYBOOK_BAD_SIZE,
    KEYBOOK_BAD_MAGIC,
    KEYBOOK_BAD_VERSION,
    KEYBOOK_BAD_SUM,
    KEYBOOK_BAD_ROW,
    KEYBOOK_NAME_TWICE,
    KEYBOOK_NO_HASH
} keybook_rc;

typedef enum {
    KEYBOOK_FORM_BOT_TOKEN = 1,
    KEYBOOK_FORM_NUMBER = 2,
    KEYBOOK_FORM_LONG_KEY = 3,
    KEYBOOK_FORM_SHORT_SECRET = 4
} keybook_form;

typedef enum {
    KEYBOOK_ACCOUNT_NONE = 0,
    KEYBOOK_ACCOUNT_TEST = 1,
    KEYBOOK_ACCOUNT_LIVE = 2,
    KEYBOOK_ACCOUNT_STAFF = 3
} keybook_account;

typedef enum {
    KEYBOOK_SOURCE_NONE = 0,
    KEYBOOK_SOURCE_PERSON = 1,
    KEYBOOK_SOURCE_SERVER = 2
} keybook_source;

typedef struct keybook_rule {
    uint32_t number;
    uint32_t host_count;
    uint32_t form;
    uint32_t account;
    const char *name;
    const char *hosts[KEYBOOK_HOSTS];
    const char *service;
    const char *title;
    const char *hint;
} keybook_rule;

typedef struct keybook_stamp {
    uint64_t person;
    uint64_t seconds;
    uint64_t change;
    uint32_t source;
    uint32_t len;
} keybook_stamp;

typedef struct keybook_slot {
    keybook_stamp stamp;
    char bytes[KEYBOOK_VALUE_MAX];
} keybook_slot;

typedef struct keybook_row {
    char name[KEYBOOK_NAME_MAX];
    uint32_t name_len;
    uint32_t reserved;
    keybook_slot current;
    keybook_slot previous;
} keybook_row;

typedef struct keybook {
    uint64_t changes;
    uint8_t salt[KEYBOOK_SALT_BYTES];
    uint32_t count;
    uint32_t reserved;
    keybook_row rows[KEYBOOK_KEYS];
} keybook;

typedef struct keybook_by {
    uint64_t person;
    uint64_t seconds;
    keybook_source source;
} keybook_by;

typedef struct keybook_fact {
    bool set;
    bool has_previous;
    uint32_t source;
    uint64_t person;
    uint64_t seconds;
    uint64_t change;
    uint8_t fingerprint[KEYBOOK_FINGERPRINT_BYTES];
} keybook_fact;

__attribute__((warn_unused_result)) bool keybook_rules_ok(const keybook_rule *rules, size_t count);
__attribute__((warn_unused_result)) bool keybook_form_ok(const keybook_rule *rule, core_str_t value);

__attribute__((warn_unused_result)) keybook_rc keybook_new(keybook *book, const uint8_t salt[KEYBOOK_SALT_BYTES]);
__attribute__((warn_unused_result)) keybook_rc keybook_set(keybook *book, core_str_t name, core_str_t value, const keybook_by *by);
__attribute__((warn_unused_result)) keybook_rc keybook_back(keybook *book, core_str_t name, const keybook_by *by);
__attribute__((warn_unused_result)) keybook_rc keybook_remove(keybook *book, core_str_t name, const keybook_by *by);
void keybook_wipe(keybook *book);

__attribute__((warn_unused_result)) core_str_t keybook_value(const keybook *book, core_str_t name);
__attribute__((warn_unused_result)) bool keybook_holds(const keybook *book, core_str_t name);
__attribute__((warn_unused_result)) keybook_rc keybook_facts(const keybook *book, core_str_t name, keybook_fact *fact);

__attribute__((warn_unused_result)) keybook_rc keybook_write(const keybook *book, uint8_t *bytes, size_t capacity, size_t *len);
__attribute__((warn_unused_result)) keybook_rc keybook_read(keybook *book, const uint8_t *bytes, size_t len);

#endif
