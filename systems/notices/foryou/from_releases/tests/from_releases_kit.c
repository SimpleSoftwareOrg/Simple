#include "systems/notices/foryou/from_releases/tests/from_releases_kit.h"

#include <string.h>

from_releases_meta from_releases_kit_meta(void) {
    return (from_releases_meta){.source = 9001, .source_system = 3, .person = FROM_RELEASES_KIT_PERSON, .project = 2, .place = 5};
}

void from_releases_kit_reset(from_releases_kit_seen *seen) {
    memset(seen, 0, sizeof *seen);
    seen->out = (from_releases_out){.bytes = seen->bytes, .cap = sizeof seen->bytes, .len = 999};
}

bool from_releases_kit_raised_ok(from_releases_result result, from_releases_kit_seen *seen) {
    if (result != FROM_RELEASES_RAISED || seen->out.len < sizeof(notice_raise)) return false;
    if (evcat_layout(&notice_raise_entry, seen->bytes, seen->out.len) != EVCAT_VALID) return false;
    if (evcat_values(&notice_raise_entry, seen->bytes, seen->out.len) != EVCAT_VALID) return false;
    memcpy(&seen->raise, seen->bytes, sizeof seen->raise);
    if (!notice_raise_holds(&seen->raise)) return false;
    if (seen->raise.text_seal != 0 || seen->raise.words_seal != 0) return false;
    if (seen->raise.text_person != 0 || seen->raise.proposal != 0) return false;
    ev_bytes tail = {.bytes = seen->bytes + sizeof(notice_raise), .len = seen->out.len - sizeof(notice_raise)};
    return notice_texts_read(&seen->raise, tail, &seen->texts);
}

bool from_releases_kit_part_eq(ev_bytes part, const char *want) {
    size_t length = strlen(want);
    return part.len == length && memcmp(part.bytes, want, length) == 0;
}

static bool over_fields_match(const notice_over *over, const from_releases_over_fact *fact, uint16_t want_kind) {
    if (over->kind != want_kind || over->source != fact->source) return false;
    if (over->source_system != fact->source_system || over->person != fact->person) return false;
    return over->how == fact->how;
}

bool from_releases_kit_over_ok(const from_releases_over_fact *fact, uint16_t want_kind,
                               const uint8_t want_subject[NOTICE_SUBJECT_BYTES]) {
    static uint8_t buffer[sizeof(notice_over)];
    from_releases_out out = {.bytes = buffer, .cap = sizeof buffer, .len = 999};
    if (from_releases_over(fact, &out) != FROM_RELEASES_OVER || out.len != sizeof(notice_over)) return false;
    if (evcat_layout(&notice_over_entry, buffer, out.len) != EVCAT_VALID) return false;
    if (evcat_values(&notice_over_entry, buffer, out.len) != EVCAT_VALID) return false;
    notice_over over;
    memcpy(&over, buffer, sizeof over);
    return over_fields_match(&over, fact, want_kind) && memcmp(over.subject, want_subject, NOTICE_SUBJECT_BYTES) == 0;
}
