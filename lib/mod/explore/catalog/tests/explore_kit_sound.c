#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"
#include "lib/rt/evcat/evcat.h"

typedef bool (*sound_fn)(const explore_kit_record *record);

static bool target(const explore_kit_record *record) {
    explore_target event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_target_sound(&event);
}

static bool tally(const explore_kit_record *record) {
    explore_tally event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_tally_sound(&event);
}

static bool judged(const explore_kit_record *record) {
    explore_judged event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_judged_sound(&event, (ev_bytes){.bytes = record->bytes + sizeof event, .len = record->length - EXPLORE_JUDGED_BYTES});
}

static bool found(const explore_kit_record *record) {
    explore_found event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_found_sound(&event);
}

static bool checked(const explore_kit_record *record) {
    explore_checked event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_checked_sound(&event);
}

static bool case_opened(const explore_kit_record *record) {
    explore_case_opened event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_case_opened_sound(&event);
}

static bool case_seen(const explore_kit_record *record) {
    explore_case_seen event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_case_seen_sound(&event);
}

static bool case_closed(const explore_kit_record *record) {
    explore_case_closed event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_case_closed_sound(&event);
}

static bool rule_changed(const explore_kit_record *record) {
    explore_rule_changed event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_rule_changed_sound(&event);
}

static bool paused(const explore_kit_record *record) {
    explore_paused event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_paused_sound(&event);
}

static bool version_told(const explore_kit_record *record) {
    explore_version_told event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_version_told_sound(&event);
}

static bool found_again(const explore_kit_record *record) {
    explore_found_again event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_found_again_sound(&event);
}

static bool rule_named(const explore_kit_record *record) {
    explore_rule_named event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_rule_named_sound(&event);
}

static bool rule_said(const explore_kit_record *record) {
    explore_rule_said event;
    memcpy(&event, record->bytes, sizeof event);
    return explore_rule_said_sound(&event);
}

bool explore_kit_is_sound(const explore_kit_record *record) {
    static const sound_fn sound[EXPLORE_KIT_ENTRIES] = {
        target, tally, judged, found, checked, case_opened,
        case_seen, case_closed, rule_changed, paused, NULL, version_told,
        found_again, rule_named, rule_said, NULL, NULL, NULL,
    };
    return sound[record->entry] == NULL || sound[record->entry](record);
}

bool explore_kit_is_valid(const explore_kit_record *record) {
    const ev_entry *entry = explore_library.entries[record->entry];
    if (evcat_layout(entry, record->bytes, record->length) != EVCAT_VALID) return false;
    return evcat_values(entry, record->bytes, record->length) == EVCAT_VALID;
}
