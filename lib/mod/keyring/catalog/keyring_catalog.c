#include "lib/mod/keyring/catalog/keyring_catalog.h"

static const ev_field keyring_key_changed_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(keyring_key_changed, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "fingerprint", .scalar = EV_U8, .offset = offsetof(keyring_key_changed, fingerprint), .count = KEYRING_FINGERPRINT_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(keyring_key_changed, person), .count = 1},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(keyring_key_changed, version), .count = 1},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(keyring_key_changed, whose), .count = 1},
    {.name = "key", .scalar = EV_U16, .offset = offsetof(keyring_key_changed, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(keyring_key_changed, action), .count = 1,
     .bounded = true, .low = KEYRING_SET, .high = KEYRING_MISSING_AT_START},
    {.name = "form", .scalar = EV_U8, .offset = offsetof(keyring_key_changed, form), .count = 1,
     .bounded = true, .low = KEYRING_KEY, .high = KEYRING_LOGIN},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyring_key_changed, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_NAME_HELD_MOST},
    {.name = "name_held", .scalar = EV_U8, .offset = offsetof(keyring_key_changed, name_held), .count = 1,
     .bounded = true, .low = KEYRING_PLAIN, .high = KEYRING_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(keyring_key_changed, seal_version), .count = 1},
    {.name = "seal_key", .scalar = EV_U32, .offset = offsetof(keyring_key_changed, seal_key), .count = 1},
};

static const ev_field keyring_key_used_fields[] = {
    {.name = "last_us", .scalar = EV_I64, .offset = offsetof(keyring_key_used, last_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(keyring_key_used, times), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(keyring_key_used, version), .count = 1},
    {.name = "key", .scalar = EV_U16, .offset = offsetof(keyring_key_used, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "place", .scalar = EV_U16, .offset = offsetof(keyring_key_used, place), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_key_used, reserved), .count = 4},
};

static const ev_field keyring_key_stale_fields[] = {
    {.name = "version", .scalar = EV_U32, .offset = offsetof(keyring_key_stale, version), .count = 1},
    {.name = "key", .scalar = EV_U16, .offset = offsetof(keyring_key_stale, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "opener", .scalar = EV_U16, .offset = offsetof(keyring_key_stale, opener), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_OPENERS_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(keyring_key_stale, why), .count = 1,
     .bounded = true, .low = KEYRING_GONE, .high = KEYRING_STOLEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_key_stale, reserved), .count = 7},
};

static const ev_field keyring_opener_asked_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(keyring_opener_asked, person), .count = 1},
    {.name = "machine", .scalar = EV_U16, .offset = offsetof(keyring_opener_asked, machine), .count = 1},
    {.name = "replaces", .scalar = EV_U16, .offset = offsetof(keyring_opener_asked, replaces), .count = 1,
     .bounded = true, .low = 0, .high = KEYRING_OPENERS_MOST},
    {.name = "public_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyring_opener_asked, public_bytes), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_PUBLIC_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyring_opener_asked, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_NAME_HELD_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(keyring_opener_asked, kind), .count = 1,
     .bounded = true, .low = KEYRING_MACHINE, .high = KEYRING_PAPER},
    {.name = "asker_class", .scalar = EV_U8, .offset = offsetof(keyring_opener_asked, asker_class), .count = 1,
     .bounded = true, .low = KEYRING_ASKER_PERSON, .high = KEYRING_ASKER_MACHINE},
    {.name = "name_held", .scalar = EV_U8, .offset = offsetof(keyring_opener_asked, name_held), .count = 1,
     .bounded = true, .low = KEYRING_PLAIN, .high = KEYRING_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(keyring_opener_asked, seal_version), .count = 1},
    {.name = "seal_key", .scalar = EV_U32, .offset = offsetof(keyring_opener_asked, seal_key), .count = 1,
     .bounded = true, .low = KEYRING_KEY_OF_INSTALLATION, .high = KEYRING_KEY_OF_INSTALLATION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_opener_asked, reserved), .count = 4},
};

static const ev_field keyring_opener_added_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(keyring_opener_added, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(keyring_opener_added, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "opener", .scalar = EV_U16, .offset = offsetof(keyring_opener_added, opener), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_OPENERS_MOST},
    {.name = "machine", .scalar = EV_U16, .offset = offsetof(keyring_opener_added, machine), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(keyring_opener_added, kind), .count = 1,
     .bounded = true, .low = KEYRING_MACHINE, .high = KEYRING_PAPER},
    {.name = "name_held", .scalar = EV_U8, .offset = offsetof(keyring_opener_added, name_held), .count = 1,
     .bounded = true, .low = KEYRING_PLAIN, .high = KEYRING_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(keyring_opener_added, seal_version), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_opener_added, reserved), .count = 1},
    {.name = "public_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyring_opener_added, public_bytes), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_PUBLIC_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyring_opener_added, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_NAME_HELD_MOST},
    {.name = "seal_key", .scalar = EV_U32, .offset = offsetof(keyring_opener_added, seal_key), .count = 1,
     .bounded = true, .low = KEYRING_KEY_OF_INSTALLATION, .high = KEYRING_KEY_OF_INSTALLATION},
    {.name = "spare", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_opener_added, spare), .count = 4},
};

static const ev_field keyring_opener_removed_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(keyring_opener_removed, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "opener", .scalar = EV_U16, .offset = offsetof(keyring_opener_removed, opener), .count = 1,
     .bounded = true, .low = 1, .high = KEYRING_OPENERS_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(keyring_opener_removed, why), .count = 1,
     .bounded = true, .low = KEYRING_GONE, .high = KEYRING_REPLACED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_opener_removed, reserved), .count = 5},
};

static const ev_field keyring_book_lock_wanted_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(keyring_book_lock_wanted, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "openers", .scalar = EV_U32, .offset = offsetof(keyring_book_lock_wanted, openers), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(keyring_book_lock_wanted, why), .count = 1,
     .bounded = true, .low = KEYRING_LOCK_OPENER_IN, .high = KEYRING_LOCK_OPENER_REPLACED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_book_lock_wanted, reserved), .count = 3},
};

static const ev_field keyring_book_locked_fields[] = {
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(keyring_book_locked, digest), .count = KEYRING_DIGEST_BYTES},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(keyring_book_locked, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(keyring_book_locked, bytes), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "openers", .scalar = EV_U32, .offset = offsetof(keyring_book_locked, openers), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field keyring_book_not_locked_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(keyring_book_not_locked, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(keyring_book_not_locked, reason), .count = 1,
     .bounded = true, .low = KEYRING_NO_PAPER, .high = KEYRING_CHECK_FAILED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_book_not_locked, reserved), .count = 7},
};

static const ev_field keyring_book_copied_fields[] = {
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(keyring_book_copied, digest), .count = KEYRING_DIGEST_BYTES},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(keyring_book_copied, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "machine", .scalar = EV_U16, .offset = offsetof(keyring_book_copied, machine), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyring_book_copied, reserved), .count = 6},
};

const ev_entry keyring_key_changed_entry = {
    .name = "keyring.key_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_key_changed),
    .fields = keyring_key_changed_fields, .field_count = sizeof keyring_key_changed_fields / sizeof keyring_key_changed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = KEYRING_NAME_HELD_MOST};

const ev_entry keyring_key_used_entry = {
    .name = "keyring.key_used", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_key_used),
    .fields = keyring_key_used_fields, .field_count = sizeof keyring_key_used_fields / sizeof keyring_key_used_fields[0]};

const ev_entry keyring_key_stale_entry = {
    .name = "keyring.key_stale", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_key_stale),
    .fields = keyring_key_stale_fields, .field_count = sizeof keyring_key_stale_fields / sizeof keyring_key_stale_fields[0]};

const ev_entry keyring_opener_asked_entry = {
    .name = "keyring.opener_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_opener_asked),
    .fields = keyring_opener_asked_fields, .field_count = sizeof keyring_opener_asked_fields / sizeof keyring_opener_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = KEYRING_PUBLIC_MOST + KEYRING_NAME_HELD_MOST};

const ev_entry keyring_opener_added_entry = {
    .name = "keyring.opener_added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_opener_added),
    .fields = keyring_opener_added_fields, .field_count = sizeof keyring_opener_added_fields / sizeof keyring_opener_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = KEYRING_PUBLIC_MOST + KEYRING_NAME_HELD_MOST};

const ev_entry keyring_opener_removed_entry = {
    .name = "keyring.opener_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_opener_removed),
    .fields = keyring_opener_removed_fields, .field_count = sizeof keyring_opener_removed_fields / sizeof keyring_opener_removed_fields[0]};

const ev_entry keyring_book_lock_wanted_entry = {
    .name = "keyring.book_lock_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_book_lock_wanted),
    .fields = keyring_book_lock_wanted_fields, .field_count = sizeof keyring_book_lock_wanted_fields / sizeof keyring_book_lock_wanted_fields[0]};

const ev_entry keyring_book_locked_entry = {
    .name = "keyring.book_locked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_book_locked),
    .fields = keyring_book_locked_fields, .field_count = sizeof keyring_book_locked_fields / sizeof keyring_book_locked_fields[0]};

const ev_entry keyring_book_not_locked_entry = {
    .name = "keyring.book_not_locked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_book_not_locked),
    .fields = keyring_book_not_locked_fields, .field_count = sizeof keyring_book_not_locked_fields / sizeof keyring_book_not_locked_fields[0]};

const ev_entry keyring_book_copied_entry = {
    .name = "keyring.book_copied", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(keyring_book_copied),
    .fields = keyring_book_copied_fields, .field_count = sizeof keyring_book_copied_fields / sizeof keyring_book_copied_fields[0]};

static const ev_entry *const keyring_entries[] = {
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
};

const ev_catalog keyring_library = {
    .name = "keyring",
    .scope = EV_SCOPE_LIBRARY,
    .entries = keyring_entries,
    .entry_count = sizeof keyring_entries / sizeof keyring_entries[0],
};
