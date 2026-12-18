#include "systems/house/cases/catalog/cases_catalog.h"

static const ev_field cases_case_set_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_case_set, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(cases_case_set, number), .count = 1,
     .bounded = true, .low = CASES_NUMBER_MIN, .high = CASES_NUMBER_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_case_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "assignee", .scalar = EV_U32, .offset = offsetof(cases_case_set, assignee), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(cases_case_set, night), .count = 1,
     .bounded = true, .low = 0, .high = CASES_DAY_MAX},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(cases_case_set, status), .count = 1,
     .bounded = true, .low = CASES_STATUS_OPEN, .high = CASES_STATUS_CLOSED},
    {.name = "place", .scalar = EV_U8, .offset = offsetof(cases_case_set, place), .count = 1,
     .bounded = true, .low = CASES_PLACE_INSIDE, .high = CASES_PLACE_OUTSIDE},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(cases_case_set, reason), .count = 1,
     .bounded = true, .low = CASES_REASON_LEGAL_EVIDENCE, .high = CASES_REASON_STATED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_case_set, reserved), .count = 5},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(cases_case_set, event), .count = CASES_EVENT_BYTES},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_case_set, title_bytes), .count = 1,
     .bounded = true, .low = CASES_TITLE_MIN, .high = CASES_TITLE_MAX},
    {.name = "description_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_case_set, description_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_DESCRIPTION_MAX},
};

static const ev_field cases_related_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_related, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "other", .scalar = EV_U32, .offset = offsetof(cases_related, other), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_related, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "related", .scalar = EV_U8, .offset = offsetof(cases_related, related), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_related, reserved), .count = 3},
};

static const ev_field cases_person_set_fields[] = {
    {.name = "profile", .scalar = EV_U32, .offset = offsetof(cases_person_set, profile), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_person_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "photos", .scalar = EV_U32, .offset = offsetof(cases_person_set, photos), .count = CASES_PHOTOS},
    {.name = "alias_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_person_set, alias_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CASES_ALIAS_MAX},
    {.name = "description_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_person_set, description_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_PROFILE_DESCRIPTION_MAX},
    {.name = "contacts_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_person_set, contacts_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_CONTACTS_MAX},
    {.name = "photo_count", .scalar = EV_U8, .offset = offsetof(cases_person_set, photo_count), .count = 1,
     .bounded = true, .low = 0, .high = CASES_PHOTOS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_person_set, reserved), .count = 1},
};

static const ev_field cases_person_role_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_person_role, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "profile", .scalar = EV_U32, .offset = offsetof(cases_person_role, profile), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_person_role, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(cases_person_role, role), .count = 1,
     .bounded = true, .low = CASES_ROLE_NONE, .high = CASES_ROLE_STAFF},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_person_role, reserved), .count = 3},
};

static const ev_field cases_entry_added_fields[] = {
    {.name = "at_us", .scalar = EV_I64, .offset = offsetof(cases_entry_added, at_us), .count = 1},
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_entry_added, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(cases_entry_added, entry), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "recorder", .scalar = EV_U32, .offset = offsetof(cases_entry_added, recorder), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(cases_entry_added, media), .count = CASES_ENTRY_MEDIA},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_entry_added, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CASES_ENTRY_TEXT_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(cases_entry_added, source), .count = 1,
     .bounded = true, .low = CASES_SOURCE_STAFF, .high = CASES_SOURCE_OTHER},
    {.name = "media_count", .scalar = EV_U8, .offset = offsetof(cases_entry_added, media_count), .count = 1,
     .bounded = true, .low = 0, .high = CASES_ENTRY_MEDIA},
};

static const ev_field cases_action_set_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_action_set, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "action", .scalar = EV_U32, .offset = offsetof(cases_action_set, action), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_action_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "assignee", .scalar = EV_U32, .offset = offsetof(cases_action_set, assignee), .count = 1},
    {.name = "due", .scalar = EV_I32, .offset = offsetof(cases_action_set, due), .count = 1, .bounded = true, .low = 0,
     .high = CASES_DAY_MAX},
    {.name = "what_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_action_set, what_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CASES_WHAT_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(cases_action_set, reserved), .count = 1},
};

static const ev_field cases_action_done_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_action_done, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "action", .scalar = EV_U32, .offset = offsetof(cases_action_done, action), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_action_done, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "result_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_action_done, result_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_RESULT_MAX},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(cases_action_done, done), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_action_done, reserved), .count = 1},
};

static const ev_field cases_outcome_set_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_outcome_set, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "profile", .scalar = EV_U32, .offset = offsetof(cases_outcome_set, profile), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_outcome_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "photo", .scalar = EV_U32, .offset = offsetof(cases_outcome_set, photo), .count = 1},
    {.name = "ban_from", .scalar = EV_I32, .offset = offsetof(cases_outcome_set, ban_from), .count = 1,
     .bounded = true, .low = 0, .high = CASES_DAY_MAX},
    {.name = "ban_to", .scalar = EV_I32, .offset = offsetof(cases_outcome_set, ban_to), .count = 1,
     .bounded = true, .low = 0, .high = CASES_DAY_MAX},
    {.name = "day", .scalar = EV_I32, .offset = offsetof(cases_outcome_set, day), .count = 1,
     .bounded = true, .low = CASES_DAY_MIN, .high = CASES_DAY_MAX},
    {.name = "authority_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_outcome_set, authority_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_AUTHORITY_MAX},
    {.name = "reference_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_outcome_set, reference_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CASES_REFERENCE_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(cases_outcome_set, outcome), .count = 1,
     .bounded = true, .low = CASES_OUTCOME_WITHDRAWN, .high = CASES_OUTCOME_REPORTED},
    {.name = "ban_scope", .scalar = EV_U8, .offset = offsetof(cases_outcome_set, ban_scope), .count = 1,
     .bounded = true, .low = CASES_BAN_NONE, .high = CASES_BAN_SERIES},
    {.name = "series_count", .scalar = EV_U8, .offset = offsetof(cases_outcome_set, series_count), .count = 1,
     .bounded = true, .low = 0, .high = CASES_SERIES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_outcome_set, reserved), .count = 5},
    {.name = "series", .scalar = EV_U8, .offset = offsetof(cases_outcome_set, series), .count = CASES_SERIES_BYTES},
};

static const ev_field cases_access_set_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_access_set, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_access_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_access_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "end_day", .scalar = EV_I32, .offset = offsetof(cases_access_set, end_day), .count = 1,
     .bounded = true, .low = 0, .high = CASES_DAY_MAX},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(cases_access_set, level), .count = 1,
     .bounded = true, .low = CASES_LEVEL_REVOKED, .high = CASES_LEVEL_CONTRIBUTE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_access_set, reserved), .count = 3},
};

static const ev_field cases_viewed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(cases_viewed, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_viewed, person), .count = 1},
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_viewed, case_id), .count = 1},
    {.name = "profile", .scalar = EV_U32, .offset = offsetof(cases_viewed, profile), .count = 1},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(cases_viewed, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(cases_viewed, action), .count = 1,
     .bounded = true, .low = CASES_ACTION_FIRST, .high = CASES_ACTION_LAST},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(cases_viewed, outcome), .count = 1,
     .bounded = true, .low = CASES_SEEN_ALLOWED, .high = CASES_SEEN_INVALID},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(cases_viewed, caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_viewed, reserved), .count = 7},
};

static const ev_field cases_erased_fields[] = {
    {.name = "target", .scalar = EV_U32, .offset = offsetof(cases_erased, target), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_erased, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "target_kind", .scalar = EV_U8, .offset = offsetof(cases_erased, target_kind), .count = 1,
     .bounded = true, .low = CASES_TARGET_CASE, .high = CASES_TARGET_PROFILE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_erased, reserved), .count = 5},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(cases_erased, reason_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CASES_REASON_TEXT_MAX},
};

static const ev_field cases_exported_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_exported, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_exported, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(cases_exported, bytes), .count = 1,
     .bounded = true, .low = 1, .high = CASES_EXPORT_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(cases_exported, reserved), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(cases_exported, hash), .count = CASES_HASH_BYTES},
};

static const ev_field cases_media_set_fields[] = {
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(cases_media_set, bytes), .count = 1},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(cases_media_set, media), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "owner", .scalar = EV_U32, .offset = offsetof(cases_media_set, owner), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_media_set, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "owner_kind", .scalar = EV_U8, .offset = offsetof(cases_media_set, owner_kind), .count = 1,
     .bounded = true, .low = CASES_OWNER_CASE, .high = CASES_OWNER_ARTICLE},
    {.name = "scope", .scalar = EV_U8, .offset = offsetof(cases_media_set, scope), .count = 1,
     .bounded = true, .low = CASES_SCOPE_STAFF, .high = CASES_SCOPE_CASE},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(cases_media_set, type), .count = 1,
     .bounded = true, .low = CASES_TYPE_JPEG, .high = CASES_TYPE_QUICKTIME},
    {.name = "parts", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(cases_media_set, parts), .count = 1,
     .bounded = true, .low = 1, .high = CASES_MEDIA_PARTS},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(cases_media_set, hash), .count = CASES_HASH_BYTES},
};

static const ev_field cases_media_part_fields[] = {
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(cases_media_part, hash), .count = CASES_HASH_BYTES},
};

static const ev_field cases_media_seen_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(cases_media_seen, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_media_seen, person), .count = 1},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(cases_media_seen, media), .count = 1},
    {.name = "owner", .scalar = EV_U32, .offset = offsetof(cases_media_seen, owner), .count = 1},
    {.name = "owner_kind", .scalar = EV_U8, .offset = offsetof(cases_media_seen, owner_kind), .count = 1,
     .bounded = true, .low = 0, .high = CASES_OWNER_ARTICLE},
    {.name = "act", .scalar = EV_U8, .offset = offsetof(cases_media_seen, act), .count = 1,
     .bounded = true, .low = CASES_MEDIA_OPEN, .high = CASES_MEDIA_ORIGINAL},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(cases_media_seen, why), .count = 1,
     .bounded = true, .low = CASES_WHY_ALLOWED, .high = CASES_WHY_FAILED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_media_seen, reserved), .count = 1},
};

static const ev_field cases_upload_opened_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(cases_upload_opened, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(cases_upload_opened, bytes), .count = 1},
    {.name = "upload", .scalar = EV_U32, .offset = offsetof(cases_upload_opened, upload), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "owner", .scalar = EV_U32, .offset = offsetof(cases_upload_opened, owner), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_upload_opened, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "owner_kind", .scalar = EV_U8, .offset = offsetof(cases_upload_opened, owner_kind), .count = 1,
     .bounded = true, .low = CASES_OWNER_CASE, .high = CASES_OWNER_ARTICLE},
    {.name = "scope", .scalar = EV_U8, .offset = offsetof(cases_upload_opened, scope), .count = 1,
     .bounded = true, .low = CASES_SCOPE_STAFF, .high = CASES_SCOPE_CASE},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(cases_upload_opened, kind), .count = 1,
     .bounded = true, .low = CASES_UPLOAD_IMAGE, .high = CASES_UPLOAD_VIDEO},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(cases_upload_opened, parts), .count = 1,
     .bounded = true, .low = 1, .high = CASES_MEDIA_PARTS},
};

static const ev_field cases_rights_changed_fields[] = {
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(cases_rights_changed, case_id), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_rights_changed, person), .count = 1},
};

static const ev_field cases_article_upload_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(cases_article_upload, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(cases_article_upload, bytes), .count = 1},
    {.name = "upload", .scalar = EV_U32, .offset = offsetof(cases_article_upload, upload), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "article", .scalar = EV_U32, .offset = offsetof(cases_article_upload, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(cases_article_upload, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(cases_article_upload, kind), .count = 1,
     .bounded = true, .low = CASES_UPLOAD_IMAGE, .high = CASES_UPLOAD_VIDEO},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(cases_article_upload, parts), .count = 1,
     .bounded = true, .low = 1, .high = CASES_MEDIA_PARTS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(cases_article_upload, reserved), .count = 2},
};

static const ev_field cases_media_removed_fields[] = {
    {.name = "media", .scalar = EV_U32, .offset = offsetof(cases_media_removed, media), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "article", .scalar = EV_U32, .offset = offsetof(cases_media_removed, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(cases_media_removed, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

const ev_entry cases_case_set_entry = {
    .name = "cases.case_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_case_set),
    .fields = cases_case_set_fields, .field_count = sizeof cases_case_set_fields / sizeof cases_case_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_CASE_TEXT_MAX};

const ev_entry cases_related_entry = {
    .name = "cases.related", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_related),
    .fields = cases_related_fields, .field_count = sizeof cases_related_fields / sizeof cases_related_fields[0]};

const ev_entry cases_person_set_entry = {
    .name = "cases.person_set", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_person_set),
    .fields = cases_person_set_fields, .field_count = sizeof cases_person_set_fields / sizeof cases_person_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_PROFILE_TEXT_MAX};

const ev_entry cases_person_role_entry = {
    .name = "cases.person_role", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_person_role),
    .fields = cases_person_role_fields, .field_count = sizeof cases_person_role_fields / sizeof cases_person_role_fields[0]};

const ev_entry cases_entry_added_entry = {
    .name = "cases.entry_added", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_entry_added),
    .fields = cases_entry_added_fields, .field_count = sizeof cases_entry_added_fields / sizeof cases_entry_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_ENTRY_TEXT_MAX};

const ev_entry cases_action_set_entry = {
    .name = "cases.action_set", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_action_set),
    .fields = cases_action_set_fields, .field_count = sizeof cases_action_set_fields / sizeof cases_action_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_WHAT_MAX};

const ev_entry cases_action_done_entry = {
    .name = "cases.action_done", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_action_done),
    .fields = cases_action_done_fields, .field_count = sizeof cases_action_done_fields / sizeof cases_action_done_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_RESULT_MAX};

const ev_entry cases_outcome_set_entry = {
    .name = "cases.outcome_set", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_outcome_set),
    .fields = cases_outcome_set_fields, .field_count = sizeof cases_outcome_set_fields / sizeof cases_outcome_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_OUTCOME_TEXT_MAX};

const ev_entry cases_access_set_entry = {
    .name = "cases.access_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_access_set),
    .fields = cases_access_set_fields, .field_count = sizeof cases_access_set_fields / sizeof cases_access_set_fields[0]};

const ev_entry cases_viewed_entry = {
    .name = "cases.viewed", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_viewed),
    .fields = cases_viewed_fields, .field_count = sizeof cases_viewed_fields / sizeof cases_viewed_fields[0]};

const ev_entry cases_erased_entry = {
    .name = "cases.erased", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_erased),
    .fields = cases_erased_fields, .field_count = sizeof cases_erased_fields / sizeof cases_erased_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CASES_REASON_TEXT_MAX};

const ev_entry cases_exported_entry = {
    .name = "cases.exported", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(cases_exported),
    .fields = cases_exported_fields, .field_count = sizeof cases_exported_fields / sizeof cases_exported_fields[0]};

const ev_entry cases_media_set_entry = {
    .name = "cases.media_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_media_set),
    .fields = cases_media_set_fields, .field_count = sizeof cases_media_set_fields / sizeof cases_media_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CASES_MEDIA_HASHES, .tail_record_bytes = sizeof(cases_media_part),
    .tail_fields = cases_media_part_fields,
    .tail_field_count = sizeof cases_media_part_fields / sizeof cases_media_part_fields[0]};

const ev_entry cases_media_seen_entry = {
    .name = "cases.media_seen", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_media_seen),
    .fields = cases_media_seen_fields, .field_count = sizeof cases_media_seen_fields / sizeof cases_media_seen_fields[0]};

const ev_entry cases_upload_opened_entry = {
    .name = "cases.upload_opened", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_upload_opened),
    .fields = cases_upload_opened_fields, .field_count = sizeof cases_upload_opened_fields / sizeof cases_upload_opened_fields[0]};

const ev_entry cases_rights_changed_entry = {
    .name = "cases.rights_changed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_rights_changed),
    .fields = cases_rights_changed_fields,
    .field_count = sizeof cases_rights_changed_fields / sizeof cases_rights_changed_fields[0]};

const ev_entry cases_article_upload_entry = {
    .name = "cases.article_upload", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_article_upload),
    .fields = cases_article_upload_fields,
    .field_count = sizeof cases_article_upload_fields / sizeof cases_article_upload_fields[0]};

const ev_entry cases_media_removed_entry = {
    .name = "cases.media_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(cases_media_removed),
    .fields = cases_media_removed_fields, .field_count = sizeof cases_media_removed_fields / sizeof cases_media_removed_fields[0]};

static const ev_entry *const cases_entries[] = {
    &cases_case_set_entry,    &cases_related_entry,    &cases_person_set_entry,  &cases_person_role_entry,
    &cases_entry_added_entry, &cases_action_set_entry, &cases_action_done_entry, &cases_outcome_set_entry,
    &cases_access_set_entry,  &cases_viewed_entry,     &cases_erased_entry,      &cases_exported_entry,
    &clock_tick_entry,        &call_asked_entry,       &call_reply_entry,        &declare_row_entry,
    &clock_wake_entry,        &cases_media_set_entry,  &cases_media_seen_entry,  &cases_upload_opened_entry,
    &cases_rights_changed_entry, &upload_asked_entry,  &upload_finished_entry,   &upload_answer_entry,
    &upload_serve_entry,      &upload_sent_entry,      &upload_revoked_entry,    &upload_sweep_entry,
    &cases_article_upload_entry, &cases_media_removed_entry, &upload_article_asked_entry};

static const ev_catalog *const cases_libraries[] = {&clock_library, &call_library, &declare_library, &upload_library};

const ev_catalog cases_catalog = {
    .name = "house.cases",
    .scope = CASES_SCOPE,
    .entries = cases_entries,
    .entry_count = sizeof cases_entries / sizeof cases_entries[0],
    .libraries = cases_libraries,
    .library_count = sizeof cases_libraries / sizeof cases_libraries[0],
};
