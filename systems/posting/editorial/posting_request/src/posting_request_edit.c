#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const EDIT_NAMES[] = {"post_id", "text_blob", "images", "text", "events"};
static const char *const BLOB_NAMES[] = {"hash", "bytes"};

static const args_keys EDIT_KEYS = {.names = EDIT_NAMES, .count = 5, .echo = ARGS_ECHO_NONE};
static const args_keys BLOB_KEYS = {.names = BLOB_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field BLOB_FIELD = {.name = "text_blob", .missing = "bad", .wrong = "bad"};
static const args_field IMAGES_FIELD = {.name = "images", .missing = NULL, .wrong = "bad"};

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
    return posting_values_narrow_u16((size_t)size, out_bytes);
}

static bool parse_blob_ref(args_reader *reader, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    const json_value_t *blob = NULL;
    core_str_t hash_str = {NULL, 0};
    if (args_presence(reader, &BLOB_FIELD, &blob) != ARGS_GIVEN) {
        *out_reason = POSTING_REASON_NO_TEXT;
        return false;
    }
    if (json_type(blob) != JSON_OBJECT || !args_known_in(reader, blob, &BLOB_KEYS, (core_str_t){NULL, 0})) {
        *out_reason = POSTING_REASON_BAD_BLOB;
        return false;
    }
    if (!json_get_str(json_obj_get(blob, core_str_from_cstr("hash")), &hash_str) ||
        !posting_fields_parse_hex(hash_str, event->blob_hash, EDITORIAL_HASH_BYTES)) {
        *out_reason = POSTING_REASON_BAD_BLOB;
        return false;
    }
    return read_blob_size(blob, &event->text_bytes, out_reason);
}

static bool parse_inline_text(args_reader *reader, posting_request_edit *input, uint8_t *out_reason) {
    core_str_t text = {NULL, 0};
    *out_reason = POSTING_REASON_BAD_ARGS;
    if (args_value(reader, "text_blob") != NULL) return false;
    if (!json_get_str(args_value(reader, "text"), &text)) return false;
    if (text.len > EDITORIAL_TEXT_MAX) {
        *out_reason = POSTING_REASON_TOO_LONG;
        return false;
    }
    input->text = text;
    input->given_inline = true;
    if (!posting_values_narrow_u16(text.len, &input->event.text_bytes)) return false;
    return sha256_of(text.len > 0 ? text.ptr : "", text.len, input->event.blob_hash);
}

static bool parse_text_source(args_reader *reader, posting_request_edit *input, uint8_t *out_reason) {
    if (args_value(reader, "text") != NULL) return parse_inline_text(reader, input, out_reason);
    return parse_blob_ref(reader, &input->event, out_reason);
}

static bool parse_optional_images(args_reader *reader, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    const json_value_t *images = NULL;
    args_rc img_rc = args_presence(reader, &IMAGES_FIELD, &images);
    if (img_rc == ARGS_ABSENT) return true;
    if (img_rc == ARGS_FAILED) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    event->has_images = 1u;
    return posting_fields_parse_images(images, event->images, &event->image_count, out_reason);
}

bool posting_request_read_edit(args_reader *reader, posting_request_edit *input, uint8_t *out_reason) {
    core_str_t post_str = {NULL, 0};
    args_known(reader, &EDIT_KEYS);
    if (args_string(reader, &POST_ID_FIELD, &post_str) != ARGS_GIVEN ||
        !posting_fields_parse_hex(post_str, input->event.post_id, EDITORIAL_ID_BYTES)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    input->events = args_value(reader, "events");
    return parse_text_source(reader, input, out_reason) && parse_optional_images(reader, &input->event, out_reason);
}
