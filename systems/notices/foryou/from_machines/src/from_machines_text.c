#include "systems/notices/foryou/from_machines/src/from_machines_internal.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum { DECIMAL_ROOM = 24 };
enum { TITLE_LENGTH, WORDS_LENGTH, CHOICES_LENGTH, LENGTHS };

static uint32_t size_to_u32(size_t value) {
    uint32_t out = 0;
    memcpy(&out, &value, sizeof out);
    return out;
}

static bool size_to_u16(size_t value, size_t limit, uint16_t *out) {
    if (value > limit || value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

void fm_writer_init(fm_writer *writer, uint8_t *bytes, size_t capacity) {
    writer->bytes = bytes;
    writer->capacity = capacity;
    writer->length = 0;
    writer->title_len = 0;
    writer->overflow = false;
}

void fm_writer_byte(fm_writer *writer, uint8_t byte) {
    if (writer->overflow || writer->length >= writer->capacity) {
        writer->overflow = true;
        return;
    }
    writer->bytes[writer->length] = byte;
    writer->length++;
}

void fm_writer_bytes(fm_writer *writer, const void *data, size_t length) {
    if (length == 0) return;
    if (writer->overflow || data == NULL || length > writer->capacity - writer->length) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes + writer->length, data, length);
    writer->length += length;
}

void fm_writer_text(fm_writer *writer, const char *text) {
    if (text == NULL) return;
    fm_writer_bytes(writer, text, strlen(text));
}

void fm_writer_u64(fm_writer *writer, uint64_t value) {
    static const char digits_map[] = "0123456789";
    char digits[DECIMAL_ROOM];
    size_t pos = sizeof digits;
    if (value == 0) {
        fm_writer_byte(writer, '0');
        return;
    }
    while (value > 0) {
        pos--;
        digits[pos] = digits_map[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
    fm_writer_bytes(writer, digits + pos, sizeof digits - pos);
}

void fm_writer_clean(fm_writer *writer, const char *raw, size_t raw_len) {
    const uint8_t *bytes = (const uint8_t *)raw;
    size_t offset = 0;
    while (offset < raw_len) {
        size_t width = json_utf8_seq_len(bytes + offset, raw_len - offset);
        size_t step = width == 0 ? 1 : width;
        if (width == 0 || json_utf8_hidden(bytes + offset, width)) {
            fm_writer_byte(writer, '?');
        } else if (core_ascii_control(bytes[offset])) {
            fm_writer_byte(writer, ' ');
        } else {
            fm_writer_bytes(writer, bytes + offset, width);
        }
        offset += step;
    }
}

static bool meta_source_ok(const from_machines_meta *meta) {
    if (meta->source == 0 || meta->source > (uint64_t)INT64_MAX) return false;
    return meta->source_system >= 1 && meta->source_system <= NOTICE_SYSTEM_MOST;
}

from_machines_result fm_check_call(const from_machines_meta *meta, const void *fact, from_machines_out *out) {
    if (out == NULL) return FROM_MACHINES_REFUSED_ARG;
    out->length = 0;
    if (out->bytes == NULL && out->capacity > 0) return FROM_MACHINES_REFUSED_ARG;
    if (meta == NULL || fact == NULL) return FROM_MACHINES_REFUSED_ARG;
    if (!meta_source_ok(meta)) return FROM_MACHINES_REFUSED_SOURCE;
    if (!meta->holds_up_known && meta->holds_up != 0) return FROM_MACHINES_REFUSED_FIELD;
    return meta->since_us < 0 ? FROM_MACHINES_REFUSED_FIELD : FROM_MACHINES_NONE;
}

from_machines_result fm_start_titled(from_machines_out *out, const fm_parts *parts, fm_writer *writer) {
    if (out->capacity < sizeof(notice_raise)) return FROM_MACHINES_REFUSED_ROOM;
    fm_writer_init(writer, out->bytes + sizeof(notice_raise), out->capacity - sizeof(notice_raise));
    fm_writer_text(writer, parts->title_head);
    if (parts->has_title_first) fm_writer_u64(writer, parts->title_first);
    if (parts->title_mid != NULL) fm_writer_text(writer, parts->title_mid);
    if (parts->has_title_second) fm_writer_u64(writer, parts->title_second);
    if (writer->overflow || !size_to_u16(writer->length, NOTICE_TITLE_MOST, &writer->title_len)) {
        return FROM_MACHINES_REFUSED_ROOM;
    }
    return FROM_MACHINES_NONE;
}

static bool write_choices(fm_writer *writer, uint16_t kind, uint8_t *count, uint16_t *bytes) {
    const notice_kind_row *row = notice_kinds_by_number(kind);
    size_t start = writer->length;
    if (row == NULL) return false;
    *count = row->answers.count;
    for (uint8_t index = 0; index < row->answers.count; index++) {
        fm_writer_text(writer, row->answers.words[index]);
        fm_writer_byte(writer, '\n');
    }
    return !writer->overflow && size_to_u16(writer->length - start, NOTICE_CHOICES_BYTES_MOST, bytes);
}

static void fill_raise(notice_raise *raise, const from_machines_meta *meta, const fm_header *header, const uint16_t lengths[LENGTHS]) {
    const notice_kind_row *row = notice_kinds_by_number(header->kind);
    memset(raise, 0, sizeof *raise);
    memcpy(raise->subject, header->subject, NOTICE_SUBJECT_BYTES);
    raise->source = meta->source;
    raise->opens_number = header->opens_number;
    raise->person = meta->person;
    raise->place = meta->place;
    raise->holds_up = meta->holds_up_known ? meta->holds_up : 0;
    raise->project = header->project;
    raise->kind = header->kind;
    raise->title_bytes = lengths[TITLE_LENGTH];
    raise->words_bytes = lengths[WORDS_LENGTH];
    raise->choices_bytes = lengths[CHOICES_LENGTH];
    raise->source_system = meta->source_system;
    raise->opens = header->opens;
    raise->facts = meta->holds_up_known ? 0 : NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    if (row != NULL && row->has_end) raise->facts |= NOTICE_FACT_UNTIL_NOT_KNOWN;
}

from_machines_result fm_finish_raise(const from_machines_meta *meta, const fm_header *header, fm_writer *writer, from_machines_out *out) {
    notice_raise raise;
    notice_texts texts;
    uint16_t lengths[LENGTHS] = {[TITLE_LENGTH] = writer->title_len};
    uint8_t choice_count = 0;
    if (writer->overflow || !size_to_u16(writer->length - writer->title_len, NOTICE_WORDS_MOST, &lengths[WORDS_LENGTH])) {
        return FROM_MACHINES_REFUSED_ROOM;
    }
    if (!write_choices(writer, header->kind, &choice_count, &lengths[CHOICES_LENGTH])) return FROM_MACHINES_REFUSED_ROOM;
    fill_raise(&raise, meta, header, lengths);
    raise.choices = choice_count;
    ev_bytes tail = {.bytes = out->bytes + sizeof(notice_raise), .len = size_to_u32(writer->length)};
    if (!notice_raise_holds(&raise) || !notice_texts_read(&raise, tail, &texts)) return FROM_MACHINES_REFUSED_FIELD;
    memcpy(out->bytes, &raise, sizeof raise);
    out->length = sizeof(notice_raise) + writer->length;
    return FROM_MACHINES_RAISE;
}

from_machines_result fm_emit_over(const from_machines_meta *meta, uint16_t kind, const uint8_t subject[NOTICE_SUBJECT_BYTES],
                                  from_machines_out *out) {
    notice_over over;
    if (out->capacity < sizeof over) return FROM_MACHINES_REFUSED_ROOM;
    memset(&over, 0, sizeof over);
    memcpy(over.subject, subject, NOTICE_SUBJECT_BYTES);
    over.source = meta->source;
    over.person = meta->person;
    over.kind = kind;
    over.source_system = meta->source_system;
    over.how = NOTICE_HOW_OVER;
    memcpy(out->bytes, &over, sizeof over);
    out->length = sizeof over;
    return FROM_MACHINES_OVER;
}
