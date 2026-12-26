#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "tools/measure/file/src/measurefile_parts.h"

enum { GROUP_MS_US = 1000 };

uint16_t measurefile_kind(const ev_entry *entry) {
    for (uint16_t index = 0; index < measure_library.entry_count; index++) {
        if (measure_library.entries[index] == entry) return (uint16_t)(MEASUREFILE_FIRST_KIND + index);
    }
    return EV_NO_KIND;
}

static uint32_t source_of(const unsigned char *payload) {
    uint32_t source;
    memcpy(&source, payload, sizeof source);
    return source;
}

static uint32_t find_source(const measurefile *file, uint32_t source) {
    uint32_t place = 0;
    while (place < file->sources && source_of(file->source[place].payload) != source) place++;
    return place;
}

bool measurefile_is_sound(const measurefile *file, const ev_head *head, const unsigned char *payload) {
    uint32_t index = (uint32_t)head->kind - MEASUREFILE_FIRST_KIND;
    const ev_entry *entry;
    if (index >= measure_library.entry_count || head->reserved != 0u || head->cause != 0u || head->seq <= file->number) return false;
    entry = measure_library.entries[index];
    if (entry == &measure_closed_entry || evcat_layout(entry, payload, head->len) != EVCAT_VALID) return false;
    if (evcat_values(entry, payload, head->len) != EVCAT_VALID) return false;
    return entry == &measure_source_entry || find_source(file, source_of(payload)) < file->sources;
}

static uint32_t longest_unused(const measurefile *file) {
    uint32_t place = source_of(file->source[0].payload) == file->own ? 1u : 0u;
    for (uint32_t index = place + 1u; index < file->sources; index++) {
        bool earlier = file->source[index].used < file->source[place].used;
        if (earlier && source_of(file->source[index].payload) != file->own) place = index;
    }
    return place;
}

static void keep_source(measurefile *file, const ev_head *head, const unsigned char *payload) {
    uint32_t place = find_source(file, source_of(payload));
    measurefile_source *kept;
    if (place == MEASUREFILE_SOURCES) place = longest_unused(file);
    if (place < file->sources) {
        file->sources--;
        memmove(&file->source[place], &file->source[place + 1u], (file->sources - place) * sizeof file->source[0]);
    }
    kept = &file->source[file->sources++];
    kept->head = *head;
    memcpy(kept->payload, payload, head->len);
    if (file->own == 0u) file->own = source_of(payload);
}

void measurefile_remember(measurefile *file, const ev_head *head, const unsigned char *payload) {
    if (head->kind == measurefile_kind(&measure_source_entry)) keep_source(file, head, payload);
    file->source[find_source(file, source_of(payload))].used = head->seq;
    file->number = head->seq;
}

void measurefile_put(measurefile *file, uint16_t system, const ev_head *head, const void *payload) {
    unsigned char *place = file->group + file->used;
    rawfile_event event = {.system = system, .head = *head};
    uint32_t size = rawfile_put_event(place, MEASUREFILE_GROUP_BYTES - file->used, &event);
    memcpy(place + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload, head->len);
    (void)rawfile_seal(place, size);
    file->used += size;
    file->waiting++;
}

static void put_own(measurefile *file, const ev_entry *entry, const void *payload) {
    ev_head head = {.len = entry->fixed_bytes, .kind = measurefile_kind(entry), .seq = ++file->own_number, .time_us = file->now_ms * GROUP_MS_US};
    measurefile_put(file, MEASUREFILE_OWN, &head, payload);
}

void measurefile_put_closed(measurefile *file) {
    measure_closed closed = {.source = file->own, .records = file->records + file->waiting};
    put_own(file, &measure_closed_entry, &closed);
}

static void put_lost(measurefile *file) {
    measure_lost lost = {.source = file->own, .stage = MEASURE_LOST_BY_FILE, .dropped = file->lost - file->lost_told, .total = file->lost};
    file->lost_waiting = file->lost_told;
    if (file->own == 0u || lost.dropped == 0u) return;
    put_own(file, &measure_lost_entry, &lost);
    file->lost_waiting = file->lost;
}

void measurefile_begin_group(measurefile *file) {
    file->begun_ms = file->now_ms;
    for (uint32_t index = 0; index < file->sources; index++) {
        const measurefile_source *kept = &file->source[index];
        bool written = rawfile_is_open(&file->raw) && kept->head.seq <= file->number_written;
        if (!written) measurefile_put(file, MEASUREFILE_SAID, &kept->head, kept->payload);
    }
    put_lost(file);
}
