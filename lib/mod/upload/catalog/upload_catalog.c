#include "lib/mod/upload/catalog/upload_catalog.h"

static const ev_field upload_hash_fields[] = {
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(upload_hash, hash), .count = UPLOAD_HASH_BYTES},
};

static const ev_field upload_asked_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_asked, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_asked, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_asked, bytes), .count = 1},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(upload_asked, number), .count = 1},
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(upload_asked, case_id), .count = 1},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(upload_asked, email_bytes), .count = 1,
     .bounded = true, .low = 1, .high = UPLOAD_EMAIL_MAX},
    {.name = "route", .scalar = EV_U8, .offset = offsetof(upload_asked, route), .count = 1,
     .bounded = true, .low = UPLOAD_ASK_OPEN, .high = UPLOAD_ASK_ORIGINAL},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(upload_asked, kind), .count = 1,
     .bounded = true, .low = UPLOAD_KIND_NONE, .high = UPLOAD_KIND_VIDEO},
    {.name = "scope", .scalar = EV_U8, .offset = offsetof(upload_asked, scope), .count = 1,
     .bounded = true, .low = UPLOAD_SCOPE_NONE, .high = UPLOAD_SCOPE_CASE},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(upload_asked, part), .count = 1,
     .bounded = true, .low = 0, .high = UPLOAD_PART_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_asked, reserved), .count = UPLOAD_ASKED_RESERVED},
};

static const ev_field upload_part_put_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_part_put, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_part_put, conn), .count = 1},
    {.name = "upload", .scalar = EV_U32, .offset = offsetof(upload_part_put, upload), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(upload_part_put, bytes), .count = 1,
     .bounded = true, .low = 0, .high = UPLOAD_PART_BYTES},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(upload_part_put, outcome), .count = 1,
     .bounded = true, .low = UPLOAD_PUT_OK, .high = UPLOAD_PUT_CUT},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(upload_part_put, part), .count = 1,
     .bounded = true, .low = 0, .high = UPLOAD_PART_LAST},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(upload_part_put, type), .count = 1,
     .bounded = true, .low = UPLOAD_TYPE_UNKNOWN, .high = UPLOAD_TYPE_QUICKTIME},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_part_put, reserved), .count = UPLOAD_PUT_RESERVED},
};

static const ev_field upload_finished_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_finished, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_finished, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_finished, bytes), .count = 1},
    {.name = "upload", .scalar = EV_U32, .offset = offsetof(upload_finished, upload), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(upload_finished, outcome), .count = 1,
     .bounded = true, .low = UPLOAD_PUT_OK, .high = UPLOAD_PUT_CUT},
    {.name = "parts", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(upload_finished, parts), .count = 1,
     .bounded = true, .low = 0, .high = UPLOAD_PARTS_MAX},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(upload_finished, type), .count = 1,
     .bounded = true, .low = UPLOAD_TYPE_UNKNOWN, .high = UPLOAD_TYPE_QUICKTIME},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_finished, reserved), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(upload_finished, hash), .count = UPLOAD_HASH_BYTES},
};

static const ev_field upload_answer_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_answer, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_answer, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_answer, bytes), .count = 1},
    {.name = "upload", .scalar = EV_U32, .offset = offsetof(upload_answer, upload), .count = 1},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(upload_answer, media), .count = 1},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(upload_answer, status), .count = 1,
     .bounded = true, .low = UPLOAD_STATUS_LOW, .high = UPLOAD_STATUS_HIGH},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(upload_answer, parts), .count = 1,
     .bounded = true, .low = 0, .high = UPLOAD_PARTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_answer, reserved), .count = UPLOAD_ANSWER_RESERVED},
};

static const ev_field upload_serve_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_serve, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_serve, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_serve, bytes), .count = 1},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(upload_serve, media), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(upload_serve, type), .count = 1,
     .bounded = true, .low = UPLOAD_TYPE_JPEG, .high = UPLOAD_TYPE_QUICKTIME},
    {.name = "store", .scalar = EV_U8, .offset = offsetof(upload_serve, store), .count = 1,
     .bounded = true, .low = UPLOAD_STORE_MEDIA, .high = UPLOAD_STORE_EXPORTS},
    {.name = "parts", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(upload_serve, parts), .count = 1,
     .bounded = true, .low = 1, .high = UPLOAD_PARTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_serve, reserved), .count = 1},
};

static const ev_field upload_sent_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_sent, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_sent, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_sent, bytes), .count = 1},
    {.name = "media", .scalar = EV_U32, .offset = offsetof(upload_sent, media), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(upload_sent, outcome), .count = 1,
     .bounded = true, .low = UPLOAD_SENT_WHOLE, .high = UPLOAD_SENT_MISSING},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_sent, reserved), .count = UPLOAD_SENT_RESERVED},
};

static const ev_field upload_revoked_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_revoked, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_revoked, conn), .count = 1},
};

static const ev_field upload_sweep_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_sweep, starts), .count = 1},
};

static const ev_field upload_article_asked_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(upload_article_asked, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(upload_article_asked, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(upload_article_asked, bytes), .count = 1},
    {.name = "article", .scalar = EV_U32, .offset = offsetof(upload_article_asked, article), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(upload_article_asked, email_bytes), .count = 1,
     .bounded = true, .low = 1, .high = UPLOAD_EMAIL_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(upload_article_asked, kind), .count = 1,
     .bounded = true, .low = UPLOAD_KIND_IMAGE, .high = UPLOAD_KIND_VIDEO},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(upload_article_asked, reserved), .count = 1},
};

const ev_entry upload_asked_entry = {
    .name = "upload.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_asked),
    .fields = upload_asked_fields, .field_count = sizeof upload_asked_fields / sizeof upload_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = UPLOAD_EMAIL_MAX};

const ev_entry upload_part_put_entry = {
    .name = "upload.part_put", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_part_put),
    .fields = upload_part_put_fields, .field_count = sizeof upload_part_put_fields / sizeof upload_part_put_fields[0]};

const ev_entry upload_finished_entry = {
    .name = "upload.finished", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_finished),
    .fields = upload_finished_fields, .field_count = sizeof upload_finished_fields / sizeof upload_finished_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = UPLOAD_PARTS_MAX * UPLOAD_HASH_BYTES,
    .tail_record_bytes = sizeof(upload_hash), .tail_fields = upload_hash_fields,
    .tail_field_count = sizeof upload_hash_fields / sizeof upload_hash_fields[0]};

const ev_entry upload_answer_entry = {
    .name = "upload.answer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_answer),
    .fields = upload_answer_fields, .field_count = sizeof upload_answer_fields / sizeof upload_answer_fields[0]};

const ev_entry upload_serve_entry = {
    .name = "upload.serve", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_serve),
    .fields = upload_serve_fields, .field_count = sizeof upload_serve_fields / sizeof upload_serve_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = UPLOAD_PARTS_MAX * UPLOAD_HASH_BYTES,
    .tail_record_bytes = sizeof(upload_hash), .tail_fields = upload_hash_fields,
    .tail_field_count = sizeof upload_hash_fields / sizeof upload_hash_fields[0]};

const ev_entry upload_sent_entry = {
    .name = "upload.sent", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_sent),
    .fields = upload_sent_fields, .field_count = sizeof upload_sent_fields / sizeof upload_sent_fields[0]};

const ev_entry upload_revoked_entry = {
    .name = "upload.revoked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_revoked),
    .fields = upload_revoked_fields, .field_count = sizeof upload_revoked_fields / sizeof upload_revoked_fields[0]};

const ev_entry upload_sweep_entry = {
    .name = "upload.sweep", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_sweep),
    .fields = upload_sweep_fields, .field_count = sizeof upload_sweep_fields / sizeof upload_sweep_fields[0]};

const ev_entry upload_article_asked_entry = {
    .name = "upload.article_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(upload_article_asked),
    .fields = upload_article_asked_fields,
    .field_count = sizeof upload_article_asked_fields / sizeof upload_article_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = UPLOAD_EMAIL_MAX};

static const ev_entry *const upload_entries[] = {
    &upload_asked_entry,
    &upload_part_put_entry,
    &upload_finished_entry,
    &upload_answer_entry,
    &upload_serve_entry,
    &upload_sent_entry,
    &upload_revoked_entry,
    &upload_sweep_entry,
    &upload_article_asked_entry,
};

const ev_catalog upload_library = {
    .name = "upload",
    .scope = EV_SCOPE_LIBRARY,
    .entries = upload_entries,
    .entry_count = sizeof upload_entries / sizeof upload_entries[0],
};
