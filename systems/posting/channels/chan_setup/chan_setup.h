#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_CHAN_SETUP_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_CHAN_SETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    CHAN_SETUP_PEOPLE_CAP = 128,
    CHAN_SETUP_OWNERS_CAP = 4,
    CHAN_SETUP_EMAIL_MAX = 64,
    CHAN_SETUP_OWNER_EMAIL_MIN = 3,
    CHAN_SETUP_AUDIT_CAP = 64,
    CHAN_SETUP_ARENA_BYTES = 16384,
    CHAN_SETUP_TEXT_BYTES = 2048,
    CHAN_SETUP_REPLY_BYTES = 16384,
    CHAN_SETUP_TOOL_SHOW = CHANNELS_SETUP_TOOL_SHOW,
    CHAN_SETUP_TOOL_SWITCH = CHANNELS_SETUP_TOOL_SWITCH,
    CHAN_SETUP_TOOL_WATCH = CHANNELS_SETUP_TOOL_WATCH,
    CHAN_SETUP_TOOL_STATUS = CHANNELS_SETUP_TOOL_WATCH + 1,
    CHAN_SETUP_TOOL_COUNT = CHAN_SETUP_TOOL_STATUS + 1,
    CHAN_SETUP_TOOL_ROWS = CHANNELS_SETUP_TOOL_KEYS + 1
};

enum {
    CHAN_SETUP_SET_NONE = 0,
    CHAN_SETUP_SET_SHOW = 1,
    CHAN_SETUP_SET_SWITCH = 2,
    CHAN_SETUP_SET_WATCH_CONFIG = 3,
    CHAN_SETUP_SET_WATCH_UNTIL = 4,
    CHAN_SETUP_SET_WATCH_BOTH = 5
};

enum {
    CHAN_SETUP_PERSON_BYTES = 88,
    CHAN_SETUP_STATE_BYTES = 15144,
    CHAN_SETUP_HAS_EMAIL = 2,
    CHAN_SETUP_HAS_ACTIVE = 4
};

typedef struct chan_setup_person {
    uint32_t number;
    uint8_t active;
    uint8_t email_bytes;
    uint8_t held;
    uint8_t pad;
    uint64_t email_seq;
    uint64_t active_seq;
    char email[CHAN_SETUP_EMAIL_MAX];
} chan_setup_person;

typedef struct chan_setup_state {
    chan_setup_person people[CHAN_SETUP_PEOPLE_CAP];
    char owner_emails[CHAN_SETUP_OWNERS_CAP * CHAN_SETUP_EMAIL_MAX];
    uint64_t owners_seq;
    uint8_t owner_bytes[CHAN_SETUP_OWNERS_CAP];
    uint32_t owner_count;
    uint32_t owners_held;
    uint32_t unapplied;
    uint32_t audit_head;
    uint32_t audit_count;
    uint32_t audit_total;
    uint32_t reserved;
    channels_setup_audited audits[CHAN_SETUP_AUDIT_CAP];
} chan_setup_state;

typedef struct chan_setup_scratch {
    _Alignas(16) unsigned char arena[CHAN_SETUP_ARENA_BYTES];
    char text[CHAN_SETUP_TEXT_BYTES];
    char reply_buf[CHAN_SETUP_REPLY_BYTES];
} chan_setup_scratch;

_Static_assert(sizeof(chan_setup_person) == CHAN_SETUP_PERSON_BYTES, "chan_setup_person is 88 B");
_Static_assert(sizeof(chan_setup_state) == CHAN_SETUP_STATE_BYTES, "chan_setup_state is 15144 B");
_Static_assert(CHAN_SETUP_STATE_BYTES <= EV_MAX_STATE_BYTES, "chan_setup_state fits EV_MAX_STATE_BYTES");

extern const ev_module chan_setup_module;
extern const declare_tool chan_setup_tool_rows[];
extern const declare_table chan_setup_tool_table;

__attribute__((warn_unused_result)) bool chan_setup_fold(chan_setup_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool chan_setup_is_owner(const chan_setup_state *state, const call_ticket *ticket);
__attribute__((warn_unused_result)) uint32_t chan_setup_audit_total(const chan_setup_state *state);
__attribute__((warn_unused_result)) const channels_setup_audited *chan_setup_audit_last(const chan_setup_state *state);
__attribute__((warn_unused_result)) uint32_t chan_setup_owner_count(const chan_setup_state *state);
__attribute__((warn_unused_result)) uint32_t chan_setup_unapplied_count(const chan_setup_state *state);

#endif
