#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char *const EDIT_NAMES[] = {"post_id", "text_blob", "images", "text"};
static const char *const BLOB_NAMES[] = {"hash", "bytes"};

static const args_keys EDIT_KEYS = {.names = EDIT_NAMES, .count = 4, .echo = ARGS_ECHO_NONE};
static const args_keys BLOB_KEYS = {.names = BLOB_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field BLOB_FIELD = {.name = "text_blob", .missing = "bad", .wrong = "bad"};
static const args_field IMAGES_FIELD = {.name = "images", .missing = NULL, .wrong = "bad"};

static bool valid_variant_char(unsigned char ch_byte) {
    bool lower = ch_byte >= 'a' && ch_byte <= 'z';
    bool digit = ch_byte >= '0' && ch_byte <= '9';
    return lower || digit || ch_byte == '-';
}

static bool copy_one_variant(const json_value_t *item, char slot[EDITORIAL_IMAGE_NAME_BYTES], uint8_t *out_reason) {
    core_str_t name = {NULL, 0};
    if (!json_get_str(item, &name) || name.len == 0 || name.len > EDITORIAL_IMAGE_NAME_BYTES) {
        *out_reason = POSTING_REASON_BAD_RULE;
        return false;
    }
    for (size_t idx = 0; idx < name.len; idx++) {
        if (!valid_variant_char((unsigned char)name.ptr[idx])) {
            *out_reason = POSTING_REASON_BAD_RULE;
            return false;
        }
    }
    memcpy(slot, name.ptr, name.len);
    return true;
}

bool posting_ask_parse_images(const json_value_t *array, char out_images[EDITORIAL_IMAGES_BYTES],
                              uint8_t *out_count, uint8_t *out_reason) {
    size_t count;
    memset(out_images, 0, EDITORIAL_IMAGES_BYTES);
    *out_count = 0;
    if (json_type(array) != JSON_ARRAY) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    count = json_len(array);
    if (count > EDITORIAL_IMAGES_MAX) {
        *out_reason = POSTING_REASON_TOO_MANY_IMAGES;
        return false;
    }
    for (size_t idx = 0; idx < count; idx++) {
        if (!copy_one_variant(json_at(array, idx), out_images + idx * EDITORIAL_IMAGE_NAME_BYTES, out_reason)) {
            return false;
        }
    }
    return posting_ask_narrow_u8(count, out_count);
}

static bool read_blob_size(const json_value_t *blob, uint16_t *out_bytes, uint8_t *out_reason) {
    uint64_t size = 0;
    if (!json_get_u64(json_obj_get(blob, core_str_from_cstr("bytes")), &size)) {
        *out_reason = POSTING_REASON_BAD_BLOB;
        return false;
    }
    if (size > EDITORIAL_TEXT_MAX) {
        *out_reason = POSTING_REASON_TOO_LONG;
        return false;
    }
    return posting_ask_narrow_u16((size_t)size, out_bytes);
}

static bool parse_blob_ref(const posting_ask_run *run, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    const json_value_t *blob = NULL;
    core_str_t hash_str = {NULL, 0};
    if (args_presence(run->reader, &BLOB_FIELD, &blob) != ARGS_GIVEN) {
        *out_reason = POSTING_REASON_INLINE_TEXT;
        return false;
    }
    if (json_type(blob) != JSON_OBJECT || !args_known_in(run->reader, blob, &BLOB_KEYS, (core_str_t){NULL, 0})) {
        *out_reason = POSTING_REASON_BAD_BLOB;
        return false;
    }
    if (!json_get_str(json_obj_get(blob, core_str_from_cstr("hash")), &hash_str) ||
        !posting_ask_parse_hex(hash_str, event->blob_hash, EDITORIAL_HASH_BYTES)) {
        *out_reason = POSTING_REASON_BAD_BLOB;
        return false;
    }
    return read_blob_size(blob, &event->text_bytes, out_reason);
}

static bool parse_optional_images(const posting_ask_run *run, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    const json_value_t *images = NULL;
    args_rc img_rc = args_presence(run->reader, &IMAGES_FIELD, &images);
    if (img_rc == ARGS_ABSENT) return true;
    if (img_rc == ARGS_FAILED) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    event->has_images = 1u;
    return posting_ask_parse_images(images, event->images, &event->image_count, out_reason);
}

static bool parse_edit_args(const posting_ask_run *run, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    core_str_t post_str = {NULL, 0};
    if (args_value(run->reader, "text") != NULL) { *out_reason = POSTING_REASON_INLINE_TEXT; return false; }
    if (!args_known(run->reader, &EDIT_KEYS) || args_string(run->reader, &POST_ID_FIELD, &post_str) != ARGS_GIVEN ||
        !posting_ask_parse_hex(post_str, event->post_id, EDITORIAL_ID_BYTES)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    return parse_blob_ref(run, event, out_reason) && parse_optional_images(run, event, out_reason);
}

static bool posting_ask_can_draft_person(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_REJECTED_STATE || state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static void submit_edit_target(const posting_ask_run *run, editorial_posting_edit_blob *event) {
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (!posting_ask_can_draft_person(entry->state)) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (entry->revision == UINT32_MAX) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
        return;
    }
    event->revision = entry->revision + 1u;
    (void)posting_ask_emit_edit_blob(run->out, event);
}

void posting_ask_do_edit(const posting_ask_run *run) {
    editorial_posting_edit_blob event;
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    uint8_t outcome;
    memset(&event, 0, sizeof event);
    event.call = *run->call;
    if (!parse_edit_args(run, &event, &reason)) {
        outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_OUTCOME_INVALID : POSTING_OUTCOME_REFUSED;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    submit_edit_target(run, &event);
}
