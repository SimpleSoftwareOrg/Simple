#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char DESK_ASK_CJ_DIGITS[11] = "0123456789";

typedef struct desk_ask_cj_writer {
    char *out;
    size_t cap;
    size_t used;
    uint32_t untypeable;
    uint8_t field_count;
    uint8_t overflow;
    uint8_t reserved[2];
} desk_ask_cj_writer;

static void desk_ask_cj_put_byte(desk_ask_cj_writer *writer, unsigned char byte) {
    if (writer->used < writer->cap) {
        memcpy(writer->out + writer->used, &byte, 1u);
        writer->used += 1u;
        return;
    }
    writer->overflow = 1u;
    if (writer->used < SIZE_MAX) writer->used += 1u;
}

static void desk_ask_cj_put_raw(desk_ask_cj_writer *writer, const char *bytes, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = 0u;
        memcpy(&byte, bytes + idx, 1u);
        desk_ask_cj_put_byte(writer, byte);
    }
}

static bool desk_ask_cj_is_typeable(uint32_t code_point) {
    if (code_point == (uint32_t)'\n' || code_point == (uint32_t)'\t') return true;
    return code_point >= 0x20u && code_point <= 0x7Eu;
}

static bool desk_ask_cj_cont_byte(unsigned char byte) {
    return (byte & 0xC0u) == 0x80u;
}

static uint32_t desk_ask_cj_utf8_two(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    if (left < 2u || !desk_ask_cj_cont_byte(bytes[1])) return 0u;
    *out_cp = ((uint32_t)(bytes[0] & 0x1Fu) << 6u) | (uint32_t)(bytes[1] & 0x3Fu);
    return 2u;
}

static uint32_t desk_ask_cj_utf8_three(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    uint32_t value;
    if (left < 3u || !desk_ask_cj_cont_byte(bytes[1]) || !desk_ask_cj_cont_byte(bytes[2])) return 0u;
    value = ((uint32_t)(bytes[0] & 0x0Fu) << 12u) | ((uint32_t)(bytes[1] & 0x3Fu) << 6u) |
            (uint32_t)(bytes[2] & 0x3Fu);
    if (value < 0x0800u || (value >= 0xD800u && value <= 0xDFFFu)) return 0u;
    *out_cp = value;
    return 3u;
}

static uint32_t desk_ask_cj_utf8_four(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    uint32_t value;
    if (left < 4u || !desk_ask_cj_cont_byte(bytes[1]) || !desk_ask_cj_cont_byte(bytes[2]) ||
        !desk_ask_cj_cont_byte(bytes[3])) {
        return 0u;
    }
    value = ((uint32_t)(bytes[0] & 0x07u) << 18u) | ((uint32_t)(bytes[1] & 0x3Fu) << 12u) |
            ((uint32_t)(bytes[2] & 0x3Fu) << 6u) | (uint32_t)(bytes[3] & 0x3Fu);
    if (value < 0x10000u || value > 0x10FFFFu) return 0u;
    *out_cp = value;
    return 4u;
}

static uint32_t desk_ask_cj_utf8_step(const unsigned char bytes[4], size_t left, uint32_t *out_cp) {
    unsigned char lead = bytes[0];
    if (lead < 0x80u) { *out_cp = lead; return 1u; }
    if (lead >= 0xC2u && lead <= 0xDFu) return desk_ask_cj_utf8_two(bytes, left, out_cp);
    if (lead >= 0xE0u && lead <= 0xEFu) return desk_ask_cj_utf8_three(bytes, left, out_cp);
    if (lead >= 0xF0u && lead <= 0xF4u) return desk_ask_cj_utf8_four(bytes, left, out_cp);
    return 0u;
}

static void desk_ask_cj_put_escaped(desk_ask_cj_writer *writer, unsigned char byte) {
    if (byte == '"') { desk_ask_cj_put_raw(writer, "\\\"", 2u); return; }
    if (byte == '\\') { desk_ask_cj_put_raw(writer, "\\\\", 2u); return; }
    if (byte == '\n') { desk_ask_cj_put_raw(writer, "\\n", 2u); return; }
    if (byte == '\t') { desk_ask_cj_put_raw(writer, "\\t", 2u); return; }
    desk_ask_cj_put_byte(writer, byte);
}

static size_t desk_ask_cj_advance(desk_ask_cj_writer *writer, const char *ptr, size_t left) {
    unsigned char chunk[4] = {0u, 0u, 0u, 0u};
    size_t take = left < 4u ? left : 4u;
    uint32_t code_point = 0u;
    uint32_t step;
    memcpy(chunk, ptr, take);
    step = desk_ask_cj_utf8_step(chunk, take, &code_point);
    if (step == 0u || !desk_ask_cj_is_typeable(code_point)) {
        if (writer->untypeable < UINT32_MAX) writer->untypeable += 1u;
        return step == 0u ? 1u : step;
    }
    desk_ask_cj_put_escaped(writer, chunk[0]);
    return step;
}

static void desk_ask_cj_put_text(desk_ask_cj_writer *writer, core_str_t value) {
    size_t pos = 0u;
    if (value.ptr == NULL) return;
    while (pos < value.len) {
        pos += desk_ask_cj_advance(writer, value.ptr + pos, value.len - pos);
    }
}

static void desk_ask_cj_open_field(desk_ask_cj_writer *writer, const char *name) {
    if (writer->field_count > 0u) desk_ask_cj_put_byte(writer, ',');
    desk_ask_cj_put_byte(writer, '"');
    desk_ask_cj_put_raw(writer, name, strlen(name));
    desk_ask_cj_put_raw(writer, "\":\"", 3u);
    writer->field_count += 1u;
}

static void desk_ask_cj_put_field(desk_ask_cj_writer *writer, const char *name, core_str_t value) {
    if (value.ptr == NULL || value.len == 0u) return;
    desk_ask_cj_open_field(writer, name);
    desk_ask_cj_put_text(writer, value);
    desk_ask_cj_put_byte(writer, '"');
}

static void desk_ask_cj_put_digits(char *dst, uint32_t value, size_t width) {
    for (size_t idx = width; idx > 0u; idx--) {
        dst[idx - 1u] = DESK_ASK_CJ_DIGITS[value % 10u];
        value /= 10u;
    }
}

static bool desk_ask_cj_date_valid(const post_local_date *date) {
    if (date->year < 1970u || date->year > 2199u) return false;
    if (date->month < 1u || date->month > 12u || date->day < 1u || date->day > 31u) return false;
    return date->hour <= 23u && date->minute <= 59u;
}

static void desk_ask_cj_put_time(desk_ask_cj_writer *writer, const posting_content_desk_data *facts) {
    char time_buf[11];
    size_t time_len = 5u;
    desk_ask_cj_put_digits(time_buf, facts->start_local.hour, 2u);
    time_buf[2] = ':';
    desk_ask_cj_put_digits(time_buf + 3u, facts->start_local.minute, 2u);
    if (facts->has_end_local != 0u && desk_ask_cj_date_valid(&facts->end_local)) {
        time_buf[5] = '-';
        desk_ask_cj_put_digits(time_buf + 6u, facts->end_local.hour, 2u);
        time_buf[8] = ':';
        desk_ask_cj_put_digits(time_buf + 9u, facts->end_local.minute, 2u);
        time_len = 11u;
    }
    desk_ask_cj_put_field(writer, "event_time", (core_str_t){time_buf, time_len});
}

static void desk_ask_cj_put_dates(desk_ask_cj_writer *writer, const posting_content_desk_data *facts) {
    char date_buf[10];
    if (facts->has_start_local == 0u || !desk_ask_cj_date_valid(&facts->start_local)) return;
    desk_ask_cj_put_digits(date_buf, facts->start_local.year, 4u);
    date_buf[4] = '-';
    desk_ask_cj_put_digits(date_buf + 5u, facts->start_local.month, 2u);
    date_buf[7] = '-';
    desk_ask_cj_put_digits(date_buf + 8u, facts->start_local.day, 2u);
    desk_ask_cj_put_field(writer, "event_date", (core_str_t){date_buf, 10u});
    desk_ask_cj_put_time(writer, facts);
}

static size_t desk_ask_cj_u64_digits(uint64_t value, char out[20]) {
    char temp[20];
    size_t count = 0u;
    if (value == 0u) { out[0] = '0'; return 1u; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = DESK_ASK_CJ_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    for (size_t idx = 0u; idx < count; idx++) out[idx] = temp[count - 1u - idx];
    return count;
}

static void desk_ask_cj_put_price(desk_ask_cj_writer *writer, int64_t price) {
    char digits[20];
    uint64_t cents;
    uint64_t rest;
    if (price <= 0) { desk_ask_cj_put_raw(writer, "free", 4u); return; }
    cents = (uint64_t)price;
    rest = cents % 100u;
    desk_ask_cj_put_raw(writer, digits, desk_ask_cj_u64_digits(cents / 100u, digits));
    desk_ask_cj_put_byte(writer, '.');
    digits[0] = DESK_ASK_CJ_DIGITS[rest / 10u];
    digits[1] = DESK_ASK_CJ_DIGITS[rest % 10u];
    desk_ask_cj_put_raw(writer, digits, 2u);
    desk_ask_cj_put_raw(writer, " EUR", 4u);
}

static void desk_ask_cj_put_ticket_row(desk_ask_cj_writer *writer, const calendar_ticket_row *row,
                                       uint8_t use_bg) {
    const char *label = use_bg != 0u ? row->name_bg : row->name_en;
    uint8_t raw_len = use_bg != 0u ? row->bg_len : row->en_len;
    uint8_t max_len = use_bg != 0u ? CALENDAR_TICKET_NAME_BG_MAX : CALENDAR_TICKET_NAME_EN_MAX;
    if (raw_len > 0u && raw_len <= max_len) {
        desk_ask_cj_put_text(writer, (core_str_t){label, raw_len});
    } else {
        desk_ask_cj_put_raw(writer, "ticket", 6u);
    }
    desk_ask_cj_put_raw(writer, ": ", 2u);
    desk_ask_cj_put_price(writer, row->price);
    if (row->per_couple != 0u) desk_ask_cj_put_raw(writer, " (per couple)", 13u);
}

static void desk_ask_cj_put_tickets(desk_ask_cj_writer *writer, const posting_content_desk_data *facts) {
    if (facts->tickets == NULL || facts->ticket_count == 0u || facts->ticket_count > CALENDAR_TICKETS_MAX) return;
    desk_ask_cj_open_field(writer, "ticket_note");
    for (uint8_t idx = 0u; idx < facts->ticket_count; idx++) {
        if (idx > 0u) desk_ask_cj_put_raw(writer, "\\n", 2u);
        desk_ask_cj_put_ticket_row(writer, &facts->tickets[idx], facts->use_bg);
    }
    desk_ask_cj_put_byte(writer, '"');
}

static desk_ask_content_result desk_ask_cj_finish(const desk_ask_cj_writer *writer) {
    uint32_t out_bytes = 0u;
    if (writer->untypeable > 0u) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_UNTYPEABLE,
                                         .untypeable_count = writer->untypeable,
                                         .field_count = writer->field_count};
    }
    if (writer->overflow != 0u || writer->used > DESK_ASK_TEXT_MAX ||
        !desk_ask_narrow_u32(writer->used, &out_bytes)) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_TOO_LONG,
                                         .field_count = writer->field_count};
    }
    return (desk_ask_content_result){.status = DESK_ASK_CONTENT_OK,
                                     .bytes = out_bytes,
                                     .field_count = writer->field_count};
}

desk_ask_content_result desk_ask_build_content_json(const posting_content_state *content,
                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                    char *out, size_t cap) {
    posting_content_desk_data facts;
    desk_ask_cj_writer writer = {.out = out, .cap = cap < DESK_ASK_TEXT_MAX ? cap : DESK_ASK_TEXT_MAX};
    if (content == NULL || pub_id == NULL || out == NULL || cap == 0u) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_BAD_ARG};
    }
    if (!posting_content_desk_facts(content, pub_id, &facts)) {
        return (desk_ask_content_result){.status = DESK_ASK_CONTENT_NOT_FOUND};
    }
    desk_ask_cj_put_byte(&writer, '{');
    desk_ask_cj_put_field(&writer, "title", facts.title);
    desk_ask_cj_put_field(&writer, "short_text", facts.short_text);
    desk_ask_cj_put_field(&writer, "body_text", facts.post_text);
    desk_ask_cj_put_dates(&writer, &facts);
    desk_ask_cj_put_field(&writer, "lineup", facts.lineup);
    desk_ask_cj_put_field(&writer, "dress_code", facts.dress_code);
    desk_ask_cj_put_tickets(&writer, &facts);
    desk_ask_cj_put_byte(&writer, '}');
    return desk_ask_cj_finish(&writer);
}

void desk_ask_format_untypeable(uint32_t count, char *buf, size_t cap) {
    static const char prefix[] = "bad_content: text not typeable (";
    const char *suffix = count == 1u ? " character)" : " characters)";
    char digits[20];
    size_t dlen = desk_ask_cj_u64_digits(count, digits);
    size_t plen = sizeof prefix - 1u;
    size_t slen = strlen(suffix);
    if (buf == NULL || cap == 0u || plen + dlen + slen + 1u > cap) return;
    memcpy(buf, prefix, plen);
    memcpy(buf + plen, digits, dlen);
    memcpy(buf + plen + dlen, suffix, slen);
    buf[plen + dlen + slen] = '\0';
}
