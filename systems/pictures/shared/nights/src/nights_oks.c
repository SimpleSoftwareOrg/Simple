#include <string.h>

#include "systems/pictures/shared/nights/src/nights_internal.h"
#include "systems/pictures/sets/catalog/sets_subject.h"

enum { OKS_DAY_FIRST = 10957, OKS_DAY_LAST = 47481 };

static bool oks_subject_valid(uint8_t kind, const uint8_t *subject) {
    if (kind == SETS_SUBJECT_NIGHT) return nights_filled(subject, SETS_SUBJECT_BYTES);
    sets_span span;
    if (!sets_subject_read(kind, subject, &span)) return false;
    return span.first_day >= OKS_DAY_FIRST && span.first_day <= OKS_DAY_LAST;
}

static bool oks_record_valid(const sets_ok_record *record) {
    if (!oks_subject_valid(record->subject_kind, record->subject)) return false;
    if (record->size_count < 1 || record->size_count > SETS_OK_SIZES_MAX) return false;
    for (uint32_t index = 0; index < record->size_count; index++) {
        if (record->sizes[index] < SETS_SIZE_LANDSCAPE || record->sizes[index] > SETS_SIZE_COVER) return false;
    }
    return true;
}

static bool oks_valid(const sets_ok_given *event, ev_bytes tail) {
    if (event->person == 0 || event->set_count < 1 || event->set_count > SETS_OK_SETS_MAX) return false;
    if (tail.len != event->set_count * sizeof(sets_ok_record)) return false;
    for (uint32_t index = 0; index < event->set_count; index++) {
        sets_ok_record record;
        memcpy(&record, tail.bytes + index * sizeof record, sizeof record);
        if (!oks_record_valid(&record)) return false;
    }
    return true;
}

static void oks_snapshot(nights_ok *kept, const nights_night *night, const uint8_t *facts) {
    memset(kept, 0, sizeof *kept);
    memcpy(kept->facts, facts, sizeof kept->facts);
    kept->start_s = night->start_s;
    kept->name_bytes = night->name_bytes;
    kept->djs_bytes = night->djs_bytes;
    kept->held = 1;
    memcpy(kept->name, night->name, sizeof kept->name);
    memcpy(kept->djs, night->djs, sizeof kept->djs);
}

static void oks_keep(nights_night *night, const uint8_t *facts) {
    const nights_ok *held = nights_ok_of(night, facts);
    if (held == &night->oks[0]) return;
    night->oks[1] = night->oks[0];
    oks_snapshot(&night->oks[0], night, facts);
    night->missing = night->missing & (UINT8_MAX ^ NIGHTS_HAS_OKS);
}

static void oks_record(nights_book *book, const sets_ok_record *record) {
    if (record->subject_kind != SETS_SUBJECT_NIGHT) return;
    nights_night *night = nights_held(book, record->subject);
    uint8_t facts[NIGHTS_HASH_BYTES];
    if (night == NULL || !nights_facts(night, facts)) return;
    if (memcmp(facts, record->facts, sizeof facts) == 0) oks_keep(night, facts);
}

void nights_book_on_ok_given(nights_book *book, const ev_head *head, const sets_ok_given *event, ev_bytes tail) {
    nights_see(book, head->time_us);
    if (!oks_valid(event, tail)) {
        nights_count(&book->unapplied);
        return;
    }
    for (uint32_t index = 0; index < event->set_count; index++) {
        sets_ok_record record;
        memcpy(&record, tail.bytes + index * sizeof record, sizeof record);
        oks_record(book, &record);
    }
}
