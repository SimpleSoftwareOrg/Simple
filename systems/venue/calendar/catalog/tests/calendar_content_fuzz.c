#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { FUZZ_ENTRIES = 7, FUZZ_FIRST = 25, FUZZ_CAP = 16000, FUZZ_HEAD = 2 };

static unsigned char fuzz_buf[FUZZ_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void must_hold(bool holds) {
    if (!holds) abort();
}

static bool ticket_row_valid(const calendar_ticket_row *row) {
    if (row->price < 0 || row->per_couple > 1u) return false;
    if (row->en_len > 64u || row->bg_len > 128u) return false;
    for (size_t pos = 0; pos < sizeof row->reserved; pos++) {
        if (row->reserved[pos] != 0u) return false;
    }
    return true;
}

static bool image_row_valid(const calendar_image_row *row) {
    if (row->var_len < 1u || row->var_len > 32u) return false;
    if (row->url_len < 9u || row->url_len > 256u) return false;
    return row->reserved == 0u && row->pad[0] == 0u && row->pad[1] == 0u;
}

static bool tickets_fact_valid(void) {
    calendar_event_tickets_set head;
    bool good;
    memcpy(&head, fuzz_buf, sizeof head);
    good = head.cut <= 1u;
    for (uint8_t idx = 0; idx < head.count && good; idx++) {
        calendar_ticket_row row;
        memcpy(&row, fuzz_buf + sizeof head + (size_t)idx * sizeof row, sizeof row);
        good = ticket_row_valid(&row);
    }
    return good;
}

static bool images_fact_valid(void) {
    calendar_event_images_set head;
    bool good;
    memcpy(&head, fuzz_buf, sizeof head);
    good = head.cut <= 1u;
    for (uint8_t idx = 0; idx < head.count && good; idx++) {
        calendar_image_row row;
        memcpy(&row, fuzz_buf + sizeof head + (size_t)idx * sizeof row, sizeof row);
        good = image_row_valid(&row);
    }
    return good;
}

static bool content_answered_valid(void) {
    calendar_content_answered record;
    memcpy(&record, fuzz_buf, sizeof record);
    if (record.call.ticket.tool > CALL_TOOL_MAX) return false;
    if (record.call.ticket.caller < CALL_CALLER_PERSON || record.call.ticket.caller > CALL_CALLER_LOGGED) return false;
    if (record.call.address.system < 1u || record.call.address.system > CALL_SYSTEM_MAX) return false;
    if (record.call.address.slot < 1u || record.call.address.slot > CALL_SLOT_MAX) return false;
    if (record.call.args_bytes > CALL_ARGS_MAX) return false;
    return record.outcome >= 1u && record.outcome <= 3u;
}

static bool content_fact_valid(void) {
    calendar_event_content_set content_head;
    memcpy(&content_head, fuzz_buf, sizeof content_head);
    return content_head.cut_fields <= 127u;
}

static void check_content_result(uint8_t slot, uint32_t length) {
    const ev_entry *entry = calendar_catalog.entries[FUZZ_FIRST + slot];
    evcat_validity layout = evcat_layout(entry, fuzz_buf, length);
    evcat_validity values = evcat_values(entry, fuzz_buf, length);
    bool valid = true;
    if (layout != EVCAT_VALID) {
        must_hold(values == layout);
        return;
    }
    if (slot == 1u) valid = content_fact_valid();
    else if (slot == 3u) valid = tickets_fact_valid();
    else if (slot == 5u) valid = images_fact_valid();
    else if (slot == 6u) valid = content_answered_valid();
    must_hold(values == (valid ? EVCAT_VALID : EVCAT_OUT_OF_RANGE));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t slot;
    uint32_t length;
    if (size < FUZZ_HEAD) return 0;
    slot = data[0] % FUZZ_ENTRIES;
    length = (uint32_t)(size - FUZZ_HEAD > FUZZ_CAP ? FUZZ_CAP : size - FUZZ_HEAD);
    memset(fuzz_buf, 0, sizeof fuzz_buf);
    memcpy(fuzz_buf, data + FUZZ_HEAD, length);
    check_content_result(slot, length);
    return 0;
}
