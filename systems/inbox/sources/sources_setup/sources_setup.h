#ifndef SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_SOURCES_SETUP_H
#define SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_SOURCES_SETUP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    SOURCES_SETUP_ARENA_BYTES = 262144,
    SOURCES_SETUP_TEXT_BYTES = 4096,
    SOURCES_SETUP_SCRATCH_BYTES = 266240,
    SOURCES_SETUP_PEOPLE_CAP = 128,
    SOURCES_SETUP_OWNERS_MAX = 4,
    SOURCES_SETUP_TEXT_MAX = 64,
    SOURCES_SETUP_OWNER_EMAIL_MIN = 3,
    SOURCES_SETUP_HAS_NAME = 1,
    SOURCES_SETUP_HAS_EMAIL = 2,
    SOURCES_SETUP_HAS_ACTIVE = 4,
    SOURCES_SETUP_ROLE_NONE = 0,
    SOURCES_SETUP_ROLE_STAFF = 1,
    SOURCES_SETUP_ROLE_OWNER = 2,
    SOURCES_SETUP_AUDIT_ALLOWED_CAP = 2048,
    SOURCES_SETUP_AUDIT_REFUSED_CAP = 2048,
    SOURCES_SETUP_AUDIT_SINGLE_ROWS = 64,
    SOURCES_SETUP_AUDIT_REST = 1,
    SOURCES_SETUP_FLAGS_COUNT = 4
};

typedef struct sources_setup_person {
    uint32_t number;
    uint8_t active;
    uint8_t name_bytes;
    uint8_t email_bytes;
    uint8_t held;
    uint64_t name_seq;
    uint64_t email_seq;
    uint64_t active_seq;
    char name[SOURCES_SETUP_TEXT_MAX];
    char email[SOURCES_SETUP_TEXT_MAX];
} sources_setup_person;

typedef struct sources_setup_roles_book {
    sources_setup_person people[SOURCES_SETUP_PEOPLE_CAP];
    char owners[SOURCES_SETUP_OWNERS_MAX][SOURCES_SETUP_TEXT_MAX];
    uint8_t owner_bytes[SOURCES_SETUP_OWNERS_MAX];
    uint32_t owner_count;
    uint32_t unapplied;
    uint32_t owners_held;
    uint64_t owners_seq;
} sources_setup_roles_book;

typedef struct sources_setup_audit_row {
    int64_t time_us;
    int64_t first_us;
    uint8_t subject[16];
    uint32_t person;
    uint32_t calls;
    int32_t day;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t rest;
    uint8_t reserved[6];
} sources_setup_audit_row;

typedef struct sources_setup_audit_book {
    uint64_t allowed_total;
    uint64_t refused_total;
    uint64_t allowed_older;
    uint64_t refused_older;
    uint32_t allowed_next;
    uint32_t refused_next;
    sources_setup_audit_row allowed_rows[SOURCES_SETUP_AUDIT_ALLOWED_CAP];
    sources_setup_audit_row refused_rows[SOURCES_SETUP_AUDIT_REFUSED_CAP];
} sources_setup_audit_book;

typedef struct sources_setup_config_book {
    uint8_t saved_workers[SOURCES_SUBMIT_WORKERS_MAX][SOURCES_HASH_BYTES];
    uint32_t saved_worker_count;
    uint8_t disabled[SOURCES_SETUP_FLAGS_COUNT];
} sources_setup_config_book;

typedef struct sources_setup_state {
    sources_setup_roles_book roles;
    sources_setup_audit_book audit;
    sources_setup_config_book config;
} sources_setup_state;

typedef struct sources_setup_scratch {
    _Alignas(16) unsigned char arena[SOURCES_SETUP_ARENA_BYTES];
    char text[SOURCES_SETUP_TEXT_BYTES];
} sources_setup_scratch;

_Static_assert(sizeof(sources_setup_person) == 160, "sources_setup_person is 160 bytes");
_Static_assert(sizeof(sources_setup_roles_book) == 20760, "sources_setup_roles_book is 20760 bytes");
_Static_assert(sizeof(sources_setup_audit_row) == 56, "sources_setup_audit_row is 56 bytes");
_Static_assert(sizeof(sources_setup_audit_book) == 229416, "sources_setup_audit_book is 229416 bytes");
_Static_assert(sizeof(sources_setup_config_book) == 136, "sources_setup_config_book is 136 bytes");
_Static_assert(sizeof(sources_setup_scratch) == SOURCES_SETUP_SCRATCH_BYTES,
               "sources_setup_scratch is 266240 bytes");

extern const ev_module sources_setup_module;

__attribute__((warn_unused_result)) uint32_t sources_setup_audit_held(const sources_setup_audit_book *audit, bool refused);
__attribute__((warn_unused_result)) const sources_setup_audit_row *sources_setup_audit_newest(const sources_setup_audit_book *audit, bool refused,
                                                                                              uint32_t back);
__attribute__((warn_unused_result)) bool sources_setup_source_enabled(const sources_setup_config_book *config, uint8_t channel);

#endif
