#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_audit/src/cases_audit_glue.h"

enum { MICROS = 1000000, UTC_OFFSET_S = 7200 };

int32_t cases_audit_day(int64_t time_us) {
    return eutime_local_day(time_us / MICROS, UTC_OFFSET_S);
}

uint32_t cases_audit_held(const cases_audit_book *book, bool refused) {
    if (refused) return book->refused_rows < CASES_AUDIT_REFUSED_ROWS ? book->refused_rows : CASES_AUDIT_REFUSED_ROWS;
    return book->allowed < CASES_AUDIT_ALLOWED_ROWS ? book->allowed & UINT32_MAX : CASES_AUDIT_ALLOWED_ROWS;
}

const cases_audit_row *cases_audit_newest(const cases_audit_book *book, bool refused, uint32_t back) {
    if (back >= cases_audit_held(book, refused)) return NULL;
    if (refused) return &book->refused_ring[(book->refused_rows - 1u - back) % CASES_AUDIT_REFUSED_ROWS];
    return &book->allowed_rows[(book->allowed - 1u - back) % CASES_AUDIT_ALLOWED_ROWS];
}

uint64_t cases_audit_older_calls(const cases_audit_book *book, bool refused) {
    return refused ? book->refused_older : book->allowed - cases_audit_held(book, false);
}

uint32_t cases_audit_older_of(const cases_audit_book *book, uint32_t case_id) {
    uint32_t count = book->older_count < CASES_AUDIT_CASES ? book->older_count : CASES_AUDIT_CASES;
    for (uint32_t index = 0; index < count; index++) {
        if (book->older[index].case_id == case_id) return book->older[index].calls;
    }
    return 0;
}

static bool day_matches(const cases_audit_row *row, const cases_audit_want *want) {
    if (want->has_from && row->day < want->from) return false;
    return !want->has_until || row->day <= want->until;
}

bool cases_audit_matches(const cases_audit_row *row, const cases_audit_want *want) {
    if (want->person != 0u && row->person != want->person) return false;
    if (row->rest == CASES_AUDIT_REST) return day_matches(row, want);
    if (want->case_id != 0u && row->case_id != want->case_id) return false;
    if (want->profile != 0u && row->profile != want->profile) return false;
    return day_matches(row, want);
}
