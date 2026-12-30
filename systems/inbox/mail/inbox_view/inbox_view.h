#ifndef SYSTEMS_INBOX_MAIL_INBOX_VIEW_INBOX_VIEW_H
#define SYSTEMS_INBOX_MAIL_INBOX_VIEW_INBOX_VIEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum {
    INBOX_VIEW_PEOPLE_CAP = 128,
    INBOX_VIEW_OWNERS_MAX = 4,
    INBOX_VIEW_TEXT_MAX = 64,
    INBOX_VIEW_OWNER_EMAIL_MIN = 3,
    INBOX_VIEW_HAS_NAME = 1,
    INBOX_VIEW_HAS_EMAIL = 2,
    INBOX_VIEW_HAS_ACTIVE = 4
};

enum {
    INBOX_VIEW_ROLE_NONE = 0,
    INBOX_VIEW_ROLE_STAFF = 1,
    INBOX_VIEW_ROLE_OWNER = 2
};

enum {
    INBOX_VIEW_GRANTS_CAP = 64,
    INBOX_VIEW_ERASED_CAP = 256,
    INBOX_VIEW_AUDIT_ALLOWED_CAP = 2048,
    INBOX_VIEW_AUDIT_REFUSED_CAP = 2048,
    INBOX_VIEW_AUDIT_SINGLE_ROWS = 64,
    INBOX_VIEW_AUDIT_REST = 1
};

enum {
    INBOX_VIEW_INLINE_BYTES = 24000,
    INBOX_VIEW_INLINE_ROWS = 50,
    INBOX_VIEW_BLOB_PARTS_MAX = 4,
    INBOX_VIEW_BLOB_CAP = 261920,
    INBOX_VIEW_LINE_CAP = 512,
    INBOX_VIEW_SCRATCH_BYTES = 262432
};

enum {
    INBOX_VIEW_VISIBLE_ALLOWED = 1,
    INBOX_VIEW_VISIBLE_REFUSED = 2,
    INBOX_VIEW_VISIBLE_NOT_FOUND = 3
};

typedef struct inbox_view_person {
    uint32_t number;
    uint8_t active;
    uint8_t name_bytes;
    uint8_t email_bytes;
    uint8_t held;
    uint64_t name_seq;
    uint64_t email_seq;
    uint64_t active_seq;
    char name[INBOX_VIEW_TEXT_MAX];
    char email[INBOX_VIEW_TEXT_MAX];
} inbox_view_person;

typedef struct inbox_view_roles_book {
    inbox_view_person people[INBOX_VIEW_PEOPLE_CAP];
    char owners[INBOX_VIEW_OWNERS_MAX][INBOX_VIEW_TEXT_MAX];
    uint8_t owner_bytes[INBOX_VIEW_OWNERS_MAX];
    uint32_t owner_count;
    uint32_t unapplied;
    uint32_t owners_held;
    uint64_t owners_seq;
} inbox_view_roles_book;

typedef struct inbox_view_caller {
    uint32_t person;
    uint8_t caller_class;
    uint8_t role;
    bool active;
    uint8_t reserved;
} inbox_view_caller;

typedef struct inbox_view_grant {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t end_utc;
    uint32_t person;
    uint8_t enabled;
    uint8_t used;
    uint8_t reserved[2];
} inbox_view_grant;

typedef struct inbox_view_erased {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t erased_utc;
    uint32_t person;
    uint8_t used;
    uint8_t reserved[3];
} inbox_view_erased;

typedef struct inbox_view_access_book {
    inbox_view_grant grants[INBOX_VIEW_GRANTS_CAP];
    inbox_view_erased erased[INBOX_VIEW_ERASED_CAP];
    uint32_t grant_count;
    uint32_t erased_count;
    uint32_t unapplied;
    uint32_t reserved;
} inbox_view_access_book;

typedef struct inbox_view_audit_row {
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
} inbox_view_audit_row;

typedef struct inbox_view_audit_book {
    uint64_t allowed_total;
    uint64_t refused_total;
    uint64_t allowed_older;
    uint64_t refused_older;
    uint32_t allowed_next;
    uint32_t refused_next;
    inbox_view_audit_row allowed_rows[INBOX_VIEW_AUDIT_ALLOWED_CAP];
    inbox_view_audit_row refused_rows[INBOX_VIEW_AUDIT_REFUSED_CAP];
} inbox_view_audit_book;

typedef struct inbox_view_audit_filter {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t person;
    int32_t from_day;
    int32_t to_day;
    uint8_t show_refused;
    uint8_t action;
    uint8_t flags;
    uint8_t reserved;
} inbox_view_audit_filter;

typedef struct inbox_view_state {
    inbox_view_roles_book roles;
    inbox_view_access_book access;
    inbox_view_audit_book audit;
} inbox_view_state;

typedef struct inbox_view_scratch {
    _Alignas(8) unsigned char blob[INBOX_VIEW_BLOB_CAP];
    char line[INBOX_VIEW_LINE_CAP];
} inbox_view_scratch;

_Static_assert(sizeof(inbox_view_person) == 160, "inbox_view_person is 160 bytes");
_Static_assert(sizeof(inbox_view_roles_book) == 20760, "inbox_view_roles_book is 20760 bytes");
_Static_assert(sizeof(inbox_view_grant) == 32, "inbox_view_grant is 32 bytes");
_Static_assert(sizeof(inbox_view_erased) == 32, "inbox_view_erased is 32 bytes");
_Static_assert(sizeof(inbox_view_access_book) == 10256, "inbox_view_access_book is 10256 bytes");
_Static_assert(sizeof(inbox_view_audit_row) == 56, "inbox_view_audit_row is 56 bytes");
_Static_assert(sizeof(inbox_view_audit_book) == 229416, "inbox_view_audit_book is 229416 bytes");
_Static_assert(sizeof(inbox_view_state) == 260432, "inbox_view_state is 260432 bytes");
_Static_assert(sizeof(inbox_view_scratch) == INBOX_VIEW_SCRATCH_BYTES, "inbox_view_scratch is 262432 bytes");

extern const ev_module inbox_view_module;

__attribute__((warn_unused_result)) inbox_view_caller inbox_view_caller_of(const inbox_view_roles_book *roles, const call_ticket *ticket);
__attribute__((warn_unused_result)) bool inbox_view_has_grant(const inbox_view_access_book *access, uint32_t person,
                                                              const uint8_t thread_id[MAIL_ID_BYTES], int64_t now_utc);
__attribute__((warn_unused_result)) bool inbox_view_thread_erased(const inbox_view_access_book *access, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool inbox_view_thread_expired(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES]);
typedef struct inbox_view_verdict_query {
    const mail_messages_book *messages;
    const inbox_view_access_book *access;
    const inbox_view_caller *caller;
    const uint8_t *thread_id;
    int64_t now_utc;
} inbox_view_verdict_query;

typedef struct inbox_view_wait_span {
    uint32_t count;
    uint32_t reserved;
    int64_t oldest_utc;
    int64_t newest_utc;
} inbox_view_wait_span;

__attribute__((warn_unused_result)) uint8_t inbox_view_thread_verdict(const mail_messages_book *messages, const inbox_view_access_book *access,
                                                                      const inbox_view_caller *caller, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t inbox_view_thread_verdict_at(const inbox_view_verdict_query *query);
__attribute__((warn_unused_result)) bool inbox_view_thread_waiting(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES],
                                                                   inbox_view_wait_span *span);
__attribute__((warn_unused_result)) int32_t inbox_view_audit_day(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t inbox_view_audit_held(const inbox_view_audit_book *audit, bool refused);
__attribute__((warn_unused_result)) const inbox_view_audit_row *inbox_view_audit_newest(const inbox_view_audit_book *audit, bool refused,
                                                                                        uint32_t back);
__attribute__((warn_unused_result)) bool inbox_view_audit_matches(const inbox_view_audit_row *row, const inbox_view_audit_filter *filter);
__attribute__((warn_unused_result)) const char *inbox_view_action_name(uint8_t action);
__attribute__((warn_unused_result)) const char *inbox_view_outcome_name(uint8_t outcome);
__attribute__((warn_unused_result)) const char *inbox_view_not_found_text(void);
__attribute__((warn_unused_result)) const char *inbox_view_refused_text(void);
__attribute__((warn_unused_result)) const char *inbox_view_owner_only_text(uint8_t action);

#endif
