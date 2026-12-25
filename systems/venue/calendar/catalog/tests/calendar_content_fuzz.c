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

static bool content_lengths_valid(const calendar_put_content *head) {
    if (head->djs_bytes > CALENDAR_DJS_MAX || head->description_en_bytes > CALENDAR_DESCRIPTION_EN_MAX) return false;
    if (head->description_bg_bytes > CALENDAR_DESCRIPTION_BG_MAX) return false;
    if (head->short_description_en_bytes > CALENDAR_SHORT_DESCRIPTION_EN_MAX) return false;
    if (head->short_description_bg_bytes > CALENDAR_SHORT_DESCRIPTION_BG_MAX) return false;
    return head->dress_code_bytes <= CALENDAR_DRESS_CODE_MAX && head->dress_code_bg_bytes <= CALENDAR_DRESS_CODE_BG_MAX;
}

static bool put_content_valid(void) {
    calendar_put_content head;
    memcpy(&head, fuzz_buf, sizeof head);
    return content_lengths_valid(&head);
}

static bool tickets_fact_valid(void) {
    calendar_event_tickets_set head;
    bool good;
    memcpy(&head, fuzz_buf, sizeof head);
    good = head.count <= CALENDAR_TICKETS_MAX && head.cut <= 1u;
    for (uint8_t idx = 0; idx < head.count && good; idx++) {
        calendar_ticket_row row;
        memcpy(&row, fuzz_buf + sizeof head + (size_t)idx * sizeof row, sizeof row);
        good = ticket_row_valid(&row);
    }
    return good;
}

static bool put_tickets_valid(void) {
    calendar_put_tickets head;
    memcpy(&head, fuzz_buf, sizeof head);
    return head.count <= CALENDAR_TICKETS_MAX;
}

static bool images_fact_valid(void) {
    calendar_event_images_set head;
    bool good;
    memcpy(&head, fuzz_buf, sizeof head);
    good = head.count <= CALENDAR_IMAGES_MAX && head.cut <= 1u;
    for (uint8_t idx = 0; idx < head.count && good; idx++) {
        calendar_image_row row;
        memcpy(&row, fuzz_buf + sizeof head + (size_t)idx * sizeof row, sizeof row);
        good = image_row_valid(&row);
    }
    return good;
}

static bool put_images_valid(void) {
    calendar_put_images head;
    memcpy(&head, fuzz_buf, sizeof head);
    return head.count <= CALENDAR_IMAGES_MAX;
}

static bool call_request_valid(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool content_answered_valid(void) {
    calendar_content_answered record;
    memcpy(&record, fuzz_buf, sizeof record);
    if (!call_request_valid(&record.call)) return false;
    if (record.call.args_bytes > CALL_ARGS_MAX) return false;
    if (record.text_bytes > CALENDAR_ANSWERED_TEXT_MAX) return false;
    return record.outcome >= 1u && record.outcome <= 3u;
}

static bool content_fact_valid(void) {
    calendar_event_content_set content_head;
    calendar_put_content put_head;
    memcpy(&content_head, fuzz_buf, sizeof content_head);
    memcpy(&put_head, fuzz_buf, sizeof put_head);
    return content_lengths_valid(&put_head) && content_head.cut_fields <= 127u;
}

static bool slot_valid(uint8_t slot) {
    if (slot == 0u) return put_content_valid();
    if (slot == 1u) return content_fact_valid();
    if (slot == 2u) return put_tickets_valid();
    if (slot == 3u) return tickets_fact_valid();
    if (slot == 4u) return put_images_valid();
    if (slot == 5u) return images_fact_valid();
    return content_answered_valid();
}

static void check_content_result(uint8_t slot, uint32_t length) {
    const ev_entry *entry = calendar_catalog.entries[FUZZ_FIRST + slot];
    evcat_validity layout = evcat_layout(entry, fuzz_buf, length);
    evcat_validity values = evcat_values(entry, fuzz_buf, length);
    if (layout != EVCAT_VALID) {
        must_hold((uint32_t)values <= EVCAT_OUT_OF_RANGE);
        return;
    }
    must_hold(values == (slot_valid(slot) ? EVCAT_VALID : EVCAT_OUT_OF_RANGE));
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
