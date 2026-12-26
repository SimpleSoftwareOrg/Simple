#include "systems/access/work/catalog/access_work_catalog.h"

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

static const ev_field access_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(access_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(access_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(access_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(access_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_MAX},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(access_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(access_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(access_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(access_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(access_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(access_answered, number), .count = 1},
    {.name = "first", .scalar = EV_U32, .offset = offsetof(access_answered, first), .count = 1},
    {.name = "second", .scalar = EV_U32, .offset = offsetof(access_answered, second), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(access_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ACCESS_ANSWERED_TEXT_MOST},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(access_answered, outcome), .count = 1,
     .bounded = true, .low = ACCESS_LIST, .high = ACCESS_BROKEN},
    {.name = "refusal", .scalar = EV_U8, .offset = offsetof(access_answered, refusal), .count = 1,
     .bounded = true, .low = ACCESS_NOT_REFUSED, .high = ACCESS_NO_TIME},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(access_answered, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry access_answered_entry = {
    .name = "work.answered",
    .border = EV_INTERNAL,
    .use = EV_CONSUMED,
    .fixed_bytes = sizeof(access_answered),
    .fields = access_answered_fields,
    .field_count = sizeof access_answered_fields / sizeof access_answered_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = ACCESS_ANSWERED_TEXT_MOST,
};

static const ev_entry *const access_work_entries[] = {
    &people_owners_set_entry,
    &people_owner_accepted_entry,
    &people_person_added_entry,
    &people_person_removed_entry,
    &people_team_joined_entry,
    &people_team_left_entry,
    &people_invite_made_entry,
    &people_invite_ended_entry,
    &people_person_sealed_entry,
    &people_invite_sealed_entry,
    &passkeys_added_entry,
    &passkeys_used_entry,
    &passkeys_refused_entry,
    &passkeys_removed_entry,
    &passkeys_session_opened_entry,
    &passkeys_session_kept_entry,
    &passkeys_session_ended_entry,
    &acts_asked_entry,
    &acts_agreed_entry,
    &acts_ended_entry,
    &acts_accepted_entry,
    &acts_not_counted_entry,
    &keyring_key_changed_entry,
    &keyring_key_used_entry,
    &keyring_key_stale_entry,
    &keyring_opener_asked_entry,
    &keyring_opener_added_entry,
    &keyring_opener_removed_entry,
    &keyring_book_lock_wanted_entry,
    &keyring_book_locked_entry,
    &keyring_book_not_locked_entry,
    &keyring_book_copied_entry,
    &looks_asked_entry,
    &looks_noted_entry,
    &caller_ask_entry,
    &caller_known_entry,
    &caller_gone_entry,
    &caller_refused_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &caller_ask_sealed_entry,
    &caller_known_sealed_entry,
    &caller_refused_sealed_entry,
    &access_answered_entry,
};

static const ev_catalog *const access_work_libraries[] = {
    &people_library,
    &passkeys_library,
    &acts_library,
    &keyring_library,
    &looks_library,
    &caller_library,
    &call_library,
    &declare_library,
    &clock_library,
};

const ev_catalog access_work_catalog = {
    .name = "access.work",
    .scope = ACCESS_WORK_SCOPE,
    .entries = access_work_entries,
    .entry_count = sizeof access_work_entries / sizeof access_work_entries[0],
    .libraries = access_work_libraries,
    .library_count = sizeof access_work_libraries / sizeof access_work_libraries[0],
};
