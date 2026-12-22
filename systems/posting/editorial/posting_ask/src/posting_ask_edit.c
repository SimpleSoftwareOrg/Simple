#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char *const EDIT_NAMES[] = {"post_id", "text_blob", "images", "text"};
static const char *const BLOB_NAMES[] = {"hash", "bytes"};

static const args_keys EDIT_KEYS = {.names = EDIT_NAMES, .count = 4, .echo = ARGS_ECHO_NONE};
static const args_keys BLOB_KEYS = {.names = BLOB_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field BLOB_FIELD = {.name = "text_blob", .missing = "bad", .wrong = "bad"};
static const args_field IMAGES_FIELD = {.name = "images", .missing = NULL, .wrong = "bad"};

typedef struct posting_ask_edit_input {
    editorial_posting_edit_blob event;
    core_str_t text;
    bool given_inline;
} posting_ask_edit_input;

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

static bool parse_inline_text(const posting_ask_run *run, posting_ask_edit_input *input, uint8_t *out_reason) {
    core_str_t text = {NULL, 0};
    *out_reason = POSTING_REASON_BAD_ARGS;
    if (args_value(run->reader, "text_blob") != NULL) return false;
    if (!json_get_str(args_value(run->reader, "text"), &text)) return false;
    if (text.len > EDITORIAL_TEXT_MAX) {
        *out_reason = POSTING_REASON_TOO_LONG;
        return false;
    }
    input->text = text;
    input->given_inline = true;
    if (!posting_ask_narrow_u16(text.len, &input->event.text_bytes)) return false;
    return sha256_of(text.len > 0 ? text.ptr : "", text.len, input->event.blob_hash);
}

static bool parse_text_source(const posting_ask_run *run, posting_ask_edit_input *input, uint8_t *out_reason) {
    if (args_value(run->reader, "text") != NULL) return parse_inline_text(run, input, out_reason);
    return parse_blob_ref(run, &input->event, out_reason);
}

static bool parse_optional_images(const posting_ask_run *run, editorial_posting_edit_blob *event, uint8_t *out_reason) {
    const json_value_t *images = NULL;
    args_rc img_rc = args_presence(run->reader, &IMAGES_FIELD, &images);
    if (img_rc == ARGS_ABSENT) return true;
    if (img_rc == ARGS_FAILED) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    event->has_images = 1u;
    return posting_ask_parse_images(images, event->images, &event->image_count, out_reason);
}

static bool parse_edit_args(const posting_ask_run *run, posting_ask_edit_input *input, uint8_t *out_reason) {
    core_str_t post_str = {NULL, 0};
    if (!args_known(run->reader, &EDIT_KEYS) || args_string(run->reader, &POST_ID_FIELD, &post_str) != ARGS_GIVEN ||
        !posting_ask_parse_hex(post_str, input->event.post_id, EDITORIAL_ID_BYTES)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    return parse_text_source(run, input, out_reason) && parse_optional_images(run, &input->event, out_reason);
}

static bool posting_ask_can_draft_person(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_REJECTED_STATE || state == EDITORIAL_POST_WITHDRAWN_STATE;
}

static void emit_edit_request(const posting_ask_run *run, const posting_ask_edit_input *input) {
    if (input->given_inline) {
        posting_ask_finish_edit(run, &input->event, input->text.len > 0 ? input->text.ptr : "");
        return;
    }
    (void)posting_ask_emit_edit_blob(run->out, &input->event);
}

static void submit_edit_target(const posting_ask_run *run, posting_ask_edit_input *input) {
    editorial_posting_edit_blob *event = &input->event;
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
    emit_edit_request(run, input);
}

void posting_ask_do_edit(const posting_ask_run *run) {
    posting_ask_edit_input input;
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    uint8_t outcome;
    memset(&input, 0, sizeof input);
    input.event.call = *run->call;
    if (!parse_edit_args(run, &input, &reason)) {
        outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_OUTCOME_INVALID : POSTING_OUTCOME_REFUSED;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    submit_edit_target(run, &input);
}

static bool edit_quote_escaped(core_str_t args, size_t quote) {
    size_t slashes = 0;
    while (slashes < quote && args.ptr[quote - slashes - 1u] == '\\') slashes += 1u;
    return slashes % 2u != 0;
}

static size_t edit_opening_quote(core_str_t args, size_t offset) {
    size_t cursor = offset;
    while (cursor > 0) {
        cursor -= 1u;
        if (args.ptr[cursor] == '"' && !edit_quote_escaped(args, cursor)) return cursor;
    }
    return args.len;
}

static size_t edit_before_blanks(core_str_t args, size_t end) {
    size_t cursor = end;
    while (cursor > 0 && strchr(" \t\r\n", args.ptr[cursor - 1u]) != NULL) cursor -= 1u;
    return cursor;
}

static bool edit_value_of_text(core_str_t args, size_t quote) {
    static const char key[] = "\"text\"";
    size_t width = sizeof key - 1u;
    size_t cursor = edit_before_blanks(args, quote);
    if (cursor == 0 || args.ptr[cursor - 1u] != ':') return false;
    cursor = edit_before_blanks(args, cursor - 1u);
    return cursor >= width && memcmp(args.ptr + cursor - width, key, width) == 0;
}

bool posting_ask_edit_text_not_utf8(core_str_t args, core_arena_t *arena) {
    const json_value_t *root = NULL;
    size_t offset = 0;
    size_t quote;
    if (json_parse(arena, args, NULL, &root, &offset) != JSON_E_UTF8 || offset > args.len) return false;
    quote = edit_opening_quote(args, offset);
    return quote < args.len && edit_value_of_text(args, quote);
}
