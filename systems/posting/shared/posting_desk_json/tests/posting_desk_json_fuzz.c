#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char pdj_fuzz_out[8192];
static char pdj_fuzz_note[256];

static uint8_t pdj_fuzz_byte(const uint8_t *data, size_t size, size_t idx) {
    return idx < size ? data[idx] : 0u;
}

static size_t pdj_fuzz_slice(const uint8_t *data, size_t size, size_t *cursor, core_str_t *out) {
    uint8_t raw_len = pdj_fuzz_byte(data, size, *cursor);
    size_t take;
    *cursor += 1u;
    if (*cursor >= size) { *out = (core_str_t){NULL, 0u}; return 0u; }
    take = size - *cursor;
    if (take > raw_len) take = raw_len;
    *out = (core_str_t){(const char *)(data + *cursor), take};
    *cursor += take;
    return take;
}

static void pdj_fuzz_check_note(const posting_desk_json_result *res, uint8_t images) {
    size_t len = posting_desk_json_format_wait_note(res, images, pdj_fuzz_note, sizeof pdj_fuzz_note);
    if (len >= sizeof pdj_fuzz_note) (void)memset(pdj_fuzz_note, 0, sizeof pdj_fuzz_note);
    (void)posting_desk_json_format_untypeable(res->untypeable_count, pdj_fuzz_note, sizeof pdj_fuzz_note);
}

static void pdj_fuzz_fill_fields(const uint8_t *data, size_t size, posting_desk_json_ticket *ticket,
                                 posting_desk_json_fields *fields) {
    size_t cursor = 1u;
    uint8_t flags = pdj_fuzz_byte(data, size, 0u);
    (void)pdj_fuzz_slice(data, size, &cursor, &fields->title);
    (void)pdj_fuzz_slice(data, size, &cursor, &fields->short_text);
    (void)pdj_fuzz_slice(data, size, &cursor, &fields->body_text);
    (void)pdj_fuzz_slice(data, size, &cursor, &fields->lineup);
    (void)pdj_fuzz_slice(data, size, &cursor, &fields->dress_code);
    (void)pdj_fuzz_slice(data, size, &cursor, &ticket->name);
    ticket->per_couple = flags & 1u;
    fields->tickets = ticket;
    fields->ticket_count = (flags >> 1) & 1u;
    fields->has_start_local = (flags >> 2) & 1u;
    fields->has_end_local = (flags >> 3) & 1u;
    fields->start_local = (post_local_date){.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 30u};
    fields->end_local = (post_local_date){.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    posting_desk_json_ticket ticket = {0};
    posting_desk_json_fields fields = {0};
    posting_desk_json_result res;
    uint8_t flags = pdj_fuzz_byte(data, size, 0u);
    pdj_fuzz_fill_fields(data, size, &ticket, &fields);
    res = posting_desk_json_build(&fields, pdj_fuzz_out, sizeof pdj_fuzz_out);
    if (res.status == POSTING_DESK_JSON_OK && res.bytes > POSTING_DESK_JSON_TEXT_MAX) return 1;
    if (res.status == POSTING_DESK_JSON_UNTYPEABLE && (res.first_field == NULL || res.untypeable_count == 0u)) {
        return 1;
    }
    pdj_fuzz_check_note(&res, (flags >> 4) & 3u);
    return 0;
}
