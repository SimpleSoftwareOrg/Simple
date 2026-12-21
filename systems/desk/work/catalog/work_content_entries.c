#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_club_job_content) == WORK_CLUB_JOB_CONTENT_BYTES, "job_content is 152 bytes");
_Static_assert(offsetof(work_club_job_content, lease_seq) == 128, "job_content.lease_seq at 128");
_Static_assert(offsetof(work_club_job_content, text_bytes) == 136, "job_content.text_bytes at 136");
_Static_assert(offsetof(work_club_job_content, site_id) == 140, "job_content.site_id at 140");
_Static_assert(offsetof(work_club_job_content, flags) == 142, "job_content.flags at 142");
_Static_assert(offsetof(work_club_job_content, has_text_blob) == 143, "job_content.has_text_blob at 143");
_Static_assert(offsetof(work_club_job_content, image_count) == 144, "job_content.image_count at 144");
_Static_assert(offsetof(work_club_job_content, committed) == 145, "job_content.committed at 145");
_Static_assert(offsetof(work_club_job_content, reserved) == 146, "job_content.reserved at 146");
_Static_assert(sizeof(work_club_fail_detail) == WORK_CLUB_FAIL_DETAIL_BYTES, "fail_detail is 40 bytes");
_Static_assert(offsetof(work_club_fail_detail, untypeable_count) == 24, "fail_detail.untypeable_count at 24");
_Static_assert(offsetof(work_club_fail_detail, fail_code) == 28, "fail_detail.fail_code at 28");
_Static_assert(offsetof(work_club_fail_detail, blob_slot) == 29, "fail_detail.blob_slot at 29");
_Static_assert(offsetof(work_club_fail_detail, reserved) == 30, "fail_detail.reserved at 30");
_Static_assert(sizeof(work_content_failed) == WORK_CONTENT_FAILED_BYTES, "content_failed is 48 bytes");
_Static_assert(offsetof(work_content_failed, fail_code) == 40, "content_failed.fail_code at 40");
_Static_assert(offsetof(work_content_failed, blob_slot) == 41, "content_failed.blob_slot at 41");
_Static_assert(offsetof(work_content_failed, reserved) == 42, "content_failed.reserved at 42");
_Static_assert(sizeof(work_content_field) == WORK_CONTENT_FIELD_BYTES, "content_field is 56 bytes");
_Static_assert(offsetof(work_content_field, field_code) == 44, "content_field.field_code at 44");
_Static_assert(offsetof(work_content_field, reserved) == 45, "content_field.reserved at 45");
_Static_assert(sizeof(work_content_bound) == WORK_CONTENT_BOUND_BYTES, "content_bound is 240 bytes");
_Static_assert(offsetof(work_content_bound, image_hashes) == 96, "content_bound.image_hashes at 96");
_Static_assert(offsetof(work_content_bound, field_count) == 224, "content_bound.field_count at 224");
_Static_assert(offsetof(work_content_bound, has_text_blob) == 226, "content_bound.has_text_blob at 226");
_Static_assert(offsetof(work_content_bound, image_count) == 227, "content_bound.image_count at 227");
_Static_assert(offsetof(work_content_bound, reserved) == 228, "content_bound.reserved at 228");
_Static_assert(sizeof(work_media_stage_wanted) == WORK_MEDIA_STAGE_WANTED_BYTES, "stage_wanted is 48 bytes");
_Static_assert(offsetof(work_media_stage_wanted, image_count) == 40, "stage_wanted.image_count at 40");
_Static_assert(offsetof(work_media_stage_wanted, reserved) == 41, "stage_wanted.reserved at 41");
_Static_assert(sizeof(work_media_staged) == WORK_MEDIA_STAGED_BYTES, "media_staged is 48 bytes");
_Static_assert(offsetof(work_media_staged, succeeded) == 40, "media_staged.succeeded at 40");
_Static_assert(offsetof(work_media_staged, image_count) == 41, "media_staged.image_count at 41");
_Static_assert(offsetof(work_media_staged, reason) == 42, "media_staged.reason at 42");
_Static_assert(offsetof(work_media_staged, reserved) == 43, "media_staged.reserved at 43");
_Static_assert(sizeof(work_media_dir_set) == WORK_MEDIA_DIR_SET_BYTES, "media_dir_set is 8 bytes");
_Static_assert(sizeof(work_guest_blob_type_wanted) == WORK_GUEST_BLOB_TYPE_WANTED_BYTES, "blob_type_wanted is 48 bytes");
_Static_assert(offsetof(work_guest_blob_type_wanted, reserved) == 47, "blob_type_wanted.reserved at 47");

static const ev_field work_content_img_ref_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(work_club_image_ref, blob_hash), .count = 32},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(work_club_image_ref, byte_len), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTENT_IMAGE_BYTES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_image_ref, reserved), .count = 4},
};

static const ev_field work_club_job_content_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_job_content, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_club_job_content, pub_id), .count = 16},
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_content, playbook_hash), .count = 32},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_content, content_hash), .count = 32},
    {.name = "text_blob_hash", .scalar = EV_U8, .offset = offsetof(work_club_job_content, text_blob_hash), .count = 32},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_job_content, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(work_club_job_content, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_TEXT_MAX},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_club_job_content, site_id), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_club_job_content, flags), .count = 1, .bounded = true, .low = 0, .high = WORK_RUN_FLAG_MASK},
    {.name = "has_text_blob", .scalar = EV_U8, .offset = offsetof(work_club_job_content, has_text_blob), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "image_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(work_club_job_content, image_count), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "committed", .scalar = EV_U8, .offset = offsetof(work_club_job_content, committed), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_job_content, reserved), .count = 6},
};

static const ev_field work_club_fail_detail_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_club_fail_detail, job_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_club_fail_detail, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "untypeable_count", .scalar = EV_U32, .offset = offsetof(work_club_fail_detail, untypeable_count), .count = 1},
    {.name = "fail_code", .scalar = EV_U8, .offset = offsetof(work_club_fail_detail, fail_code), .count = 1,
     .bounded = true, .low = 1, .high = WORK_FAIL_MAX},
    {.name = "blob_slot", .scalar = EV_U8, .offset = offsetof(work_club_fail_detail, blob_slot), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_club_fail_detail, reserved), .count = 10},
};

static const ev_field work_content_failed_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_content_failed, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_content_failed, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_content_failed, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "fail_code", .scalar = EV_U8, .offset = offsetof(work_content_failed, fail_code), .count = 1, .bounded = true, .low = 1, .high = WORK_FAIL_MAX},
    {.name = "blob_slot", .scalar = EV_U8, .offset = offsetof(work_content_failed, blob_slot), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_content_failed, reserved), .count = 6},
};

static const ev_field work_content_field_fields[] = {
    {.name = "field_hash", .scalar = EV_U8, .offset = offsetof(work_content_field, field_hash), .count = 32},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(work_content_field, offset), .count = 1},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(work_content_field, length), .count = 1},
    {.name = "key_events", .scalar = EV_U32, .offset = offsetof(work_content_field, key_events), .count = 1},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_content_field, field_code), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTENT_TEXT_FIELDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_content_field, reserved), .count = 11},
};

static const ev_field work_content_bound_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_content_bound, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_content_bound, pub_id), .count = 16},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(work_content_bound, content_hash), .count = 32},
    {.name = "text_blob_hash", .scalar = EV_U8, .offset = offsetof(work_content_bound, text_blob_hash), .count = 32},
    {.name = "image_hashes", .scalar = EV_U8, .offset = offsetof(work_content_bound, image_hashes), .count = WORK_CONTENT_IMAGE_HASHES_BYTES},
    {.name = "field_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_content_bound, field_count), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_TEXT_FIELDS_MAX},
    {.name = "has_text_blob", .scalar = EV_U8, .offset = offsetof(work_content_bound, has_text_blob), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "image_count", .scalar = EV_U8, .offset = offsetof(work_content_bound, image_count), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_content_bound, reserved), .count = 12},
};

static const ev_field work_media_stage_wanted_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_media_stage_wanted, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_media_stage_wanted, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_media_stage_wanted, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "image_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(work_media_stage_wanted, image_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_media_stage_wanted, reserved), .count = 7},
};

static const ev_field work_media_staged_fields[] = {
    {.name = "job_id", .scalar = EV_U8, .offset = offsetof(work_media_staged, job_id), .count = 16},
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(work_media_staged, pub_id), .count = 16},
    {.name = "lease_seq", .scalar = EV_U64, .offset = offsetof(work_media_staged, lease_seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "succeeded", .scalar = EV_U8, .offset = offsetof(work_media_staged, succeeded), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "image_count", .scalar = EV_U8, .offset = offsetof(work_media_staged, image_count), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTENT_IMAGES_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_media_staged, reason), .count = 1, .bounded = true, .low = 0, .high = WORK_MEDIA_ERR_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_media_staged, reserved), .count = 5},
};

static const ev_field work_media_dir_set_fields[] = {
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_media_dir_set, path_bytes), .count = 1,
     .bounded = true, .low = 1, .high = WORK_MEDIA_DIR_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_media_dir_set, reserved), .count = 6},
};

static const ev_field work_guest_blob_type_wanted_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(work_guest_blob_type_wanted, blob_hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(work_guest_blob_type_wanted, offset), .count = 1},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(work_guest_blob_type_wanted, length), .count = 1},
    {.name = "key_events", .scalar = EV_U32, .offset = offsetof(work_guest_blob_type_wanted, key_events), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_guest_blob_type_wanted, site_id), .count = 1},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(work_guest_blob_type_wanted, field_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_blob_type_wanted, reserved), .count = 1},
};

const ev_entry work_club_job_content_entry = { .name = "work.club_job_content", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_club_job_content), .fields = work_club_job_content_fields,
    .field_count = sizeof work_club_job_content_fields / sizeof work_club_job_content_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_CLUB_IMAGE_TAIL_MAX,
    .tail_record_bytes = sizeof(work_club_image_ref), .tail_fields = work_content_img_ref_fields,
    .tail_field_count = sizeof work_content_img_ref_fields / sizeof work_content_img_ref_fields[0],
};

const ev_entry work_club_fail_detail_entry = { .name = "work.club_fail_detail", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_club_fail_detail), .fields = work_club_fail_detail_fields,
    .field_count = sizeof work_club_fail_detail_fields / sizeof work_club_fail_detail_fields[0],
};

const ev_entry work_content_failed_entry = { .name = "work.content_failed", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_content_failed), .fields = work_content_failed_fields,
    .field_count = sizeof work_content_failed_fields / sizeof work_content_failed_fields[0],
};

const ev_entry work_content_bound_entry = { .name = "work.content_bound", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_content_bound), .fields = work_content_bound_fields,
    .field_count = sizeof work_content_bound_fields / sizeof work_content_bound_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_CONTENT_FIELD_TAIL_MAX,
    .tail_record_bytes = sizeof(work_content_field), .tail_fields = work_content_field_fields,
    .tail_field_count = sizeof work_content_field_fields / sizeof work_content_field_fields[0],
};

const ev_entry work_media_stage_wanted_entry = { .name = "work.media_stage_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_media_stage_wanted), .fields = work_media_stage_wanted_fields,
    .field_count = sizeof work_media_stage_wanted_fields / sizeof work_media_stage_wanted_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_CLUB_IMAGE_TAIL_MAX,
    .tail_record_bytes = sizeof(work_club_image_ref), .tail_fields = work_content_img_ref_fields,
    .tail_field_count = sizeof work_content_img_ref_fields / sizeof work_content_img_ref_fields[0],
};

const ev_entry work_media_staged_entry = { .name = "work.media_staged", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_media_staged), .fields = work_media_staged_fields,
    .field_count = sizeof work_media_staged_fields / sizeof work_media_staged_fields[0],
};

const ev_entry work_media_dir_set_entry = { .name = "work.media_dir_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_media_dir_set), .fields = work_media_dir_set_fields,
    .field_count = sizeof work_media_dir_set_fields / sizeof work_media_dir_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_MEDIA_DIR_MAX,
};

const ev_entry work_guest_blob_type_wanted_entry = { .name = "work.guest_blob_type_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_blob_type_wanted), .fields = work_guest_blob_type_wanted_fields,
    .field_count = sizeof work_guest_blob_type_wanted_fields / sizeof work_guest_blob_type_wanted_fields[0],
};
