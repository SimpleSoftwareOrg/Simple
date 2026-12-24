#include "lib/mod/members/catalog/members_catalog.h"

static const ev_field people_owner_fields[] = {
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(people_owner, address_digest), .count = PEOPLE_DIGEST_BYTES},
};

static const ev_field people_owners_set_fields[] = {
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(people_owners_set, count), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_OWNERS_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_owners_set, reserved), .count = 1},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(people_owners_set, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(people_owners_set, bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_OWNERS_BYTES_MOST},
};

static const ev_field people_owner_accepted_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(people_owner_accepted, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_owner_accepted, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(people_owner_accepted, how), .count = 1,
     .bounded = true, .low = PEOPLE_BY_CODE, .high = PEOPLE_BY_TOUCH},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_owner_accepted, reserved), .count = 3},
};

static const ev_field people_person_added_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(people_person_added, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_person_added, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_person_added, by_person), .count = 1},
    {.name = "invite", .scalar = EV_U32, .offset = offsetof(people_person_added, invite), .count = 1},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_person_added, address_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PEOPLE_ADDRESS_HELD_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_person_added, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_HELD_MOST},
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(people_person_added, address_digest), .count = PEOPLE_DIGEST_BYTES},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(people_person_added, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(people_person_added, held), .count = 1,
     .bounded = true, .low = PEOPLE_PLAIN, .high = PEOPLE_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(people_person_added, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(people_person_added, key_sort), .count = 1,
     .bounded = true, .low = PEOPLE_KEY_OF_PERSON, .high = PEOPLE_KEY_OF_PERSON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_person_added, reserved), .count = 3},
};

static const ev_field people_person_removed_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_person_removed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_person_removed, by_person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(people_person_removed, why), .count = 1,
     .bounded = true, .low = PEOPLE_TAKEN_OUT, .high = PEOPLE_ERASED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_person_removed, reserved), .count = 7},
};

static const ev_field people_team_joined_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(people_team_joined, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_team_joined, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(people_team_joined, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field people_team_left_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_team_left, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(people_team_left, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_team_left, by_person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(people_team_left, why), .count = 1,
     .bounded = true, .low = PEOPLE_TEAM_TAKEN_OUT, .high = PEOPLE_TEAM_REMOVED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_team_left, reserved), .count = 3},
};

static const ev_field people_invite_made_fields[] = {
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(people_invite_made, until_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "invite", .scalar = EV_U32, .offset = offsetof(people_invite_made, invite), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_invite_made, by_person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "code_digest", .scalar = EV_U8, .offset = offsetof(people_invite_made, code_digest), .count = PEOPLE_DIGEST_BYTES},
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(people_invite_made, address_digest), .count = PEOPLE_DIGEST_BYTES},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_invite_made, address_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PEOPLE_ADDRESS_HELD_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_invite_made, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_HELD_MOST},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(people_invite_made, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(people_invite_made, held), .count = 1,
     .bounded = true, .low = PEOPLE_PLAIN, .high = PEOPLE_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(people_invite_made, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(people_invite_made, key_sort), .count = 1,
     .bounded = true, .low = PEOPLE_KEY_OF_INVITATION, .high = PEOPLE_KEY_OF_INVITATION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_invite_made, reserved), .count = 7},
};

static const ev_field people_invite_ended_fields[] = {
    {.name = "invite", .scalar = EV_U32, .offset = offsetof(people_invite_ended, invite), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_invite_ended, by_person), .count = 1},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(people_invite_ended, how), .count = 1,
     .bounded = true, .low = PEOPLE_INVITE_USED, .high = PEOPLE_INVITE_LATE},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(people_invite_ended, why), .count = 1,
     .bounded = true, .low = PEOPLE_INVITE_NOT_WITHDRAWN, .high = PEOPLE_INVITE_INVITER_GONE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_invite_ended, reserved), .count = 6},
};

static const ev_field people_person_sealed_fields[] = {
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(people_person_sealed, address_digest), .count = PEOPLE_DIGEST_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_person_sealed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_person_sealed, by_person), .count = 1},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_person_sealed, address_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PEOPLE_ADDRESS_HELD_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_person_sealed, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_HELD_MOST},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(people_person_sealed, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(people_person_sealed, held), .count = 1,
     .bounded = true, .low = PEOPLE_PLAIN, .high = PEOPLE_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(people_person_sealed, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(people_person_sealed, key_sort), .count = 1,
     .bounded = true, .low = PEOPLE_KEY_OF_PERSON, .high = PEOPLE_KEY_OF_PERSON},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(people_person_sealed, why), .count = 1,
     .bounded = true, .low = PEOPLE_NEW_DIGEST_KEY, .high = PEOPLE_NEW_TEXT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_person_sealed, reserved), .count = 6},
};

static const ev_field people_invite_sealed_fields[] = {
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(people_invite_sealed, address_digest), .count = PEOPLE_DIGEST_BYTES},
    {.name = "invite", .scalar = EV_U32, .offset = offsetof(people_invite_sealed, invite), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(people_invite_sealed, by_person), .count = 1},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_invite_sealed, address_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PEOPLE_ADDRESS_HELD_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_invite_sealed, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_HELD_MOST},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(people_invite_sealed, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(people_invite_sealed, held), .count = 1,
     .bounded = true, .low = PEOPLE_PLAIN, .high = PEOPLE_SEALED},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(people_invite_sealed, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(people_invite_sealed, key_sort), .count = 1,
     .bounded = true, .low = PEOPLE_KEY_OF_INVITATION, .high = PEOPLE_KEY_OF_INVITATION},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(people_invite_sealed, why), .count = 1,
     .bounded = true, .low = PEOPLE_NEW_DIGEST_KEY, .high = PEOPLE_NEW_TEXT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_invite_sealed, reserved), .count = 6},
};

const ev_entry people_owners_set_entry = {
    .name = "members.owners_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_owners_set),
    .fields = people_owners_set_fields, .field_count = sizeof people_owners_set_fields / sizeof people_owners_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = PEOPLE_OWNERS_MOST * sizeof(people_owner), .tail_record_bytes = sizeof(people_owner),
    .tail_fields = people_owner_fields, .tail_field_count = sizeof people_owner_fields / sizeof people_owner_fields[0]};

const ev_entry people_owner_accepted_entry = {
    .name = "members.owner_accepted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_owner_accepted),
    .fields = people_owner_accepted_fields, .field_count = sizeof people_owner_accepted_fields / sizeof people_owner_accepted_fields[0]};

const ev_entry people_person_added_entry = {
    .name = "members.person_added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_person_added),
    .fields = people_person_added_fields, .field_count = sizeof people_person_added_fields / sizeof people_person_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_ADDRESS_HELD_MOST + PEOPLE_NAME_HELD_MOST};

const ev_entry people_person_removed_entry = {
    .name = "members.person_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_person_removed),
    .fields = people_person_removed_fields, .field_count = sizeof people_person_removed_fields / sizeof people_person_removed_fields[0]};

const ev_entry people_team_joined_entry = {
    .name = "members.team_joined", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_team_joined),
    .fields = people_team_joined_fields, .field_count = sizeof people_team_joined_fields / sizeof people_team_joined_fields[0]};

const ev_entry people_team_left_entry = {
    .name = "members.team_left", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_team_left),
    .fields = people_team_left_fields, .field_count = sizeof people_team_left_fields / sizeof people_team_left_fields[0]};

const ev_entry people_invite_made_entry = {
    .name = "members.invite_made", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_invite_made),
    .fields = people_invite_made_fields, .field_count = sizeof people_invite_made_fields / sizeof people_invite_made_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_ADDRESS_HELD_MOST + PEOPLE_NAME_HELD_MOST};

const ev_entry people_invite_ended_entry = {
    .name = "members.invite_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_invite_ended),
    .fields = people_invite_ended_fields, .field_count = sizeof people_invite_ended_fields / sizeof people_invite_ended_fields[0]};

const ev_entry people_person_sealed_entry = {
    .name = "members.person_sealed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_person_sealed),
    .fields = people_person_sealed_fields, .field_count = sizeof people_person_sealed_fields / sizeof people_person_sealed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_ADDRESS_HELD_MOST + PEOPLE_NAME_HELD_MOST};

const ev_entry people_invite_sealed_entry = {
    .name = "members.invite_sealed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_invite_sealed),
    .fields = people_invite_sealed_fields, .field_count = sizeof people_invite_sealed_fields / sizeof people_invite_sealed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_ADDRESS_HELD_MOST + PEOPLE_NAME_HELD_MOST};

static const ev_entry *const people_entries[] = {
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
};

const ev_catalog people_library = {
    .name = "members",
    .scope = EV_SCOPE_LIBRARY,
    .entries = people_entries,
    .entry_count = sizeof people_entries / sizeof people_entries[0],
};
