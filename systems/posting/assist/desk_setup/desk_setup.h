#ifndef SYSTEMS_POSTING_ASSIST_DESK_SETUP_DESK_SETUP_H
#define SYSTEMS_POSTING_ASSIST_DESK_SETUP_DESK_SETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    DESK_SETUP_PEOPLE_CAP = 128,
    DESK_SETUP_OWNERS_CAP = 4,
    DESK_SETUP_EMAIL_MAX = 64,
    DESK_SETUP_OWNER_EMAIL_MIN = 3,
    DESK_SETUP_AUDIT_CAP = 64,
    DESK_SETUP_ARENA_BYTES = 16384,
    DESK_SETUP_TEXT_BYTES = 2048,
    DESK_SETUP_REPLY_BYTES = 2048,
    DESK_SETUP_TOOL_BASE = ASSIST_SETUP_TOOL_FIRST,
    DESK_SETUP_TOOL_COUNT = ASSIST_SETUP_TOOLS
};

enum {
    DESK_SETUP_TOOL_SHOW = 3,
    DESK_SETUP_TOOL_CALLER = 4,
    DESK_SETUP_TOOL_SITE = 5,
    DESK_SETUP_TOOL_LEASE = 6,
    DESK_SETUP_TOOL_PLAYBOOK = 7
};

enum {
    DESK_SETUP_SET_NONE = 0,
    DESK_SETUP_SET_SHOW = 1,
    DESK_SETUP_SET_CALLER = 2,
    DESK_SETUP_SET_SITE = 3,
    DESK_SETUP_SET_LEASE = 4,
    DESK_SETUP_SET_PLAYBOOK = 5
};

enum {
    DESK_SETUP_PERSON_BYTES = 88,
    DESK_SETUP_STATE_BYTES = 15144,
    DESK_SETUP_HAS_EMAIL = 2,
    DESK_SETUP_HAS_ACTIVE = 4
};

typedef struct desk_setup_person {
    uint32_t number;
    uint8_t active;
    uint8_t email_bytes;
    uint8_t held;
    uint8_t pad;
    uint64_t email_seq;
    uint64_t active_seq;
    char email[DESK_SETUP_EMAIL_MAX];
} desk_setup_person;

typedef struct desk_setup_state {
    desk_setup_person people[DESK_SETUP_PEOPLE_CAP];
    char owner_emails[DESK_SETUP_OWNERS_CAP * DESK_SETUP_EMAIL_MAX];
    uint64_t owners_seq;
    uint8_t owner_bytes[DESK_SETUP_OWNERS_CAP];
    uint32_t owner_count;
    uint32_t owners_held;
    uint32_t unapplied;
    uint32_t audit_head;
    uint32_t audit_count;
    uint32_t audit_total;
    uint32_t reserved;
    assist_setup_audited audits[DESK_SETUP_AUDIT_CAP];
} desk_setup_state;

typedef struct desk_setup_scratch {
    _Alignas(16) unsigned char arena[DESK_SETUP_ARENA_BYTES];
    char text[DESK_SETUP_TEXT_BYTES];
    char reply_buf[DESK_SETUP_REPLY_BYTES];
} desk_setup_scratch;

_Static_assert(sizeof(desk_setup_person) == DESK_SETUP_PERSON_BYTES, "desk_setup_person is 88 B");
_Static_assert(sizeof(desk_setup_state) == DESK_SETUP_STATE_BYTES, "desk_setup_state is 15144 B");
_Static_assert(DESK_SETUP_STATE_BYTES <= EV_MAX_STATE_BYTES, "desk_setup_state fits EV_MAX_STATE_BYTES");

extern const ev_module desk_setup_module;

__attribute__((warn_unused_result)) bool desk_setup_fold(desk_setup_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool desk_setup_is_owner(const desk_setup_state *state, const call_ticket *ticket);
__attribute__((warn_unused_result)) uint32_t desk_setup_audit_total(const desk_setup_state *state);
__attribute__((warn_unused_result)) const assist_setup_audited *desk_setup_audit_last(const desk_setup_state *state);
__attribute__((warn_unused_result)) uint32_t desk_setup_owner_count(const desk_setup_state *state);
__attribute__((warn_unused_result)) uint32_t desk_setup_unapplied_count(const desk_setup_state *state);

#endif
