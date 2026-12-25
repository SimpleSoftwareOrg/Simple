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
