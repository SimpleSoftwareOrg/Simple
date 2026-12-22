#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_fuzz_out[8192];
static char posting_desk_json_audit_fuzz_note[256];
static char posting_desk_json_audit_fuzz_long[8200];
static posting_desk_json_ticket posting_desk_json_audit_fuzz_tickets[17];

static uint8_t posting_desk_json_audit_fuzz_byte(const uint8_t *data, size_t size, size_t idx) {
    return idx < size ? data[idx] : 0u;
}

static size_t posting_desk_json_audit_fuzz_slice(const uint8_t *data, size_t size, size_t *cursor,
                                                 core_str_t *out) {
    uint8_t raw_len = posting_desk_json_audit_fuzz_byte(data, size, *cursor);
    size_t take;
    *cursor += 1u;
    if (*cursor >= size) {
        *out = (core_str_t){NULL, 0u};
        return 0u;
    }
    take = size - *cursor;
    if (take > raw_len) take = raw_len;
    *out = (core_str_t){(const char *)(data + *cursor), take};
    *cursor += take;
    return take;
}

static post_local_date posting_desk_json_audit_fuzz_date(const uint8_t *data, size_t size, size_t offset) {
    static const uint16_t years[6] = {1969u, 1970u, 2027u, 2028u, 2199u, 2200u};
    static const uint8_t months[6] = {0u, 1u, 2u, 4u, 12u, 13u};
    static const uint8_t days[6] = {0u, 1u, 16u, 29u, 30u, 31u};
    static const uint8_t hours[4] = {0u, 3u, 23u, 24u};
    static const uint8_t minutes[4] = {0u, 30u, 59u, 60u};
    post_local_date date;
    date.year = years[posting_desk_json_audit_fuzz_byte(data, size, offset) % 6u];
    date.month = months[posting_desk_json_audit_fuzz_byte(data, size, offset + 1u) % 6u];
    date.day = days[posting_desk_json_audit_fuzz_byte(data, size, offset + 2u) % 6u];
    date.hour = hours[posting_desk_json_audit_fuzz_byte(data, size, offset + 3u) % 4u];
    date.minute = minutes[posting_desk_json_audit_fuzz_byte(data, size, offset + 4u) % 4u];
    date.weekday = 0u;
    date.reserved = 0u;
    return date;
}

static void posting_desk_json_audit_fuzz_fill(const uint8_t *data, size_t size,
                                               posting_desk_json_fields *fields) {
    uint8_t flags = posting_desk_json_audit_fuzz_byte(data, size, 0u);
    uint8_t count = (uint8_t)((flags >> 1u) & 31u);
    size_t cursor = 11u;
    (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor, &fields->title);
    (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor, &fields->short_text);
    (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor, &fields->body_text);
    (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor, &fields->lineup);
    (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor, &fields->dress_code);
    fields->tickets = posting_desk_json_audit_fuzz_tickets;
    fields->ticket_count = count;
    fields->has_start_local = (flags & 0x40u) != 0u ? 1u : 0u;
    fields->has_end_local = (flags & 0x80u) != 0u ? 1u : 0u;
    fields->start_local = posting_desk_json_audit_fuzz_date(data, size, 1u);
    fields->end_local = posting_desk_json_audit_fuzz_date(data, size, 6u);
    for (size_t idx = 0u; idx < count && idx < 17u; idx++) {
        uint8_t price_byte;
        (void)posting_desk_json_audit_fuzz_slice(data, size, &cursor,
                                                 &posting_desk_json_audit_fuzz_tickets[idx].name);
        price_byte = posting_desk_json_audit_fuzz_byte(data, size, cursor);
        cursor += 1u;
        posting_desk_json_audit_fuzz_tickets[idx].price = (int64_t)price_byte * 101 - 12800;
        posting_desk_json_audit_fuzz_tickets[idx].per_couple = (flags & 1u) != 0u ? 1u : 0u;
    }
}

static void posting_desk_json_audit_fuzz_amplify(const uint8_t *data, size_t size,
                                                  posting_desk_json_fields *fields) {
    uint8_t amplifier = posting_desk_json_audit_fuzz_byte(data, size, 18u);
    size_t long_len;
    if (amplifier == 0u || (amplifier & 0x0Fu) != 0u) return;
    long_len = 8178u + (size_t)(amplifier >> 4u);
    memset(posting_desk_json_audit_fuzz_long, 'a', long_len);
    fields->lineup = (core_str_t){posting_desk_json_audit_fuzz_long, long_len};
}

static uint8_t posting_desk_json_audit_fuzz_check_build_status(const posting_desk_json_result *res) {
    if (res->status > 3u) return 1u;
    if (res->status == 0u && res->bytes > 8192u) return 1u;
    if (res->status == 2u && res->first_field == NULL) return 1u;
    if (res->status == 2u && res->untypeable_count == 0u) return 1u;
    if (res->status == 3u && res->bytes != 0u) return 1u;
    return 0u;
}

static uint8_t posting_desk_json_audit_fuzz_check_bad_args(const posting_desk_json_fields *fields) {
    posting_desk_json_result res;
    res = posting_desk_json_build(NULL, posting_desk_json_audit_fuzz_out, sizeof posting_desk_json_audit_fuzz_out);
    if (res.status != 1u || res.bytes != 0u || res.first_field != NULL) return 1u;
    res = posting_desk_json_build(fields, NULL, sizeof posting_desk_json_audit_fuzz_out);
    if (res.status != 1u || res.bytes != 0u) return 1u;
    res = posting_desk_json_build(fields, posting_desk_json_audit_fuzz_out, 0u);
    if (res.status != 1u || res.bytes != 0u) return 1u;
    return 0u;
}

static uint8_t posting_desk_json_audit_fuzz_check_untypeable(const uint8_t *data, size_t size) {
    uint32_t count = (uint32_t)posting_desk_json_audit_fuzz_byte(data, size, 12u) |
                     ((uint32_t)posting_desk_json_audit_fuzz_byte(data, size, 13u) << 8u) |
                     ((uint32_t)posting_desk_json_audit_fuzz_byte(data, size, 14u) << 16u) |
                     ((uint32_t)posting_desk_json_audit_fuzz_byte(data, size, 15u) << 24u);
    size_t cap = (size_t)posting_desk_json_audit_fuzz_byte(data, size, 16u) % 64u;
    size_t len;
    len = posting_desk_json_format_untypeable(count, NULL, 128u);
    if (len != 0u) return 1u;
    len = posting_desk_json_format_untypeable(count, posting_desk_json_audit_fuzz_note, 0u);
    if (len != 0u) return 1u;
    len = posting_desk_json_format_untypeable(count, posting_desk_json_audit_fuzz_note, cap);
    if (len >= cap && len != 0u) return 1u;
    if (len != 0u && posting_desk_json_audit_fuzz_note[len] != '\0') return 1u;
    return 0u;
}

static uint8_t posting_desk_json_audit_fuzz_check_wait_note_zero(const posting_desk_json_result *res) {
    size_t len;
    len = posting_desk_json_format_wait_note(res, 0u, NULL, 128u);
    if (len != 0u) return 1u;
    len = posting_desk_json_format_wait_note(res, 0u, posting_desk_json_audit_fuzz_note, 0u);
    if (len != 0u) return 1u;
    len = posting_desk_json_format_wait_note(NULL, 0u, posting_desk_json_audit_fuzz_note,
                                             sizeof posting_desk_json_audit_fuzz_note);
    if (len != 0u || posting_desk_json_audit_fuzz_note[0] != '\0') return 1u;
    len = posting_desk_json_format_wait_note(NULL, 1u, NULL, 128u);
    if (len != 0u) return 1u;
    return 0u;
}

static uint8_t posting_desk_json_audit_fuzz_check_wait_note_messages(const uint8_t *data, size_t size,
                                                                      const posting_desk_json_result *normal,
                                                                      const posting_desk_json_result *bad) {
    uint8_t images = posting_desk_json_audit_fuzz_byte(data, size, 16u);
    size_t cap = (size_t)posting_desk_json_audit_fuzz_byte(data, size, 17u) % 64u;
    size_t len;
    len = posting_desk_json_format_wait_note(normal, 0u, posting_desk_json_audit_fuzz_note, cap);
    if (len >= cap && len != 0u) return 1u;
    if (len != 0u && posting_desk_json_audit_fuzz_note[len] != '\0') return 1u;
    len = posting_desk_json_format_wait_note(bad, 0u, posting_desk_json_audit_fuzz_note,
                                             sizeof posting_desk_json_audit_fuzz_note);
    if (len != 0u) return 1u;
    len = posting_desk_json_format_wait_note(normal, 1u, posting_desk_json_audit_fuzz_note,
                                             sizeof posting_desk_json_audit_fuzz_note);
    if (len != 33u) return 1u;
    len = posting_desk_json_format_wait_note(normal, (uint8_t)(images | 1u),
                                             posting_desk_json_audit_fuzz_note,
                                             sizeof posting_desk_json_audit_fuzz_note);
    if (len == 0u || len >= sizeof posting_desk_json_audit_fuzz_note) return 1u;
    return 0u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    posting_desk_json_fields fields = {0};
    posting_desk_json_result normal;
    posting_desk_json_result bad;
    posting_desk_json_audit_fuzz_fill(data, size, &fields);
    posting_desk_json_audit_fuzz_amplify(data, size, &fields);
    normal = posting_desk_json_build(&fields, posting_desk_json_audit_fuzz_out,
                                     sizeof posting_desk_json_audit_fuzz_out);
    if (posting_desk_json_audit_fuzz_check_build_status(&normal) != 0u) return 1;
    if (posting_desk_json_audit_fuzz_check_bad_args(&fields) != 0u) return 1;
    bad = posting_desk_json_build(NULL, posting_desk_json_audit_fuzz_out, sizeof posting_desk_json_audit_fuzz_out);
    if (posting_desk_json_audit_fuzz_check_untypeable(data, size) != 0u) return 1;
    if (posting_desk_json_audit_fuzz_check_wait_note_zero(&normal) != 0u) return 1;
    if (posting_desk_json_audit_fuzz_check_wait_note_messages(data, size, &normal, &bad) != 0u) return 1;
    return 0;
}
