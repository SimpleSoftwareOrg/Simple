#include "tools/measure/print/measureprint.h"

#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "tools/measure/file/measurefile.h"
#include "tools/measure/print/src/measureprint_row.h"

enum { ENTRY_BEGIN_BYTES = 8 };

static const ev_entry *entry_named(core_str_t kind) {
    for (uint32_t index = 0; index < measure_library.entry_count; index++) {
        const ev_entry *entry = measure_library.entries[index];
        if (core_str_eq(kind, core_str_from_cstr(entry->name + ENTRY_BEGIN_BYTES))) return entry;
    }
    return NULL;
}

static const ev_entry *entry_of(const rawfile_record *record) {
    uint32_t index = record->head.kind % EV_SCOPE_KINDS;
    return index < measure_library.entry_count ? measure_library.entries[index] : NULL;
}

static bool is_ours(const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT || record->system > MEASUREFILE_OWN) return false;
    return record->head.kind / EV_SCOPE_KINDS == EV_SCOPE_FIRST_SUBSYSTEM;
}

static bool figures_fit(const unsigned char *payload) {
    measure_machine machine;
    uint32_t known = 0;
    memcpy(&machine, payload, sizeof machine);
    for (uint64_t left = machine.known; left != 0; left &= left - 1) known++;
    return known == machine.count;
}

static bool is_sound(const ev_entry *entry, const rawfile_record *record) {
    if (evcat_layout(entry, record->payload, record->head.len) != EVCAT_VALID) return false;
    if (evcat_values(entry, record->payload, record->head.len) != EVCAT_VALID) return false;
    return entry != &measure_machine_entry || figures_fit(record->payload);
}

static uint32_t place_of(const measureprint *print, const unsigned char *payload) {
    uint32_t number = 0;
    uint32_t place = 0;
    memcpy(&number, payload, sizeof number);
    while (place < print->sources && print->source[place].told.source != number) place++;
    return place;
}

static measureprint_rc keep_source(measureprint *print, const unsigned char *payload) {
    uint32_t place = place_of(print, payload);
    measureprint_source *source;
    if (place == MEASUREPRINT_SOURCES) return MEASUREPRINT_E_ROOM;
    if (place == print->sources) print->sources++;
    source = &print->source[place];
    memcpy(&source->told, payload, sizeof source->told);
    memcpy(source->label, payload + sizeof source->told, source->told.label_bytes);
    return MEASUREPRINT_GOOD;
}

static bool is_before(const measureprint *print, const rawfile_record *record) {
    uint32_t counted = print->entry == &measure_closed_entry ? MEASUREFILE_OWN : MEASUREFILE_SAID;
    return record->system == counted && record->head.seq <= print->ask->after;
}

static measureprint_rc print_record(measureprint *print, const rawfile_record *record) {
    uint32_t place;
    if (is_before(print, record)) return MEASUREPRINT_GOOD;
    place = place_of(print, record->payload);
    if (place == print->sources) return MEASUREPRINT_E_SOURCE;
    return measureprint_row(print, &print->source[place], record) ? MEASUREPRINT_GOOD : MEASUREPRINT_E_OUTPUT;
}

static measureprint_rc take_record(measureprint *print, const rawfile_record *record) {
    const ev_entry *entry = entry_of(record);
    measureprint_rc result = MEASUREPRINT_GOOD;
    if (!is_ours(record)) return MEASUREPRINT_E_DAMAGED;
    if (entry == NULL || (entry != print->entry && entry != &measure_source_entry)) return MEASUREPRINT_GOOD;
    if (!is_sound(entry, record)) return MEASUREPRINT_E_DAMAGED;
    if (entry == &measure_source_entry) result = keep_source(print, record->payload);
    return result == MEASUREPRINT_GOOD && entry == print->entry ? print_record(print, record) : result;
}

static bool pass_over(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool open_file(measureprint *print) {
    rawfile_opened opened;
    rawfile_open_args args = {.files = print->ask->files, .name = print->ask->name, .guard = &print->guard, .read_only = true,
                              .buffer = print->opening, .buffer_bytes = MEASUREPRINT_OPEN_BYTES, .visit = pass_over};
    return rawfile_open(&print->file, &args, &opened) == RAWFILE_OK;
}

static measureprint_rc print_records(measureprint *print) {
    rawfile_cursor cursor;
    rawfile_record record;
    measureprint_rc result = MEASUREPRINT_GOOD;
    rawfile_rc next = RAWFILE_OK;
    (void)rawfile_cursor_init(&cursor, print->window, RAWFILE_MIN_WINDOW_BYTES, RAWFILE_HEADER_BYTES);
    while (result == MEASUREPRINT_GOOD && next == RAWFILE_OK) {
        next = rawfile_next(&print->file, &cursor, &record);
        if (next == RAWFILE_OK) result = take_record(print, &record);
    }
    return result == MEASUREPRINT_GOOD && next != RAWFILE_END ? MEASUREPRINT_E_FILE : result;
}

measureprint_rc measureprint_run(measureprint *print, const measureprint_ask *ask) {
    measureprint_rc result = MEASUREPRINT_E_OUTPUT;
    print->ask = ask;
    print->entry = entry_named(ask->kind);
    print->guard.poisoned = false;
    print->sources = 0;
    if (print->entry == NULL) return MEASUREPRINT_E_KIND;
    if (!open_file(print)) return MEASUREPRINT_E_FILE;
    if (measureprint_names(print)) result = print_records(print);
    rawfile_close(&print->file);
    return result;
}
