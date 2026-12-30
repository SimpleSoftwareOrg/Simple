#include <string.h>

#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"
#include "lib/rt/evcat/evcat.h"

typedef bool (*sound_fn)(const buildwork_kit_record *record);

static ev_bytes tail_of(const buildwork_kit_record *record) {
    uint32_t fixed = buildwork_kit_layouts[record->entry].fixed_bytes;
    return (ev_bytes){.bytes = record->bytes + fixed, .len = record->length - fixed};
}

static bool asked(const buildwork_kit_record *record) {
    buildwork_asked event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_asked_sound(&event);
}

static bool joined(const buildwork_kit_record *record) {
    buildwork_joined event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_joined_sound(&event);
}

static bool fit_wanted(const buildwork_kit_record *record) {
    return record->length == BUILDWORK_FIT_WANTED_BYTES;
}

static bool answered(const buildwork_kit_record *record) {
    buildwork_answered event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_answered_sound(&event, tail_of(record));
}

static bool cancelled(const buildwork_kit_record *record) {
    buildwork_cancelled event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_cancelled_sound(&event);
}

static bool told(const buildwork_kit_record *record) {
    buildwork_told event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_told_sound(&event);
}

static bool withdrawn(const buildwork_kit_record *record) {
    buildwork_withdrawn event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_withdrawn_sound(&event, record->number);
}

static bool proof_asked(const buildwork_kit_record *record) {
    buildwork_proof_asked event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_proof_asked_sound(&event, tail_of(record));
}

static bool proof_answered(const buildwork_kit_record *record) {
    buildwork_proof_answered event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_proof_answered_sound(&event);
}

static bool night_judged(const buildwork_kit_record *record) {
    buildwork_night_judged event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_night_judged_sound(&event);
}

static bool returned(const buildwork_kit_record *record) {
    buildwork_returned event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_returned_sound(&event);
}

static bool list_taken(const buildwork_kit_record *record) {
    buildwork_list_taken event;
    memcpy(&event, record->bytes, sizeof event);
    return buildwork_list_taken_sound(&event);
}

bool buildwork_kit_is_sound(const buildwork_kit_record *record) {
    static const sound_fn sound[BUILDWORK_KIT_ENTRIES] = {asked,     joined,      fit_wanted,     answered,     cancelled, told,
                                                          withdrawn, proof_asked, proof_answered, night_judged, returned,  list_taken};
    return sound[record->entry](record);
}

bool buildwork_kit_is_valid(const buildwork_kit_record *record) {
    const ev_entry *entry = buildwork_library.entries[record->entry];
    if (evcat_layout(entry, record->bytes, record->length) != EVCAT_VALID) return false;
    return evcat_values(entry, record->bytes, record->length) == EVCAT_VALID;
}
