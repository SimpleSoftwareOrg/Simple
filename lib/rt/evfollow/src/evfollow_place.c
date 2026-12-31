#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evfollow/src/evfollow_internal.h"

evfollow_place evfollow_start_place(void) {
    evfollow_place place = {RAWFILE_HEADER_BYTES, 0, 0};
    return place;
}

bool evfollow_same_place(const evfollow_place *first, const evfollow_place *second) {
    return first->offset == second->offset && first->group == second->group && first->crc == second->crc;
}

static uint32_t chain_crc(uint32_t before, uint32_t crc) {
    unsigned char pair[EVFOLLOW_CHAIN_BYTES];
    core_store_le32(pair, before);
    core_store_le32(pair + sizeof before, crc);
    return rawfile_crc32c(pair, sizeof pair);
}

static bool commit_closes(const rawfile_record *commit, const evfollow_commit_fields *wanted) {
    evfollow_commit_fields found = evfollow_commit_of(commit);
    return wanted->group_number != 0 && found.group_bytes == wanted->group_bytes && found.records == wanted->records &&
           found.group_number == wanted->group_number && found.file_value == wanted->file_value;
}

bool evfollow_scan_group(const evfollow *follower, const evfollow_span *span, evfollow_closed *closed) {
    evfollow_commit_fields wanted = {0, 0, span->group, follower->file.value};
    rawfile_record record;
    closed->crc = 0;
    while (wanted.group_bytes < span->available &&
           rawfile_parse(span->bytes + wanted.group_bytes, span->available - wanted.group_bytes,
                         span->offset + wanted.group_bytes, &record)) {
        closed->crc = chain_crc(closed->crc, record.crc);
        closed->bytes = wanted.group_bytes;
        if (record.type == RAWFILE_COMMIT) return commit_closes(&record, &wanted);
        wanted.records++;
        wanted.group_bytes += record.size;
    }
    return false;
}

static bool end_possible(uint64_t end, uint64_t file_size) {
    return end % EVFOLLOW_ALIGN == 0 && end <= file_size && end >= RAWFILE_HEADER_BYTES + RAWFILE_COMMIT_BYTES;
}

static bool commit_sound(const evfollow *follower, const unsigned char *commit, uint64_t commit_at, evfollow_commit_fields *fields) {
    rawfile_record record;
    if (!rawfile_parse(commit, RAWFILE_COMMIT_BYTES, commit_at, &record) || record.type != RAWFILE_COMMIT) return false;
    *fields = evfollow_commit_of(&record);
    if (fields->group_bytes % EVFOLLOW_ALIGN != 0 || fields->group_bytes > follower->file.group_max) return false;
    return fields->group_bytes <= commit_at - RAWFILE_HEADER_BYTES;
}

static evfollow_rc last_commit(const evfollow *follower, uint64_t end, evfollow_rc mismatch, evfollow_commit_fields *fields) {
    _Alignas(8) unsigned char commit[RAWFILE_COMMIT_BYTES] = {0};
    uint64_t commit_at = end - RAWFILE_COMMIT_BYTES;
    uint32_t got = 0;
    evfollow_read_ask ask = {commit_at, commit, RAWFILE_COMMIT_BYTES, &got};
    evfollow_rc result = evfollow_read_some(follower->file.files, follower->file.name, &ask);
    if (result != EVFOLLOW_OK) return result;
    return commit_sound(follower, commit, commit_at, fields) ? EVFOLLOW_OK : mismatch;
}

static evfollow_rc last_group(evfollow *follower, evfollow_place *place, const evfollow_commit_fields *fields, evfollow_rc mismatch) {
    const uint64_t end = place->offset;
    const uint32_t want = fields->group_bytes + RAWFILE_COMMIT_BYTES;
    evfollow_closed closed = {0, 0};
    evfollow_span span = {follower->buffer, 0, end - want, fields->group_number};
    const evfollow_read_ask ask = {span.offset, follower->buffer, want, &span.available};
    const evfollow_rc result = evfollow_read_some(follower->file.files, follower->file.name, &ask);
    if (result != EVFOLLOW_OK) return result;
    if (!evfollow_scan_group(follower, &span, &closed)) return mismatch;
    *place = (evfollow_place){end, fields->group_number, closed.crc};
    return EVFOLLOW_OK;
}

evfollow_rc evfollow_find_place(evfollow *follower, evfollow_place *place, uint64_t file_size, evfollow_rc mismatch) {
    evfollow_commit_fields fields = {0, 0, 0, 0};
    follower->window_bytes = 0;
    if (place->offset == RAWFILE_HEADER_BYTES && place->offset <= file_size) {
        *place = evfollow_start_place();
        return EVFOLLOW_OK;
    }
    if (!end_possible(place->offset, file_size)) return mismatch;
    const evfollow_rc result = last_commit(follower, place->offset, mismatch, &fields);
    return result == EVFOLLOW_OK ? last_group(follower, place, &fields, mismatch) : result;
}

evfollow_rc evfollow_check_place(evfollow *follower, const evfollow_place *place, uint64_t file_size, evfollow_rc mismatch) {
    evfollow_place found = *place;
    const evfollow_rc result = evfollow_find_place(follower, &found, file_size, mismatch);
    if (result != EVFOLLOW_OK) return result;
    return evfollow_same_place(&found, place) ? EVFOLLOW_OK : mismatch;
}
