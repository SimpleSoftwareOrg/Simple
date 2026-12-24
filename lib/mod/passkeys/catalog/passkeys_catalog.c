#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

static const ev_field passkeys_added_fields[] = {
    {.name = "point_x", .scalar = EV_U8, .offset = offsetof(passkeys_added, point_x), .count = PASSKEYS_POINT_BYTES},
    {.name = "point_y", .scalar = EV_U8, .offset = offsetof(passkeys_added, point_y), .count = PASSKEYS_POINT_BYTES},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(passkeys_added, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(passkeys_added, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(passkeys_added, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(passkeys_added, counter), .count = 1},
    {.name = "id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(passkeys_added, id_bytes), .count = 1,
     .bounded = true, .low = PASSKEYS_ID_LEAST, .high = PASSKEYS_ID_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(passkeys_added, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PASSKEYS_NAME_HELD_MOST},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(passkeys_added, how), .count = 1,
     .bounded = true, .low = PASSKEYS_BY_CODE, .high = PASSKEYS_BY_RESCUE},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(passkeys_added, flags), .count = 1},
    {.name = "name_held", .scalar = EV_U8, .offset = offsetof(passkeys_added, name_held), .count = 1,
     .bounded = true, .low = PASSKEYS_PLAIN, .high = PASSKEYS_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(passkeys_added, seal_version), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_added, reserved), .count = 4},
};

static const ev_field passkeys_used_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(passkeys_used, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(passkeys_used, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(passkeys_used, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(passkeys_used, counter), .count = 1},
    {.name = "purpose", .scalar = EV_U8, .offset = offsetof(passkeys_used, purpose), .count = 1,
     .bounded = true, .low = PASSKEYS_FOR_SIGN_IN, .high = PASSKEYS_FOR_ACT},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(passkeys_used, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_used, reserved), .count = 2},
};

static const ev_field passkeys_refused_fields[] = {
    {.name = "key", .scalar = EV_U32, .offset = offsetof(passkeys_refused, key), .count = 1},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(passkeys_refused, times), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(passkeys_refused, reason), .count = 1,
     .bounded = true, .low = PASSKEYS_BAD_DATA, .high = PASSKEYS_BAD_COUNTER},
    {.name = "purpose", .scalar = EV_U8, .offset = offsetof(passkeys_refused, purpose), .count = 1,
     .bounded = true, .low = PASSKEYS_FOR_SIGN_IN, .high = PASSKEYS_FOR_ACT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_refused, reserved), .count = 6},
};

static const ev_field passkeys_removed_fields[] = {
    {.name = "key", .scalar = EV_U32, .offset = offsetof(passkeys_removed, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(passkeys_removed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(passkeys_removed, by_person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(passkeys_removed, why), .count = 1,
     .bounded = true, .low = PASSKEYS_REMOVED_BY_HAND, .high = PASSKEYS_REMOVED_WITH_PERSON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_removed, reserved), .count = 3},
};

static const ev_field passkeys_session_opened_fields[] = {
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(passkeys_session_opened, until_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "session", .scalar = EV_U32, .offset = offsetof(passkeys_session_opened, session), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(passkeys_session_opened, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(passkeys_session_opened, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(passkeys_session_opened, kind), .count = 1,
     .bounded = true, .low = PASSKEYS_BROWSER, .high = PASSKEYS_WINDOW},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_session_opened, reserved), .count = 3},
    {.name = "token_digest", .scalar = EV_U8, .offset = offsetof(passkeys_session_opened, token_digest), .count = PASSKEYS_DIGEST_BYTES},
};

static const ev_field passkeys_session_kept_fields[] = {
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(passkeys_session_kept, until_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "session", .scalar = EV_U32, .offset = offsetof(passkeys_session_kept, session), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_session_kept, reserved), .count = 4},
};

static const ev_field passkeys_session_ended_fields[] = {
    {.name = "session", .scalar = EV_U32, .offset = offsetof(passkeys_session_ended, session), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(passkeys_session_ended, how), .count = 1,
     .bounded = true, .low = PASSKEYS_SIGNED_OUT, .high = PASSKEYS_PERSON_GONE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(passkeys_session_ended, reserved), .count = 3},
};

const ev_entry passkeys_added_entry = {
    .name = "passkeys.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_added),
    .fields = passkeys_added_fields, .field_count = sizeof passkeys_added_fields / sizeof passkeys_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PASSKEYS_ID_MOST + PASSKEYS_NAME_HELD_MOST};

const ev_entry passkeys_used_entry = {
    .name = "passkeys.used", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_used),
    .fields = passkeys_used_fields, .field_count = sizeof passkeys_used_fields / sizeof passkeys_used_fields[0]};

const ev_entry passkeys_refused_entry = {
    .name = "passkeys.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_refused),
    .fields = passkeys_refused_fields, .field_count = sizeof passkeys_refused_fields / sizeof passkeys_refused_fields[0]};

const ev_entry passkeys_removed_entry = {
    .name = "passkeys.removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_removed),
    .fields = passkeys_removed_fields, .field_count = sizeof passkeys_removed_fields / sizeof passkeys_removed_fields[0]};

const ev_entry passkeys_session_opened_entry = {
    .name = "passkeys.session_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_session_opened),
    .fields = passkeys_session_opened_fields, .field_count = sizeof passkeys_session_opened_fields / sizeof passkeys_session_opened_fields[0]};

const ev_entry passkeys_session_kept_entry = {
    .name = "passkeys.session_kept", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_session_kept),
    .fields = passkeys_session_kept_fields, .field_count = sizeof passkeys_session_kept_fields / sizeof passkeys_session_kept_fields[0]};

const ev_entry passkeys_session_ended_entry = {
    .name = "passkeys.session_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(passkeys_session_ended),
    .fields = passkeys_session_ended_fields, .field_count = sizeof passkeys_session_ended_fields / sizeof passkeys_session_ended_fields[0]};

static const ev_entry *const passkeys_entries[] = {
    &passkeys_added_entry,
    &passkeys_used_entry,
    &passkeys_refused_entry,
    &passkeys_removed_entry,
    &passkeys_session_opened_entry,
    &passkeys_session_kept_entry,
    &passkeys_session_ended_entry,
};

const ev_catalog passkeys_library = {
    .name = "passkeys",
    .scope = EV_SCOPE_LIBRARY,
    .entries = passkeys_entries,
    .entry_count = sizeof passkeys_entries / sizeof passkeys_entries[0],
};
