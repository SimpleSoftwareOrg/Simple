#include <stdbool.h>
#include <stdint.h>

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
    uint32_t index;
    for (index = 0; index < 4; index++) {
        pair[index] = (before >> (index * 8u)) & 0xFFu;
        pair[index + 4u] = (crc >> (index * 8u)) & 0xFFu;
    }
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

static bool place_shape_valid(const evfollow_place *place, uint64_t file_size) {
    if (place->offset < RAWFILE_HEADER_BYTES || place->offset % EVFOLLOW_ALIGN != 0) return false;
    if (place->offset > file_size) return false;
    if (place->offset == RAWFILE_HEADER_BYTES) return place->group == 0 && place->crc == 0;
    return place->group >= 1 && place->offset >= RAWFILE_HEADER_BYTES + RAWFILE_COMMIT_BYTES;
}

static bool group_bytes_of(const evfollow *follower, const unsigned char *commit, uint64_t commit_at, uint32_t *bytes) {
    rawfile_record record;
    if (!rawfile_parse(commit, RAWFILE_COMMIT_BYTES, commit_at, &record) || record.type != RAWFILE_COMMIT) return false;
    *bytes = evfollow_commit_of(&record).group_bytes;
    if (*bytes % EVFOLLOW_ALIGN != 0 || *bytes > follower->file.group_max) return false;
    return *bytes <= commit_at - RAWFILE_HEADER_BYTES;
}

static evfollow_rc last_group_bytes(const evfollow *follower, uint64_t end, evfollow_rc mismatch, uint32_t *bytes) {
    _Alignas(8) unsigned char commit[RAWFILE_COMMIT_BYTES] = {0};
    uint64_t commit_at = end - RAWFILE_COMMIT_BYTES;
    uint32_t got = 0;
    evfollow_read_ask ask = {commit_at, commit, RAWFILE_COMMIT_BYTES, &got};
    evfollow_rc result = evfollow_read_some(follower->file.files, follower->file.name, &ask);
    if (result != EVFOLLOW_OK) return result;
    return group_bytes_of(follower, commit, commit_at, bytes) ? EVFOLLOW_OK : mismatch;
}

evfollow_rc evfollow_check_place(evfollow *follower, const evfollow_place *place, uint64_t file_size,
                                 evfollow_rc mismatch) {
    evfollow_closed closed = {0, 0};
    evfollow_span span = {follower->buffer, 0, place->offset, place->group};
    evfollow_read_ask ask;
    uint32_t want = 0;
    evfollow_rc result;
    follower->window_bytes = 0;
    if (!place_shape_valid(place, file_size)) return mismatch;
    if (place->offset == RAWFILE_HEADER_BYTES) return EVFOLLOW_OK;
    result = last_group_bytes(follower, place->offset, mismatch, &want);
    if (result != EVFOLLOW_OK) return result;
    want += RAWFILE_COMMIT_BYTES;
    span.offset -= want;
    ask = (evfollow_read_ask){span.offset, follower->buffer, want, &span.available};
    result = evfollow_read_some(follower->file.files, follower->file.name, &ask);
    if (result != EVFOLLOW_OK) return result;
    return evfollow_scan_group(follower, &span, &closed) && closed.crc == place->crc ? EVFOLLOW_OK : mismatch;
}
