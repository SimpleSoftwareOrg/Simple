#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "lib/mod/resilience/catalog/src/resilience_set.h"

enum {
    REASONS_OF_A_WRITER = 1u << RESILIENCE_REASON_NOT_TOLD | 1u << RESILIENCE_REASON_WRITES | 1u << RESILIENCE_REASON_ONE_COPY |
                          1u << RESILIENCE_REASON_HANDS_OVER,
    REASONS_OF_NOBODY = 1u << RESILIENCE_REASON_NOT_TOLD | 1u << RESILIENCE_REASON_WAITS | 1u << RESILIENCE_REASON_NO_MAJORITY |
                        1u << RESILIENCE_REASON_NO_WHOLE_COPY | 1u << RESILIENCE_REASON_HELD_BY_EVENT |
                        1u << RESILIENCE_REASON_WAITS_FOR_PERSON
};

static bool told(uint8_t known, uint8_t bit, bool has_value) {
    return (known & bit) != 0 || !has_value;
}

static bool writer_fits(const resilience_list_seen *seen) {
    uint32_t reasons = seen->writer != 0 ? REASONS_OF_A_WRITER : REASONS_OF_NOBODY;
    if (seen->writer != 0 && seen->number == 0) return false;
    return seen->reason > RESILIENCE_REASON_WAITS_FOR_PERSON || (reasons >> seen->reason & 1u) != 0;
}

static bool machines_fit(const resilience_list_seen *seen) {
    uint64_t answering = seen->votes | seen->forgot;
    uint64_t together = seen->whole | seen->voters | answering;
    return (together & 1u) == 0 && (answering & ~seen->voters) == 0 && (seen->votes & seen->forgot) == 0;
}

static bool known_fits(const resilience_list_seen *seen) {
    uint8_t known = seen->known;
    return told(known, RESILIENCE_LIST_KNOWS_VOTES, (seen->voters | seen->votes | seen->forgot) != 0) &&
           told(known, RESILIENCE_LIST_KNOWS_WHOLE, seen->whole != 0) &&
           told(known, RESILIENCE_LIST_KNOWS_GAP, seen->gap_from_us != 0 || seen->gap_because != 0) &&
           told(known, RESILIENCE_LIST_KNOWS_PLACE, seen->place != 0) &&
           told(known, RESILIENCE_LIST_KNOWS_ASIDES, seen->asides != 0);
}

bool resilience_list_seen_sound(const resilience_list_seen *seen) {
    return writer_fits(seen) && machines_fit(seen) && known_fits(seen);
}

static bool difference_fits(const resilience_copy_seen *seen) {
    if (seen->state > RESILIENCE_COPY_TAKEN_OUT) return true;
    if (seen->state == RESILIENCE_COPY_DIFFERS) return seen->differs_system != 0;
    return seen->differs_system == 0 && seen->differs_at == 0;
}

bool resilience_copy_seen_sound(const resilience_copy_seen *seen) {
    return difference_fits(seen) && told(seen->known, RESILIENCE_COPY_KNOWS_PLACE, seen->place != 0) &&
           told(seen->known, RESILIENCE_COPY_KNOWS_BEHIND, seen->behind_ms != 0);
}

bool resilience_event_aside_sound(const resilience_event_aside *aside) {
    if ((aside->machines & 1u) != 0) return false;
    return aside->state != RESILIENCE_EVENT_PUT_ASIDE || aside->deaths >= RESILIENCE_ASIDE_DEATHS_LEAST;
}

bool resilience_file_missing_sound(const resilience_file_missing *missing) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < RESILIENCE_DIGEST_BYTES; index++) together |= missing->digest[index];
    return together != 0;
}

static bool here_fits(const resilience_files_seen *seen) {
    if (seen->place == RESILIENCE_PLACE_OTHER_MACHINE) return seen->into != seen->from;
    if (seen->into != seen->from) return false;
    if (seen->state > RESILIENCE_FILES_NOT_KEPT) return true;
    return (seen->place == RESILIENCE_PLACE_OF_ORIGINAL) == (seen->state == RESILIENCE_FILES_NOT_KEPT);
}

static bool place_fits(const resilience_files_seen *seen) {
    if (seen->into != 0 && seen->state == RESILIENCE_FILES_WITHOUT_PLACE) return false;
    if (seen->place > RESILIENCE_PLACE_OF_ORIGINAL) return true;
    if ((seen->into == 0) != (seen->place == RESILIENCE_PLACE_NONE)) return false;
    return seen->into == 0 ? seen->state >= RESILIENCE_FILES_WITHOUT_PLACE : here_fits(seen);
}

static bool amounts_fit(const resilience_files_seen *seen) {
    bool no_place = seen->state == RESILIENCE_FILES_WITHOUT_PLACE || seen->place == RESILIENCE_PLACE_NONE;
    bool no_copy = seen->state == RESILIENCE_FILES_WITHOUT_PLACE || seen->state == RESILIENCE_FILES_NOT_KEPT;
    if (no_copy && seen->behind_bytes != 0) return false;
    if (no_place && seen->drops != 0) return false;
    return seen->state != RESILIENCE_FILES_NOT_KEPT || seen->left_out == 0;
}

bool resilience_files_seen_sound(const resilience_files_seen *seen) {
    return resilience_set_sound(seen->set) && place_fits(seen) && amounts_fit(seen);
}
