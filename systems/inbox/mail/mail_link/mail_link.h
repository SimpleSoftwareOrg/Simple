#ifndef SYSTEMS_INBOX_MAIL_MAIL_LINK_MAIL_LINK_H
#define SYSTEMS_INBOX_MAIL_MAIL_LINK_MAIL_LINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    MAIL_LINK_ARENA_BYTES = 262144,
    MAIL_LINK_TEXT_BYTES = 4096,
    MAIL_LINK_SCRATCH_BYTES = 266240,
    MAIL_LINK_AUDIT_ALLOWED_CAP = 2048,
    MAIL_LINK_AUDIT_REFUSED_CAP = 2048,
    MAIL_LINK_AUDIT_SINGLE_ROWS = 64,
    MAIL_LINK_AUDIT_REST = 1,
    MAIL_LINK_CONFIRM_BYTES = 80
};

typedef struct mail_link_audit_row {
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
} mail_link_audit_row;

typedef struct mail_link_audit_book {
    uint64_t allowed_total;
    uint64_t refused_total;
    uint64_t allowed_older;
    uint64_t refused_older;
    uint32_t allowed_next;
    uint32_t refused_next;
    mail_link_audit_row allowed_rows[MAIL_LINK_AUDIT_ALLOWED_CAP];
    mail_link_audit_row refused_rows[MAIL_LINK_AUDIT_REFUSED_CAP];
} mail_link_audit_book;

typedef struct mail_link_state {
    mail_link_audit_book audit;
} mail_link_state;

typedef struct mail_link_scratch {
    _Alignas(16) unsigned char arena[MAIL_LINK_ARENA_BYTES];
    char text[MAIL_LINK_TEXT_BYTES];
} mail_link_scratch;

_Static_assert(sizeof(mail_link_audit_row) == 56, "mail_link_audit_row is 56 bytes");
_Static_assert(sizeof(mail_link_audit_book) == 229416, "mail_link_audit_book is 229416 bytes");
_Static_assert(sizeof(mail_link_state) == 229416, "mail_link_state is 229416 bytes");
_Static_assert(sizeof(mail_link_scratch) == MAIL_LINK_SCRATCH_BYTES, "mail_link_scratch is 266240 bytes");

extern const ev_module mail_link_module;

__attribute__((warn_unused_result)) uint32_t mail_link_audit_held(const mail_link_audit_book *audit, bool refused);
__attribute__((warn_unused_result)) const mail_link_audit_row *mail_link_audit_newest(const mail_link_audit_book *audit, bool refused,
                                                                                      uint32_t back);

#endif
