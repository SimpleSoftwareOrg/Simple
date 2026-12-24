#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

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

static bool pdj_is_control(uint32_t code_point) {
    if (code_point == (uint32_t)'\n' || code_point == (uint32_t)'\t') return false;
    return code_point < 0x20u || (code_point >= 0x7Fu && code_point <= 0x9Fu);
}

static bool pdj_turns_text(uint32_t code_point) {
    return (code_point >= 0x202Au && code_point <= 0x202Eu) || (code_point >= 0x2066u && code_point <= 0x2069u);
}

static bool pdj_is_typeable(uint32_t code_point) {
    return !pdj_is_control(code_point) && !pdj_turns_text(code_point);
}

static bool pdj_cont_byte(unsigned char byte) {
    return (byte & 0xC0u) == 0x80u;
}

static uint32_t pdj_utf8_two(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    if (left < 2u || !pdj_cont_byte(bytes[1])) return 0u;
    *out_cp = ((uint32_t)(bytes[0] & 0x1Fu) << 6u) | (uint32_t)(bytes[1] & 0x3Fu);
    return 2u;
}

static uint32_t pdj_utf8_three(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    uint32_t value;
    if (left < 3u || !pdj_cont_byte(bytes[1]) || !pdj_cont_byte(bytes[2])) return 0u;
    value = ((uint32_t)(bytes[0] & 0x0Fu) << 12u) | ((uint32_t)(bytes[1] & 0x3Fu) << 6u) |
            (uint32_t)(bytes[2] & 0x3Fu);
    if (value < 0x0800u || (value >= 0xD800u && value <= 0xDFFFu)) return 0u;
    *out_cp = value;
    return 3u;
}

static uint32_t pdj_utf8_four(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    uint32_t value;
    if (left < 4u || !pdj_cont_byte(bytes[1]) || !pdj_cont_byte(bytes[2]) || !pdj_cont_byte(bytes[3])) {
        return 0u;
    }
    value = ((uint32_t)(bytes[0] & 0x07u) << 18u) | ((uint32_t)(bytes[1] & 0x3Fu) << 12u) |
            ((uint32_t)(bytes[2] & 0x3Fu) << 6u) | (uint32_t)(bytes[3] & 0x3Fu);
    if (value < 0x10000u || value > 0x10FFFFu) return 0u;
    *out_cp = value;
    return 4u;
}

static uint32_t pdj_utf8_step(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    unsigned char lead = bytes[0];
    if (lead < 0x80u) { *out_cp = lead; return 1u; }
    if (lead >= 0xC2u && lead <= 0xDFu) return pdj_utf8_two(bytes, left, out_cp);
    if (lead >= 0xE0u && lead <= 0xEFu) return pdj_utf8_three(bytes, left, out_cp);
    if (lead >= 0xF0u && lead <= 0xF4u) return pdj_utf8_four(bytes, left, out_cp);
    return 0u;
}

static void pdj_put_escaped(pdj_writer *writer, unsigned char byte) {
    if (byte == '"') { pdj_put_raw(writer, "\\\"", 2u); return; }
    if (byte == '\\') { pdj_put_raw(writer, "\\\\", 2u); return; }
    if (byte == '\n') { pdj_put_raw(writer, "\\n", 2u); return; }
    if (byte == '\t') { pdj_put_raw(writer, "\\t", 2u); return; }
    pdj_put_byte(writer, byte);
}

static size_t pdj_advance(pdj_writer *writer, const char *ptr, size_t left) {
    unsigned char chunk[4] = {0u, 0u, 0u, 0u};
    size_t take = left < 4u ? left : 4u;
    uint32_t code_point = 0u;
    uint32_t step;
    memcpy(chunk, ptr, take);
    step = pdj_utf8_step(chunk, take, &code_point);
    if (step == 0u || !pdj_is_typeable(code_point)) {
        if (writer->untypeable == 0u) writer->first_field = writer->current_field;
        if (writer->untypeable < UINT32_MAX) writer->untypeable += 1u;
        return step == 0u ? 1u : step;
    }
    for (uint32_t index = 0u; index < step; index++) pdj_put_escaped(writer, chunk[index]);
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
    pdj_put_raw(writer, name, strlen(name));
    pdj_put_raw(writer, "\":\"", 3u);
    writer->field_count += 1u;
}

static void pdj_put_field(pdj_writer *writer, const char *name, core_str_t value) {
    if (value.ptr == NULL || value.len == 0u) return;
    pdj_open_field(writer, name);
    pdj_put_text(writer, value);
    pdj_put_byte(writer, '"');
}

static void pdj_put_digits(char *dst, uint32_t value, size_t width) {
    for (size_t idx = width; idx > 0u; idx--) {
        dst[idx - 1u] = PDJ_DIGITS[value % 10u];
        value /= 10u;
    }
}

static bool pdj_is_leap_year(uint16_t year) {
    if (year % 400u == 0u) return true;
    if (year % 100u == 0u) return false;
    return year % 4u == 0u;
}

static uint8_t pdj_month_length(uint16_t year, uint8_t month) {
    static const uint8_t lengths[12] = {
        31u, 28u, 31u, 30u, 31u, 30u, 31u, 31u, 30u, 31u, 30u, 31u
    };
    if (month != 2u) return lengths[month - 1u];
    return pdj_is_leap_year(year) ? 29u : 28u;
}

static bool pdj_date_valid(const post_local_date *date) {
    if (date->year < 1970u || date->year > 2199u) return false;
    if (date->month < 1u || date->month > 12u) return false;
    if (date->day < 1u || date->day > pdj_month_length(date->year, date->month)) return false;
    return date->hour <= 23u && date->minute <= 59u;
}

static void pdj_put_time(pdj_writer *writer, const posting_desk_json_fields *fields) {
    char time_buf[11];
    size_t time_len = 5u;
    pdj_put_digits(time_buf, fields->start_local.hour, 2u);
    time_buf[2] = ':';
    pdj_put_digits(time_buf + 3u, fields->start_local.minute, 2u);
    if (fields->has_end_local != 0u && pdj_date_valid(&fields->end_local)) {
        time_buf[5] = '-';
        pdj_put_digits(time_buf + 6u, fields->end_local.hour, 2u);
        time_buf[8] = ':';
        pdj_put_digits(time_buf + 9u, fields->end_local.minute, 2u);
        time_len = 11u;
    }
    pdj_put_field(writer, "event_time", (core_str_t){time_buf, time_len});
}

static void pdj_put_dates(pdj_writer *writer, const posting_desk_json_fields *fields) {
    char date_buf[10];
    if (fields->has_start_local == 0u || !pdj_date_valid(&fields->start_local)) return;
    pdj_put_digits(date_buf, fields->start_local.year, 4u);
    date_buf[4] = '-';
    pdj_put_digits(date_buf + 5u, fields->start_local.month, 2u);
    date_buf[7] = '-';
    pdj_put_digits(date_buf + 8u, fields->start_local.day, 2u);
    pdj_put_field(writer, "event_date", (core_str_t){date_buf, 10u});
    pdj_put_time(writer, fields);
}

static size_t pdj_u64_digits(uint64_t value, char out[20]) {
    char temp[20];
    size_t count = 0u;
    if (value == 0u) { out[0] = '0'; return 1u; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = PDJ_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    for (size_t idx = 0u; idx < count; idx++) out[idx] = temp[count - 1u - idx];
    return count;
}

static void pdj_put_price(pdj_writer *writer, int64_t price) {
    char digits[20];
    uint64_t cents;
    uint64_t rest;
    if (price <= 0) { pdj_put_raw(writer, "free", 4u); return; }
    cents = (uint64_t)price;
    rest = cents % 100u;
    pdj_put_raw(writer, digits, pdj_u64_digits(cents / 100u, digits));
    pdj_put_byte(writer, '.');
    digits[0] = PDJ_DIGITS[rest / 10u];
    digits[1] = PDJ_DIGITS[rest % 10u];
    pdj_put_raw(writer, digits, 2u);
    pdj_put_raw(writer, " EUR", 4u);
}

static void pdj_put_ticket_row(pdj_writer *writer, const posting_desk_json_ticket *row) {
    if (row->name.ptr != NULL && row->name.len > 0u) {
        pdj_put_text(writer, row->name);
    } else {
        pdj_put_raw(writer, "ticket", 6u);
    }
    pdj_put_raw(writer, ": ", 2u);
    pdj_put_price(writer, row->price);
    if (row->per_couple != 0u) pdj_put_raw(writer, " (per couple)", 13u);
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
    if (index > 0u) pdj_put_raw(writer, "\\n", 2u);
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

static size_t pdj_buf_finish(pdj_buf *buf) {
    if (buf->overflow != 0u || buf->used >= buf->cap) {
        buf->data[0] = '\0';
        return 0u;
    }
    buf->data[buf->used] = '\0';
    return buf->used;
}

static size_t pdj_copy_counted(const char *prefix, uint32_t count, const char *suffix, pdj_buf *buf) {
    char digits[20];
    size_t dlen = pdj_u64_digits(count, digits);
    pdj_buf_append(buf, prefix, strlen(prefix));
    pdj_buf_append(buf, digits, dlen);
    pdj_buf_append(buf, suffix, strlen(suffix));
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
    char digits[20];
    size_t dlen = pdj_u64_digits(result->untypeable_count, digits);
    pdj_buf_append(buf, "desk cannot type post (", 23u);
    pdj_buf_append(buf, digits, dlen);
    pdj_buf_append(buf, mid, strlen(mid));
    pdj_buf_append(buf, field, strlen(field));
    pdj_buf_append(buf, ")", 1u);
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
