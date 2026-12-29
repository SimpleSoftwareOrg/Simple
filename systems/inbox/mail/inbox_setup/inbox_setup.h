#ifndef SYSTEMS_INBOX_MAIL_INBOX_SETUP_INBOX_SETUP_H
#define SYSTEMS_INBOX_MAIL_INBOX_SETUP_INBOX_SETUP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    INBOX_SETUP_ARENA_BYTES = 262144,
    INBOX_SETUP_TEXT_BYTES = 4096,
    INBOX_SETUP_SCRATCH_BYTES = 266240,
    INBOX_SETUP_ERASE_BATCH = 64,
    INBOX_SETUP_AUDIT_ALLOWED_CAP = 2048,
    INBOX_SETUP_AUDIT_REFUSED_CAP = 2048,
    INBOX_SETUP_AUDIT_SINGLE_ROWS = 64,
    INBOX_SETUP_AUDIT_REST = 1,
    INBOX_SETUP_CONFIRM_BYTES = 45
};

typedef struct inbox_setup_audit_row {
    int64_t time_us;
    int64_t first_us;
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t person;
    uint32_t calls;
    int32_t day;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t rest;
    uint8_t reserved[6];
} inbox_setup_audit_row;

typedef struct inbox_setup_audit_book {
    uint64_t allowed_total;
    uint64_t refused_total;
    uint64_t allowed_older;
    uint64_t refused_older;
    uint32_t allowed_next;
    uint32_t refused_next;
    inbox_setup_audit_row allowed_rows[INBOX_SETUP_AUDIT_ALLOWED_CAP];
    inbox_setup_audit_row refused_rows[INBOX_SETUP_AUDIT_REFUSED_CAP];
} inbox_setup_audit_book;

typedef struct inbox_setup_state {
    inbox_setup_audit_book audit;
} inbox_setup_state;

typedef struct inbox_setup_scratch {
    _Alignas(16) unsigned char arena[INBOX_SETUP_ARENA_BYTES];
    char text[INBOX_SETUP_TEXT_BYTES];
} inbox_setup_scratch;

_Static_assert(sizeof(inbox_setup_audit_row) == 56, "inbox_setup_audit_row is 56 bytes");
_Static_assert(sizeof(inbox_setup_audit_book) == 229416, "inbox_setup_audit_book is 229416 bytes");
_Static_assert(sizeof(inbox_setup_state) == 229416, "inbox_setup_state is 229416 bytes");
_Static_assert(sizeof(inbox_setup_scratch) == INBOX_SETUP_SCRATCH_BYTES, "inbox_setup_scratch is 266240 bytes");

extern const ev_module inbox_setup_module;

__attribute__((warn_unused_result)) uint32_t inbox_setup_audit_held(const inbox_setup_audit_book *audit, bool refused);
__attribute__((warn_unused_result)) const inbox_setup_audit_row *inbox_setup_audit_newest(const inbox_setup_audit_book *audit, bool refused,
                                                                                          uint32_t back);

#endif
