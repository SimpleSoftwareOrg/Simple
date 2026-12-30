#include "lib/mod/docs/catalog/docs_read.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/docs/catalog/src/docs_rules.h"

static uint32_t width_of(ev_scalar scalar) {
    switch (scalar) {
    case EV_U8: return sizeof(uint8_t);
    case EV_U16: return sizeof(uint16_t);
    case EV_U32: return sizeof(uint32_t);
    default: return sizeof(uint64_t);
    }
}

static bool value_in_range(const ev_field *field, const unsigned char *place) {
    uint64_t raw = 0;
    int64_t value = 0;
    memcpy(&raw, place, width_of(field->scalar));
    if (field->scalar != EV_I64) return raw >= (uint64_t)field->low && raw <= (uint64_t)field->high;
    memcpy(&value, &raw, sizeof value);
    return value >= field->low && value <= field->high;
}

static bool field_in_range(const ev_field *field, const unsigned char *fixed) {
    if (!field->bounded) return true;
    for (uint32_t index = 0; index < field->count; index++) {
        if (!value_in_range(field, fixed + field->offset + index * width_of(field->scalar))) return false;
    }
    return true;
}

static uint32_t part_bytes(const ev_field *field, const unsigned char *fixed) {
    uint16_t bytes = 0;
    if (field->role == EV_TAIL_PART) memcpy(&bytes, fixed + field->offset, sizeof bytes);
    return bytes;
}

static bool layout_fits(const ev_entry *entry, const unsigned char *fixed, uint32_t bytes) {
    uint32_t tail = 0;
    if (bytes < entry->fixed_bytes) return false;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (!field_in_range(&entry->fields[index], fixed)) return false;
        tail += part_bytes(&entry->fields[index], fixed);
    }
    return bytes - entry->fixed_bytes == tail;
}

ev_bytes docs_event_text(const ev_entry *entry, const void *event, uint32_t which) {
    const unsigned char *fixed = event;
    ev_bytes text = {.bytes = fixed + entry->fixed_bytes};
    uint32_t part = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        text.bytes += text.len;
        text.len = part_bytes(&entry->fields[index], fixed);
        if (part == which) return text;
        part++;
    }
    return (ev_bytes){0};
}

bool docs_folder_next(ev_bytes *list, ev_bytes *folder) {
    uint32_t length = 0;
    *folder = (ev_bytes){0};
    while (length < list->len && list->bytes[length] != 0) length++;
    if (length == list->len) return false;
    *folder = (ev_bytes){.bytes = list->bytes, .len = length};
    *list = (ev_bytes){.bytes = list->bytes + length + 1, .len = list->len - length - 1};
    return true;
}

bool docs_item_is_there(const docs_item *item) {
    return item->seq != 0;
}

bool docs_digest_is_there(const uint8_t digest[DOCS_DIGEST_BYTES]) {
    uint8_t any = 0;
    for (uint32_t index = 0; index < DOCS_DIGEST_BYTES; index++) any |= digest[index];
    return any != 0;
}

static bool opened_fits(const docs_opened *event) {
    docs_source source = {.digest = event->source_digest, .part = event->source_part, .parts = event->source_parts};
    return docs_key_is_whole(&event->item) && docs_source_fits(&source);
}

static bool version_set_fits(const docs_version_set *event) {
    if ((uint64_t)event->base + 1 != event->version || event->brought_back >= event->version) return false;
    if (!docs_digest_is_there(event->digest) || (event->how != 0) != (event->agreed != 0)) return false;
    return docs_key_is_whole(&event->item) && docs_why_fits(event->why_seal, event->why_bytes) &&
           docs_moved_in_fits(event->moved_in, event->source_author, event->origin);
}

static bool state_set_fits(const docs_state_set *event) {
    if ((event->state == DOCS_REPLACED) != (event->by_document != 0)) return false;
    if (event->cause == DOCS_CAUSE_NEWER_DESIGN && event->state != DOCS_REPLACED) return false;
    if (event->author_kind == DOCS_BY_PROGRAM && (event->cause == DOCS_CAUSE_APPROVED || event->cause == DOCS_CAUSE_PERSON)) return false;
    return docs_key_is_whole(&event->item) && docs_why_fits(event->reason_seal, event->reason_bytes);
}

static bool left_fits(const docs_left *event) {
    return event->since_us != 0 && (event->since_us > 0 || event->early != 0);
}

static bool refused_fits(const docs_refused *event) {
    bool has_line = event->reason == DOCS_REFUSED_LINKS_FULL || event->reason == DOCS_REFUSED_BAD_FORM;
    if (event->line != 0 && !has_line) return false;
    if (event->form_reason != 0 && event->reason != DOCS_REFUSED_BAD_FORM) return false;
    return (event->version != 0) == (event->reason == DOCS_REFUSED_SAME_TEXT);
}

static bool version_wanted_fits(const docs_version_wanted *event) {
    return docs_digest_is_there(event->digest) && (event->bytes == 0 || event->offset < event->bytes);
}

static bool changed_fits(const docs_changed *event) {
    return (event->said & DOCS_CHANGED_TITLE) == 0 || event->title_bytes != 0;
}

static bool newer_rules_fit(const ev_entry *entry, const void *event) {
    if (entry == &docs_text_wanted_entry) return docs_text_wanted_fits(event);
    if (entry == &docs_text_taken_entry) return docs_text_taken_fits(event);
    if (entry == &docs_paper_agreed_entry) return docs_paper_fits(event);
    if (entry == &docs_paper_waits_entry) return docs_paper_waits_fits(event);
    if (entry == &docs_folders_landed_entry) return docs_folders_landed_fits(event);
    if (entry == &docs_version_wanted_entry) return version_wanted_fits(event);
    if (entry == &docs_changed_entry) return changed_fits(event);
    return entry == &docs_checked_entry || entry == &docs_doubted_entry || entry == &docs_item_closed_entry;
}

bool docs_event_fits(const ev_entry *entry, const void *event, uint32_t bytes) {
    if (!layout_fits(entry, event, bytes)) return false;
    if (entry == &docs_opened_entry) return opened_fits(event);
    if (entry == &docs_version_set_entry) return version_set_fits(event);
    if (entry == &docs_state_set_entry) return state_set_fits(event);
    if (entry == &docs_linked_entry) return docs_linked_fits(event);
    if (entry == &docs_left_entry) return left_fits(event);
    if (entry == &docs_refused_entry) return refused_fits(event);
    return newer_rules_fit(entry, event);
}
