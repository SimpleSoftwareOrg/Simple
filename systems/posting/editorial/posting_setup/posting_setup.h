#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_POSTING_SETUP_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_POSTING_SETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    POSTING_SETUP_PEOPLE_CAP = 128, POSTING_SETUP_OWNERS_CAP = 4, POSTING_SETUP_EMAIL_MAX = 64,
    POSTING_SETUP_OWNER_EMAIL_MIN = 3, POSTING_SETUP_AUDIT_CAP = 64, POSTING_SETUP_ARENA_BYTES = 32768,
    POSTING_SETUP_TEXT_BYTES = 4096, POSTING_SETUP_SHOW_BYTES = 16384, POSTING_SETUP_REPLY_BYTES = 2048,
    POSTING_SETUP_INLINE_MAX = 1500, POSTING_SETUP_TOOL_BASE = EDITORIAL_SETUP_TOOL_FIRST,
    POSTING_SETUP_TOOL_COUNT = EDITORIAL_SETUP_TOOLS
};

enum {
    POSTING_SETUP_TOOL_SHOW = 9, POSTING_SETUP_TOOL_CHANNEL = 10, POSTING_SETUP_TOOL_DESC = 11,
    POSTING_SETUP_TOOL_ROUTE = 12, POSTING_SETUP_TOOL_ROUTE_IDS = 13, POSTING_SETUP_TOOL_IMAGE_BASE = 14,
    POSTING_SETUP_TOOL_LIMITS = 15, POSTING_SETUP_TOOL_EDITORS = 16, POSTING_SETUP_TOOL_APPROVERS = 17,
    POSTING_SETUP_TOOL_RULE = 18
};

enum {
    POSTING_SETUP_SET_NONE = 0, POSTING_SETUP_SET_SHOW = 1, POSTING_SETUP_SET_CHANNEL = 2,
    POSTING_SETUP_SET_DESC = 3, POSTING_SETUP_SET_ROUTE = 4, POSTING_SETUP_SET_ROUTE_IDS = 5,
    POSTING_SETUP_SET_IMAGE_BASE = 6, POSTING_SETUP_SET_LIMITS = 7, POSTING_SETUP_SET_EDITOR = 8,
    POSTING_SETUP_SET_APPROVER = 9, POSTING_SETUP_SET_ZONE = 10, POSTING_SETUP_SET_CADENCE = 11,
    POSTING_SETUP_SET_QUIET_ADD = 12, POSTING_SETUP_SET_QUIET_REMOVE = 13, POSTING_SETUP_SET_TERM_ADD = 14,
    POSTING_SETUP_SET_TERM_REMOVE = 15, POSTING_SETUP_SET_SLOT_SET = 16, POSTING_SETUP_SET_SLOT_REMOVE = 17
};

enum { POSTING_SETUP_PERSON_BYTES = 88, POSTING_SETUP_STATE_BYTES = 15152, POSTING_SETUP_HAS_EMAIL = 2, POSTING_SETUP_HAS_ACTIVE = 4 };

typedef struct posting_setup_person {
    uint32_t number; uint8_t active, email_bytes, held, pad;
    uint64_t email_seq, active_seq;
    char email[POSTING_SETUP_EMAIL_MAX];
} posting_setup_person;

typedef struct posting_setup_state {
    posting_setup_person people[POSTING_SETUP_PEOPLE_CAP];
    char owner_emails[POSTING_SETUP_OWNERS_CAP * POSTING_SETUP_EMAIL_MAX];
    uint64_t owners_seq;
    uint8_t owner_bytes[POSTING_SETUP_OWNERS_CAP];
    uint32_t owner_count, owners_held, unapplied, audit_head, audit_count, audit_total, reserved;
    editorial_setup_audited audits[POSTING_SETUP_AUDIT_CAP];
    int64_t staff_chat;
} posting_setup_state;

typedef struct posting_setup_scratch {
    _Alignas(16) unsigned char arena[POSTING_SETUP_ARENA_BYTES];
    char text[POSTING_SETUP_TEXT_BYTES], show_buf[POSTING_SETUP_SHOW_BYTES], reply_buf[POSTING_SETUP_REPLY_BYTES];
    uint8_t digest[EDITORIAL_HASH_BYTES];
    unsigned char emit_buf[512];
} posting_setup_scratch;

_Static_assert(sizeof(posting_setup_person) == POSTING_SETUP_PERSON_BYTES, "posting_setup_person is 88 B");
_Static_assert(sizeof(posting_setup_state) == POSTING_SETUP_STATE_BYTES, "posting_setup_state is 15152 B");
_Static_assert(POSTING_SETUP_STATE_BYTES <= EV_MAX_STATE_BYTES, "posting_setup_state fits EV_MAX_STATE_BYTES");

extern const ev_module posting_setup_module;

__attribute__((warn_unused_result)) bool posting_setup_fold(posting_setup_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool posting_setup_is_owner(const posting_setup_state *state, const call_ticket *ticket);
__attribute__((warn_unused_result)) uint32_t posting_setup_audit_total(const posting_setup_state *state);
__attribute__((warn_unused_result)) const editorial_setup_audited *posting_setup_audit_last(const posting_setup_state *state);
__attribute__((warn_unused_result)) uint32_t posting_setup_owner_count(const posting_setup_state *state);
__attribute__((warn_unused_result)) uint32_t posting_setup_unapplied_count(const posting_setup_state *state);

#endif
