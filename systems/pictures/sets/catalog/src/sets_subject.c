#include "systems/pictures/sets/catalog/sets_subject.h"

#include <string.h>

enum { SUBJECT_BRAND_PLACE = 4, SUBJECT_ZERO_FROM = 5 };

static bool subject_spans_days(uint8_t kind) {
    return kind == SETS_SUBJECT_WEEK || kind == SETS_SUBJECT_MONTH;
}

static bool subject_brand_known(uint8_t brand) {
    return brand >= SETS_BRAND_FIRST && brand <= SETS_BRAND_LAST;
}

bool sets_subject_build(uint8_t kind, const sets_span *span, uint8_t *subject) {
    if (span == NULL || subject == NULL) return false;
    if (!subject_spans_days(kind) || !subject_brand_known(span->brand)) return false;
    memset(subject, 0, SETS_SUBJECT_BYTES);
    memcpy(subject, &span->first_day, sizeof span->first_day);
    subject[SUBJECT_BRAND_PLACE] = span->brand;
    return true;
}

bool sets_subject_read(uint8_t kind, const uint8_t *subject, sets_span *span) {
    if (span == NULL || subject == NULL) return false;
    if (!subject_spans_days(kind) || !subject_brand_known(subject[SUBJECT_BRAND_PLACE])) return false;
    for (uint32_t place = SUBJECT_ZERO_FROM; place < SETS_SUBJECT_BYTES; place++) {
        if (subject[place] != 0) return false;
    }
    memcpy(&span->first_day, subject, sizeof span->first_day);
    span->brand = subject[SUBJECT_BRAND_PLACE];
    return true;
}
