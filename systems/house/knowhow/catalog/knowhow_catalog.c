#include "systems/house/knowhow/catalog/knowhow_catalog.h"

static const ev_field knowhow_article_set_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_article_set, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(knowhow_article_set, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_article_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "category", .scalar = EV_U16, .offset = offsetof(knowhow_article_set, category), .count = 1,
     .bounded = true, .low = 0, .high = KNOWHOW_CATEGORY_MAX},
    {.name = "access", .scalar = EV_U8, .offset = offsetof(knowhow_article_set, access), .count = 1,
     .bounded = true, .low = KNOWHOW_ACCESS_STAFF, .high = KNOWHOW_ACCESS_OWNERS},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(knowhow_article_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = KNOWHOW_FLAGS_ALL},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(knowhow_article_set, title_bytes),
     .count = 1, .bounded = true, .low = KNOWHOW_TITLE_MIN, .high = KNOWHOW_TITLE_MAX},
    {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(knowhow_article_set, body_bytes),
     .count = 1, .bounded = true, .low = 0, .high = KNOWHOW_TEXT_MAX},
    {.name = "steps_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(knowhow_article_set, steps_bytes),
     .count = 1, .bounded = true, .low = 0, .high = KNOWHOW_STEPS_MAX},
    {.name = "tags_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(knowhow_article_set, tags_bytes),
     .count = 1, .bounded = true, .low = 0, .high = KNOWHOW_TAGS_MAX},
};

static const ev_field knowhow_body_stored_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_body_stored, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(knowhow_body_stored, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(knowhow_body_stored, bytes), .count = 1,
     .bounded = true, .low = 1, .high = KNOWHOW_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(knowhow_body_stored, reserved), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(knowhow_body_stored, hash), .count = KNOWHOW_HASH_BYTES},
};

static const ev_field knowhow_media_attached_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_media_attached, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(knowhow_media_attached, media), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_media_attached, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "caption_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(knowhow_media_attached, caption_bytes),
     .count = 1, .bounded = true, .low = 0, .high = KNOWHOW_CAPTION_MAX},
    {.name = "attached", .scalar = EV_U8, .offset = offsetof(knowhow_media_attached, attached), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_media_attached, reserved), .count = 1},
};

static const ev_field knowhow_linked_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_linked, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(knowhow_linked, target), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_linked, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "linked", .scalar = EV_U8, .offset = offsetof(knowhow_linked, linked), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_linked, reserved), .count = 3},
};

static const ev_field knowhow_checked_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_checked, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(knowhow_checked, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "checker", .scalar = EV_U32, .offset = offsetof(knowhow_checked, checker), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "day", .scalar = EV_I32, .offset = offsetof(knowhow_checked, day), .count = 1,
     .bounded = true, .low = KNOWHOW_DAY_MIN, .high = KNOWHOW_DAY_MAX},
};

static const ev_field knowhow_archived_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_archived, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_archived, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "archived", .scalar = EV_U8, .offset = offsetof(knowhow_archived, archived), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_archived, reserved), .count = 3},
};

static const ev_field knowhow_required_set_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_required_set, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_required_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "positions", .scalar = EV_U32, .offset = offsetof(knowhow_required_set, positions), .count = 1},
    {.name = "roles", .scalar = EV_U8, .offset = offsetof(knowhow_required_set, roles), .count = 1,
     .bounded = true, .low = 0, .high = KNOWHOW_ROLES_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_required_set, reserved), .count = 3},
};

static const ev_field knowhow_readers_set_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_readers_set, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(knowhow_readers_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "everyone", .scalar = EV_U8, .offset = offsetof(knowhow_readers_set, everyone), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(knowhow_readers_set, count), .count = 1,
     .bounded = true, .low = 0, .high = KNOWHOW_READERS_PEOPLE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_readers_set, reserved), .count = 2},
    {.name = "people", .scalar = EV_U32, .offset = offsetof(knowhow_readers_set, people), .count = KNOWHOW_READERS_PEOPLE},
};

static const ev_field knowhow_read_fields[] = {
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_read, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(knowhow_read, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(knowhow_read, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field knowhow_version_wanted_fields[] = {
    {.name = "ticket.conn", .scalar = EV_U64, .offset = offsetof(knowhow_version_wanted, ticket.conn), .count = 1},
    {.name = "ticket.person", .scalar = EV_U32, .offset = offsetof(knowhow_version_wanted, ticket.person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "ticket.tool", .scalar = EV_U16, .offset = offsetof(knowhow_version_wanted, ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "ticket.caller", .scalar = EV_U8, .offset = offsetof(knowhow_version_wanted, ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(knowhow_version_wanted, ticket.reserved),
     .count = 1},
    {.name = "article", .scalar = EV_U32, .offset = offsetof(knowhow_version_wanted, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(knowhow_version_wanted, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(knowhow_version_wanted, offset), .count = 1,
     .bounded = true, .low = 0, .high = KNOWHOW_TEXT_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(knowhow_version_wanted, bytes), .count = 1,
     .bounded = true, .low = 1, .high = KNOWHOW_TEXT_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(knowhow_version_wanted, hash), .count = KNOWHOW_HASH_BYTES},
};

const ev_entry knowhow_article_set_entry = {
    .name = "knowhow.article_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_article_set),
    .fields = knowhow_article_set_fields,
    .field_count = sizeof knowhow_article_set_fields / sizeof knowhow_article_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = KNOWHOW_TEXT_MAX};

const ev_entry knowhow_body_stored_entry = {
    .name = "knowhow.body_stored", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_body_stored),
    .fields = knowhow_body_stored_fields,
    .field_count = sizeof knowhow_body_stored_fields / sizeof knowhow_body_stored_fields[0]};

const ev_entry knowhow_media_attached_entry = {
    .name = "knowhow.media_attached", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_media_attached),
    .fields = knowhow_media_attached_fields,
    .field_count = sizeof knowhow_media_attached_fields / sizeof knowhow_media_attached_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = KNOWHOW_CAPTION_MAX};

const ev_entry knowhow_linked_entry = {
    .name = "knowhow.linked", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_linked),
    .fields = knowhow_linked_fields, .field_count = sizeof knowhow_linked_fields / sizeof knowhow_linked_fields[0]};

const ev_entry knowhow_checked_entry = {
    .name = "knowhow.checked", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_checked),
    .fields = knowhow_checked_fields, .field_count = sizeof knowhow_checked_fields / sizeof knowhow_checked_fields[0]};

const ev_entry knowhow_archived_entry = {
    .name = "knowhow.archived", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_archived),
    .fields = knowhow_archived_fields, .field_count = sizeof knowhow_archived_fields / sizeof knowhow_archived_fields[0]};

const ev_entry knowhow_required_set_entry = {
    .name = "knowhow.required_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_required_set),
    .fields = knowhow_required_set_fields,
    .field_count = sizeof knowhow_required_set_fields / sizeof knowhow_required_set_fields[0]};

const ev_entry knowhow_read_entry = {
    .name = "knowhow.read", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_read),
    .fields = knowhow_read_fields, .field_count = sizeof knowhow_read_fields / sizeof knowhow_read_fields[0]};

const ev_entry knowhow_version_wanted_entry = {
    .name = "knowhow.version_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_version_wanted),
    .fields = knowhow_version_wanted_fields,
    .field_count = sizeof knowhow_version_wanted_fields / sizeof knowhow_version_wanted_fields[0]};

const ev_entry knowhow_readers_set_entry = {
    .name = "knowhow.readers_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(knowhow_readers_set),
    .fields = knowhow_readers_set_fields, .field_count = sizeof knowhow_readers_set_fields / sizeof knowhow_readers_set_fields[0]};

static const ev_entry *const knowhow_entries[] = {
    &knowhow_article_set_entry, &knowhow_body_stored_entry, &knowhow_media_attached_entry, &knowhow_linked_entry,
    &knowhow_checked_entry,     &knowhow_archived_entry,    &knowhow_required_set_entry,   &knowhow_read_entry,
    &clock_tick_entry,          &call_asked_entry,          &call_reply_entry,             &declare_row_entry,
    &clock_wake_entry,          &io_blob_part_entry,        &io_blob_close_entry,          &io_blob_stored_entry,
    &knowhow_version_wanted_entry, &knowhow_readers_set_entry};

static const ev_catalog *const knowhow_libraries[] = {&clock_library, &call_library, &declare_library, &io_library};

const ev_catalog knowhow_catalog = {
    .name = "house.knowhow",
    .scope = KNOWHOW_SCOPE,
    .entries = knowhow_entries,
    .entry_count = sizeof knowhow_entries / sizeof knowhow_entries[0],
    .libraries = knowhow_libraries,
    .library_count = sizeof knowhow_libraries / sizeof knowhow_libraries[0],
};
