#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

enum {
    PDJ_FIRST_PRINTABLE = 0x20,
    PDJ_DELETE = 0x7F,
    PDJ_LAST_CONTROL = 0x9F,
    PDJ_EMBEDDING_FIRST = 0x202A,
    PDJ_OVERRIDE_LAST = 0x202E,
    PDJ_ISOLATE_FIRST = 0x2066,
    PDJ_ISOLATE_LAST = 0x2069,
    PDJ_FIRST_YEAR = 1970,
    PDJ_LAST_YEAR = 2199,
    PDJ_YEAR_DIGITS = 4,
    PDJ_TWO_DIGITS = 2,
    PDJ_MONTH_AT = PDJ_YEAR_DIGITS + 1,
    PDJ_DAY_AT = PDJ_MONTH_AT + PDJ_TWO_DIGITS + 1,
    PDJ_CLOCK_COLON_AT = PDJ_TWO_DIGITS,
    PDJ_MINUTE_AT = PDJ_CLOCK_COLON_AT + 1,
    PDJ_CLOCK_BYTES = PDJ_MINUTE_AT + PDJ_TWO_DIGITS,
    PDJ_CENTS_PER_EURO = 100,
    PDJ_U64_DIGITS_MAX = 20
};

static const char PDJ_DIGITS[11] = "0123456789";

typedef posting_desk_json_writer pdj_writer;

static bool pdj_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void pdj_put_byte(pdj_writer *writer, unsigned char byte) {
    if (writer->used < writer->cap) {
        memcpy(writer->out + writer->used, &byte, 1u);
        writer->used += 1u;
        return;
    }
    writer->overflow = 1u;
    if (writer->used < SIZE_MAX) writer->used += 1u;
}

static void pdj_put_raw(pdj_writer *writer, const char *bytes, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, bytes + idx, 1u);
        pdj_put_byte(writer, byte);
    }
}

static void pdj_put_words(pdj_writer *writer, const char *words) {
    pdj_put_raw(writer, words, strlen(words));
}

static bool pdj_is_control(uint32_t code_point) {
    if (code_point == (uint32_t)'\n' || code_point == (uint32_t)'\t') return false;
    return code_point < PDJ_FIRST_PRINTABLE || (code_point >= PDJ_DELETE && code_point <= PDJ_LAST_CONTROL);
}

static bool pdj_turns_text(uint32_t code_point) {
    return (code_point >= PDJ_EMBEDDING_FIRST && code_point <= PDJ_OVERRIDE_LAST) ||
           (code_point >= PDJ_ISOLATE_FIRST && code_point <= PDJ_ISOLATE_LAST);
}

static bool pdj_is_typeable(uint32_t code_point) {
    return !pdj_is_control(code_point) && !pdj_turns_text(code_point);
}

static void pdj_put_escaped(pdj_writer *writer, unsigned char byte) {
    if (byte == '"') { pdj_put_words(writer, "\\\""); return; }
    if (byte == '\\') { pdj_put_words(writer, "\\\\"); return; }
    if (byte == '\n') { pdj_put_words(writer, "\\n"); return; }
    if (byte == '\t') { pdj_put_words(writer, "\\t"); return; }
    pdj_put_byte(writer, byte);
}

static size_t pdj_advance(pdj_writer *writer, const char *ptr, size_t left) {
    unsigned char chunk[UTF8_MAX_LENGTH] = {0u};
    size_t take = left < sizeof chunk ? left : sizeof chunk;
    size_t step;
    memcpy(chunk, ptr, take);
    step = json_utf8_seq_len(chunk, take);
    if (step == 0u || !pdj_is_typeable(json_utf8_character(chunk, step))) {
        if (writer->untypeable == 0u) writer->first_field = writer->current_field;
        if (writer->untypeable < UINT32_MAX) writer->untypeable += 1u;
        return step == 0u ? 1u : step;
    }
    for (size_t index = 0u; index < step; index++) pdj_put_escaped(writer, chunk[index]);
    return step;
}

static void pdj_put_text(pdj_writer *writer, core_str_t value) {
    size_t pos = 0u;
    if (value.ptr == NULL) return;
    while (pos < value.len) {
        pos += pdj_advance(writer, value.ptr + pos, value.len - pos);
    }
}

static void pdj_open_field(pdj_writer *writer, const char *name) {
    writer->current_field = name;
    if (writer->field_count > 0u) pdj_put_byte(writer, ',');
    pdj_put_byte(writer, '"');
    pdj_put_words(writer, name);
    pdj_put_words(writer, "\":\"");
    writer->field_count += 1u;
}

static void pdj_put_field(pdj_writer *writer, const char *name, core_str_t value) {
    if (value.ptr == NULL || value.len == 0u) return;
    pdj_open_field(writer, name);
    pdj_put_text(writer, value);
    pdj_put_byte(writer, '"');
}

static void pdj_put_digits(char *dst, uint64_t value, size_t width) {
    for (size_t idx = width; idx > 0u; idx--) {
        dst[idx - 1u] = PDJ_DIGITS[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
}

static bool pdj_date_valid(const post_local_date *date) {
    int32_t day;
    if (date->year < PDJ_FIRST_YEAR || date->year > PDJ_LAST_YEAR) return false;
    if (!eutime_day_of_date((eutime_date){date->year, date->month, date->day}, &day)) return false;
    return date->hour < CORE_HOURS_PER_DAY && date->minute < CORE_MINUTES_PER_HOUR;
}

static void pdj_put_clock(char *dst, const post_local_date *date) {
    pdj_put_digits(dst, date->hour, PDJ_TWO_DIGITS);
    dst[PDJ_CLOCK_COLON_AT] = ':';
    pdj_put_digits(dst + PDJ_MINUTE_AT, date->minute, PDJ_TWO_DIGITS);
}

static void pdj_put_time(pdj_writer *writer, const posting_desk_json_fields *fields) {
    char time_buf[PDJ_CLOCK_BYTES + 1 + PDJ_CLOCK_BYTES];
    size_t time_len = PDJ_CLOCK_BYTES;
    pdj_put_clock(time_buf, &fields->start_local);
    if (fields->has_end_local != 0u && pdj_date_valid(&fields->end_local)) {
        time_buf[PDJ_CLOCK_BYTES] = '-';
        pdj_put_clock(time_buf + PDJ_CLOCK_BYTES + 1, &fields->end_local);
        time_len = sizeof time_buf;
    }
    pdj_put_field(writer, "event_time", (core_str_t){time_buf, time_len});
}

static void pdj_put_dates(pdj_writer *writer, const posting_desk_json_fields *fields) {
    char date_buf[PDJ_DAY_AT + PDJ_TWO_DIGITS];
    if (fields->has_start_local == 0u || !pdj_date_valid(&fields->start_local)) return;
    pdj_put_digits(date_buf, fields->start_local.year, PDJ_YEAR_DIGITS);
    date_buf[PDJ_YEAR_DIGITS] = '-';
    pdj_put_digits(date_buf + PDJ_MONTH_AT, fields->start_local.month, PDJ_TWO_DIGITS);
    date_buf[PDJ_MONTH_AT + PDJ_TWO_DIGITS] = '-';
    pdj_put_digits(date_buf + PDJ_DAY_AT, fields->start_local.day, PDJ_TWO_DIGITS);
    pdj_put_field(writer, "event_date", (core_str_t){date_buf, sizeof date_buf});
    pdj_put_time(writer, fields);
}

static size_t pdj_u64_digits(uint64_t value, char out[PDJ_U64_DIGITS_MAX]) {
    char temp[PDJ_U64_DIGITS_MAX];
    size_t count = 0u;
    if (value == 0u) { out[0] = '0'; return 1u; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = PDJ_DIGITS[value % CORE_DECIMAL_BASE];
        count += 1u;
        value /= CORE_DECIMAL_BASE;
    }
    for (size_t idx = 0u; idx < count; idx++) out[idx] = temp[count - 1u - idx];
    return count;
}

static void pdj_put_price(pdj_writer *writer, int64_t price) {
    char digits[PDJ_U64_DIGITS_MAX];
    uint64_t cents;
    if (price <= 0) { pdj_put_words(writer, "free"); return; }
    cents = (uint64_t)price;
    pdj_put_raw(writer, digits, pdj_u64_digits(cents / PDJ_CENTS_PER_EURO, digits));
    pdj_put_byte(writer, '.');
    pdj_put_digits(digits, cents % PDJ_CENTS_PER_EURO, PDJ_TWO_DIGITS);
    pdj_put_raw(writer, digits, PDJ_TWO_DIGITS);
    pdj_put_words(writer, " EUR");
}

static void pdj_put_ticket_row(pdj_writer *writer, const posting_desk_json_ticket *row) {
    if (row->name.ptr != NULL && row->name.len > 0u) {
        pdj_put_text(writer, row->name);
    } else {
        pdj_put_words(writer, "ticket");
    }
    pdj_put_words(writer, ": ");
    pdj_put_price(writer, row->price);
    if (row->per_couple != 0u) pdj_put_words(writer, " (per couple)");
}

static void pdj_put_tickets(pdj_writer *writer, const posting_desk_json_fields *fields) {
    if (fields->tickets == NULL || fields->ticket_count == 0u ||
        fields->ticket_count > POSTING_DESK_JSON_TICKETS_MAX) {
        return;
    }
    posting_desk_json_open_tickets(writer);
    for (uint8_t idx = 0u; idx < fields->ticket_count; idx++) {
        posting_desk_json_put_ticket(writer, idx, &fields->tickets[idx]);
    }
    posting_desk_json_close_tickets(writer);
}

void posting_desk_json_begin(posting_desk_json_writer *writer, char *out, size_t cap) {
    *writer = (posting_desk_json_writer){.out = out,
                                         .cap = cap < POSTING_DESK_JSON_TEXT_MAX ? cap : POSTING_DESK_JSON_TEXT_MAX};
    pdj_put_byte(writer, '{');
}

void posting_desk_json_put_core(posting_desk_json_writer *writer, const posting_desk_json_fields *fields) {
    pdj_put_field(writer, "title", fields->title);
    pdj_put_field(writer, "short_text", fields->short_text);
    pdj_put_field(writer, "body_text", fields->body_text);
    pdj_put_dates(writer, fields);
    pdj_put_field(writer, "lineup", fields->lineup);
    pdj_put_field(writer, "dress_code", fields->dress_code);
}

void posting_desk_json_open_tickets(posting_desk_json_writer *writer) {
    pdj_open_field(writer, "ticket_note");
}

void posting_desk_json_put_ticket(posting_desk_json_writer *writer, uint8_t index,
                                  const posting_desk_json_ticket *row) {
    if (index > 0u) pdj_put_words(writer, "\\n");
    pdj_put_ticket_row(writer, row);
}

void posting_desk_json_close_tickets(posting_desk_json_writer *writer) {
    pdj_put_byte(writer, '"');
}

static posting_desk_json_result pdj_finish(const pdj_writer *writer) {
    uint32_t out_bytes = 0u;
    if (writer->untypeable > 0u) {
        return (posting_desk_json_result){.first_field = writer->first_field,
                                          .untypeable_count = writer->untypeable,
                                          .status = POSTING_DESK_JSON_UNTYPEABLE,
                                          .field_count = writer->field_count};
    }
    if (writer->overflow != 0u || writer->used > POSTING_DESK_JSON_TEXT_MAX ||
        !pdj_narrow_u32(writer->used, &out_bytes)) {
        return (posting_desk_json_result){.status = POSTING_DESK_JSON_TOO_LONG,
                                          .field_count = writer->field_count};
    }
    return (posting_desk_json_result){.bytes = out_bytes,
                                      .status = POSTING_DESK_JSON_OK,
                                      .field_count = writer->field_count};
}

posting_desk_json_result posting_desk_json_finish(posting_desk_json_writer *writer) {
    pdj_put_byte(writer, '}');
    return pdj_finish(writer);
}

posting_desk_json_result posting_desk_json_build(const posting_desk_json_fields *fields, char *out, size_t cap) {
    posting_desk_json_writer writer;
    if (fields == NULL || out == NULL || cap == 0u) {
        return (posting_desk_json_result){.status = POSTING_DESK_JSON_BAD_ARG};
    }
    posting_desk_json_begin(&writer, out, cap);
    posting_desk_json_put_core(&writer, fields);
    pdj_put_tickets(&writer, fields);
    return posting_desk_json_finish(&writer);
}

typedef struct pdj_buf {
    char *data;
    size_t cap;
    size_t used;
    uint8_t overflow;
    uint8_t reserved[7];
} pdj_buf;

static void pdj_buf_append(pdj_buf *buf, const char *text, size_t len) {
    if (buf->overflow != 0u || buf->used >= buf->cap || len >= buf->cap - buf->used) {
        buf->overflow = 1u;
        return;
    }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

static void pdj_buf_append_words(pdj_buf *buf, const char *words) {
    pdj_buf_append(buf, words, strlen(words));
}

static size_t pdj_buf_finish(pdj_buf *buf) {
    if (buf->overflow != 0u || buf->used >= buf->cap) {
        buf->data[0] = '\0';
        return 0u;
    }
    buf->data[buf->used] = '\0';
    return buf->used;
}

static size_t pdj_copy_counted(const char *prefix, uint32_t count, const char *suffix, pdj_buf *buf) {
    char digits[PDJ_U64_DIGITS_MAX];
    size_t dlen = pdj_u64_digits(count, digits);
    pdj_buf_append_words(buf, prefix);
    pdj_buf_append(buf, digits, dlen);
    pdj_buf_append_words(buf, suffix);
    return pdj_buf_finish(buf);
}

size_t posting_desk_json_format_untypeable(uint32_t count, char *buf, size_t cap) {
    pdj_buf out = {.data = buf, .cap = cap};
    const char *suffix = count == 1u ? " character)" : " characters)";
    if (buf == NULL || cap == 0u) return 0u;
    return pdj_copy_counted("bad_content: text not typeable (", count, suffix, &out);
}

static size_t pdj_format_note_untypeable(const posting_desk_json_result *result, pdj_buf *buf) {
    const char *field = result->first_field != NULL ? result->first_field : "unknown";
    const char *mid = result->untypeable_count == 1u ? " character, first field " : " characters, first field ";
    char digits[PDJ_U64_DIGITS_MAX];
    size_t dlen = pdj_u64_digits(result->untypeable_count, digits);
    pdj_buf_append_words(buf, "desk cannot type post (");
    pdj_buf_append(buf, digits, dlen);
    pdj_buf_append_words(buf, mid);
    pdj_buf_append_words(buf, field);
    pdj_buf_append_words(buf, ")");
    return pdj_buf_finish(buf);
}

size_t posting_desk_json_format_wait_note(const posting_desk_json_result *result, uint8_t image_count,
                                          char *buf, size_t cap) {
    static const char too_long[] = "desk field object exceeds 8192 bytes";
    pdj_buf out = {.data = buf, .cap = cap};
    if (buf == NULL || cap == 0u) return 0u;
    if (image_count > 0u) {
        const char *suffix = image_count == 1u ? " image)" : " images)";
        return pdj_copy_counted("desk cannot take images (", image_count, suffix, &out);
    }
    if (result == NULL) { buf[0] = '\0'; return 0u; }
    if (result->status == POSTING_DESK_JSON_UNTYPEABLE) return pdj_format_note_untypeable(result, &out);
    if (result->status == POSTING_DESK_JSON_TOO_LONG) {
        pdj_buf_append(&out, too_long, sizeof too_long - 1u);
        return pdj_buf_finish(&out);
    }
    buf[0] = '\0';
    return 0u;
}
