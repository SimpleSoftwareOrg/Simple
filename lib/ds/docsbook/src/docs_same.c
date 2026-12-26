#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

docs_work docs_work_of(const docs_item *item, uint32_t number) {
    return (docs_work){.item = *item, .number = number};
}

bool docs_work_is_there(const docs_work *work) {
    return docs_item_is_there(&work->item) || work->number != 0;
}

bool docs_same_item(const docs_item *left, const docs_item *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

bool docs_book_same_work(const docs_work *left, const docs_work *right) {
    if (docs_item_is_there(&left->item) && docs_item_is_there(&right->item)) return docs_same_item(&left->item, &right->item);
    return left->number != 0 && left->number == right->number;
}

bool docs_same_digest(const uint8_t left[DOCS_DIGEST_BYTES], const uint8_t right[DOCS_DIGEST_BYTES]) {
    return memcmp(left, right, DOCS_DIGEST_BYTES) == 0;
}

bool docs_same_text(ev_bytes left, ev_bytes right) {
    return left.len == right.len && (left.len == 0 || memcmp(left.bytes, right.bytes, left.len) == 0);
}

int64_t docs_known_time(int64_t time_us) {
    return time_us > 0 ? time_us : DOCS_TIME_NOT_KNOWN;
}
