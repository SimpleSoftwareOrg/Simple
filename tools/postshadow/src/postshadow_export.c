#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "tools/postshadow/src/postshadow_internal.h"

enum { EXPORT_FIELDS = 6, EXPORT_HEX_INVALID = 255, EXPORT_DEL_BYTE = 0x7f, EXPORT_UTF8_CHUNK = 64 };

typedef struct export_slice_set {
    core_str_t fields[EXPORT_FIELDS];
} export_slice_set;

void postshadow_export_reset(postshadow_export *exported) {
    if (exported == NULL) return;
    memset(exported->dup_slots, 0, sizeof exported->dup_slots);
    exported->dup_probes = 0;
    exported->min_published_utc = 0;
    exported->max_published_utc = 0;
    exported->count = 0;
    exported->bad_lines = 0;
    exported->overflow = false;
}

bool postshadow_valid_utf8(const unsigned char *bytes, size_t length) {
    size_t offset = 0;
    if (bytes == NULL) return length == 0;
    while (offset < length) {
        size_t step = json_utf8_seq_len(bytes + offset, length - offset);
        if (step == 0 || bytes[offset] == 0) return false;
        offset += step;
    }
    return true;
}

static bool valid_utf8_chars(const char *text, size_t length) {
    unsigned char chunk[EXPORT_UTF8_CHUNK];
    size_t offset = 0;
    while (offset < length) {
        size_t avail = length - offset;
        size_t take = avail < EXPORT_UTF8_CHUNK ? avail : EXPORT_UTF8_CHUNK;
        size_t step;
        memcpy(chunk, text + offset, take);
        step = json_utf8_seq_len(chunk, take);
        if (step == 0 || chunk[0] == 0) return false;
        offset += step;
    }
    return true;
}

static uint8_t hex_nibble(unsigned char byte) {
    if (byte >= (unsigned char)'0' && byte <= (unsigned char)'9') {
        return (uint8_t)(byte - (unsigned char)'0');
    }
    if (byte >= (unsigned char)'a' && byte <= (unsigned char)'f') {
        return (uint8_t)(byte - (unsigned char)'a' + 10u);
    }
    return EXPORT_HEX_INVALID;
}

static bool postshadow_decode_hex_id(core_str_t field, uint8_t out_id[EDITORIAL_ID_BYTES]) {
    if (field.ptr == NULL || field.len != EDITORIAL_ID_BYTES * 2) return false;
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        uint8_t high = hex_nibble((unsigned char)field.ptr[index * 2]);
        uint8_t low = hex_nibble((unsigned char)field.ptr[index * 2 + 1]);
        if (high == EXPORT_HEX_INVALID || low == EXPORT_HEX_INVALID) return false;
        out_id[index] = (uint8_t)((high << 4) | low);
    }
    return true;
}

static bool parse_event_id(core_str_t field, postshadow_export_record *rec, const char **reason) {
    if (field.ptr != NULL && field.len == 1u && field.ptr[0] == '-') {
        memset(rec->event_id, 0, EDITORIAL_ID_BYTES);
        rec->is_weekly = 1u;
        return true;
    }
    if (!postshadow_decode_hex_id(field, rec->event_id)) {
        *reason = "invalid event id";
        return false;
    }
    if (postshadow_is_zero_bytes(rec->event_id, EDITORIAL_ID_BYTES)) {
        *reason = "zero event id is refused; use - for a record without an event";
        return false;
    }
    rec->is_weekly = 0;
    return true;
}

static bool parse_lang(core_str_t field, char out_lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first;
    unsigned char second;
    if (field.ptr == NULL || field.len != EDITORIAL_LANG_BYTES) return false;
    first = (unsigned char)field.ptr[0];
    second = (unsigned char)field.ptr[1];
    if (first < (unsigned char)'a' || first > (unsigned char)'z') return false;
    if (second < (unsigned char)'a' || second > (unsigned char)'z') return false;
    out_lang[0] = field.ptr[0];
    out_lang[1] = field.ptr[1];
    return true;
}

static bool valid_image_byte(unsigned char byte) {
    bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
    bool digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
    return lower || digit || byte == (unsigned char)'-';
}

static bool store_one_image(core_str_t name, char images[EDITORIAL_IMAGES_BYTES], uint8_t slot) {
    size_t offset = (size_t)slot * EDITORIAL_IMAGE_NAME_BYTES;
    if (name.len == 0 || name.len > EDITORIAL_IMAGE_NAME_BYTES) return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!valid_image_byte((unsigned char)name.ptr[index])) return false;
        images[offset + index] = name.ptr[index];
    }
    return true;
}

static bool parse_images(core_str_t field, char images[EDITORIAL_IMAGES_BYTES], uint8_t *out_count) {
    size_t start = 0;
    uint8_t count = 0;
    memset(images, 0, EDITORIAL_IMAGES_BYTES);
    *out_count = 0;
    if (field.len == 0) return true;
    while (start <= field.len) {
        size_t pos = start;
        while (pos < field.len && field.ptr[pos] != ',') pos += 1;
        if (count >= EDITORIAL_IMAGES_MAX) return false;
        if (!store_one_image((core_str_t){field.ptr + start, pos - start}, images, count)) return false;
        count += 1;
        if (pos == field.len) break;
        start = pos + 1;
    }
    *out_count = count;
    return true;
}

static bool decode_escape(unsigned char code, char *out_byte) {
    switch (code) {
    case '\\':
        *out_byte = '\\';
        return true;
    case 'n':
        *out_byte = '\n';
        return true;
    case 't':
        *out_byte = '\t';
        return true;
    case 'r':
        *out_byte = '\r';
        return true;
    default:
        return false;
    }
}

static bool append_decoded(char *dst, size_t *written, char byte) {
    if (*written >= EDITORIAL_TEXT_MAX) return false;
    dst[*written] = byte;
    *written += 1;
    return true;
}

static bool decode_text_step(core_str_t field, size_t *cursor, char *dst, size_t *written) {
    unsigned char raw = (unsigned char)field.ptr[*cursor];
    char out_byte = (char)raw;
    if (raw == 0 || raw == EXPORT_DEL_BYTE || raw < 0x20u) return false;
    if (raw != (unsigned char)'\\') {
        *cursor += 1;
        return append_decoded(dst, written, out_byte);
    }
    if (*cursor + 1 >= field.len) return false;
    if (!decode_escape((unsigned char)field.ptr[*cursor + 1], &out_byte)) return false;
    *cursor += 2;
    return append_decoded(dst, written, out_byte);
}

static bool parse_text_field(core_str_t field, char dst[EDITORIAL_TEXT_MAX], uint16_t *out_len) {
    size_t cursor = 0;
    size_t written = 0;
    while (cursor < field.len) {
        if (!decode_text_step(field, &cursor, dst, &written)) return false;
    }
    if (!valid_utf8_chars(dst, written)) return false;
    return postshadow_u16_from_size(written, out_len);
}

static bool split_tsv_fields(core_str_t line, export_slice_set *out) {
    size_t start = 0;
    uint32_t field_idx = 0;
    for (size_t pos = 0; pos <= line.len; pos++) {
        bool is_end = pos == line.len;
        if (!is_end && line.ptr[pos] != '\t') continue;
        if (field_idx >= EXPORT_FIELDS) return false;
        out->fields[field_idx] = (core_str_t){line.ptr + start, pos - start};
        field_idx += 1;
        start = pos + 1;
    }
    return field_idx == EXPORT_FIELDS;
}

static uint64_t postshadow_export_key_hash(const postshadow_export_record *rec) {
    uint64_t seed = ((uint64_t)rec->is_weekly << 24) | ((uint64_t)rec->channel << 16) |
                    ((uint64_t)(unsigned char)rec->lang[0] << 8) | (uint64_t)(unsigned char)rec->lang[1];
    uint64_t hash = postshadow_mix_hash(seed);
    if (rec->is_weekly != 0) {
        uint64_t time_bits = 0;
        memcpy(&time_bits, &rec->published_utc, sizeof time_bits);
        return postshadow_mix_hash(hash ^ time_bits);
    }
    return postshadow_mix_hash(postshadow_hash_bytes(hash, rec->event_id, EDITORIAL_ID_BYTES));
}

static bool postshadow_export_same_key(const postshadow_export_record *left, const postshadow_export_record *right) {
    if (left->is_weekly != right->is_weekly || left->channel != right->channel) return false;
    if (left->lang[0] != right->lang[0] || left->lang[1] != right->lang[1]) return false;
    if (left->is_weekly != 0) return left->published_utc == right->published_utc;
    return memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES) == 0;
}

static bool postshadow_export_dup_probe(postshadow_export *exported, const postshadow_export_record *rec,
                                        uint32_t *out_slot) {
    uint64_t mask = (uint64_t)(POSTSHADOW_DUP_SLOTS - 1u);
    uint64_t slot = postshadow_export_key_hash(rec) & mask;
    for (uint32_t step = 0; step < POSTSHADOW_DUP_SLOTS; step++) {
        uint32_t stored = exported->dup_slots[slot];
        exported->dup_probes += 1u;
        if (stored == 0) {
            *out_slot = (uint32_t)(slot & 0xffffffffu);
            return false;
        }
        if (postshadow_export_same_key(&exported->records[stored - 1u], rec)) return true;
        slot = (slot + 1u) & mask;
    }
    return true;
}

static bool report_bad(postshadow_export *exported, postshadow_sink error_sink, uint64_t line_num, const char *msg) {
    if (exported->bad_lines < UINT32_MAX) exported->bad_lines += 1;
    (void)postshadow_emit_err_line(error_sink, line_num, msg);
    return false;
}

static bool parse_record_meta(const export_slice_set *parts, postshadow_export_record *rec, const char **reason) {
    if (!postshadow_channel_from_name(parts->fields[0], &rec->channel)) {
        *reason = "unknown channel name";
        return false;
    }
    if (!parse_event_id(parts->fields[1], rec, reason)) return false;
    if (!postshadow_parse_utc(parts->fields[2], &rec->published_utc)) {
        *reason = "invalid published UTC timestamp";
        return false;
    }
    return true;
}

static bool parse_record_fields(const export_slice_set *parts, postshadow_export_record *rec, const char **reason) {
    if (!parse_record_meta(parts, rec, reason)) return false;
    if (!parse_lang(parts->fields[3], rec->lang)) {
        *reason = "invalid language code";
        return false;
    }
    if (!parse_images(parts->fields[5], rec->images, &rec->image_count)) {
        *reason = "invalid image list";
        return false;
    }
    return true;
}

static bool line_has_bad_control(core_str_t line) {
    for (size_t index = 0; index < line.len; index++) {
        unsigned char byte = (unsigned char)line.ptr[index];
        if (byte == 0 || byte == (unsigned char)'\r') return true;
    }
    return false;
}

static bool check_line_shape(postshadow_export *exported, core_str_t line, uint64_t line_num,
                             postshadow_sink error_sink) {
    if (exported->count >= POSTSHADOW_MAX_RECORDS) {
        exported->overflow = true;
        return report_bad(exported, error_sink, line_num, "too many records (max 4096)");
    }
    if (line.len == 0) return report_bad(exported, error_sink, line_num, "empty line");
    if (line.len > POSTSHADOW_EXPORT_LINE_MAX) return report_bad(exported, error_sink, line_num, "line too long");
    if (line_has_bad_control(line)) return report_bad(exported, error_sink, line_num, "disallowed control byte");
    return true;
}

static bool decode_record_parts(postshadow_export *exported, const export_slice_set *parts, uint64_t line_num,
                                postshadow_sink error_sink) {
    postshadow_export_record *rec = &exported->records[exported->count];
    const char *reason = "invalid record";
    uint32_t dup_slot = 0;
    memset(rec, 0, sizeof *rec);
    rec->line_number = line_num;
    if (!parse_record_fields(parts, rec, &reason)) return report_bad(exported, error_sink, line_num, reason);
    if (!parse_text_field(parts->fields[4], exported->texts[exported->count], &rec->text_bytes)) {
        return report_bad(exported, error_sink, line_num, "invalid escaped UTF-8 text");
    }
    if (postshadow_export_dup_probe(exported, rec, &dup_slot)) {
        return report_bad(exported, error_sink, line_num, "duplicate record");
    }
    exported->dup_slots[dup_slot] = exported->count + 1u;
    return true;
}

static void record_accepted(postshadow_export *exported) {
    int64_t stamp = exported->records[exported->count].published_utc;
    if (exported->count == 0) {
        exported->min_published_utc = stamp;
        exported->max_published_utc = stamp;
    } else if (stamp < exported->min_published_utc) {
        exported->min_published_utc = stamp;
    } else if (stamp > exported->max_published_utc) {
        exported->max_published_utc = stamp;
    }
    exported->count += 1;
}

static void parse_export_line(postshadow_export *exported, core_str_t line, uint64_t line_num,
                              postshadow_sink error_sink) {
    export_slice_set parts;
    if (!check_line_shape(exported, line, line_num, error_sink)) return;
    if (!split_tsv_fields(line, &parts)) {
        (void)report_bad(exported, error_sink, line_num, "expected 6 tab-separated fields");
        return;
    }
    if (decode_record_parts(exported, &parts, line_num, error_sink)) record_accepted(exported);
}

static size_t find_lf(const unsigned char *data, size_t size, size_t start) {
    size_t pos = start;
    while (pos < size && data[pos] != (unsigned char)'\n') pos += 1;
    return pos;
}

bool postshadow_export_parse(postshadow_export *exported, const unsigned char *data, size_t size,
                             postshadow_sink error_sink) {
    size_t start = 0;
    uint64_t line_num = 1;
    if (exported == NULL || (size > 0 && data == NULL)) return false;
    postshadow_export_reset(exported);
    while (start < size) {
        size_t pos = find_lf(data, size, start);
        size_t length = pos - start;
        if (length <= POSTSHADOW_EXPORT_LINE_MAX) {
            if (length > 0) memcpy(exported->line_buf, data + start, length);
            parse_export_line(exported, (core_str_t){exported->line_buf, length}, line_num, error_sink);
        } else {
            (void)report_bad(exported, error_sink, line_num, "line too long");
        }
        line_num += 1;
        start = pos < size ? pos + 1 : size;
    }
    return exported->bad_lines == 0 && !exported->overflow;
}
