#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/rt/evfollow/src/evfollow_internal.h"

typedef struct read_state {
    evfollow *follower;
    const evfollow_place *stop;
    evfollow_visit visit;
    uint64_t *groups_read;
    uint64_t file_size;
} read_state;

static evfollow_span held_span(const evfollow *follower) {
    uint32_t used = core_at_most_u32(follower->place.offset - follower->window_at, follower->window_bytes);
    evfollow_span span = {follower->buffer + used, follower->window_bytes - used, follower->place.offset,
                          follower->place.group + 1u};
    return span;
}

static bool tail_has_commit_frame(const evfollow *follower) {
    evfollow_span span = held_span(follower);
    rawfile_record record;
    uint32_t position;
    for (position = 0; position + RAWFILE_COMMIT_BYTES <= span.available; position += EVFOLLOW_ALIGN) {
        if (!rawfile_parse(span.bytes + position, span.available - position, span.offset + position, &record)) continue;
        if (record.type == RAWFILE_COMMIT && evfollow_commit_of(&record).file_value == follower->file.value) {
            return true;
        }
    }
    return false;
}

static evfollow_rc stop_shape(const evfollow *follower, const evfollow_place *stop) {
    if (stop->offset < follower->place.offset) return EVFOLLOW_PLACE;
    if (stop->offset == follower->place.offset) {
        return evfollow_same_place(&follower->place, stop) ? EVFOLLOW_STOPPED : EVFOLLOW_PLACE;
    }
    if (stop->offset % EVFOLLOW_ALIGN != 0 || stop->group <= follower->place.group) return EVFOLLOW_PLACE;
    if (stop->offset - follower->place.offset < RAWFILE_COMMIT_BYTES) return EVFOLLOW_PLACE;
    return EVFOLLOW_OK;
}

static evfollow_rc check_stop_for_group(const evfollow_place *next_place, const evfollow_place *stop) {
    if (stop == NULL) return EVFOLLOW_OK;
    if (next_place->offset > stop->offset) return EVFOLLOW_PLACE;
    if (next_place->offset == stop->offset && !evfollow_same_place(next_place, stop)) return EVFOLLOW_PLACE;
    return EVFOLLOW_OK;
}

static evfollow_rc deliver_records(read_state *state, uint32_t group_length) {
    evfollow *follower = state->follower;
    const unsigned char *bytes = held_span(follower).bytes;
    rawfile_record record;
    uint32_t position = 0;
    while (position < group_length) {
        if (!rawfile_parse(bytes + position, group_length - position, follower->place.offset + position, &record)) {
            return EVFOLLOW_CORRUPT;
        }
        record.group = follower->place.offset;
        if (!state->visit.ops->call(state->visit.context, &record)) {
            evfollow_close(follower);
            return EVFOLLOW_REFUSED;
        }
        position += record.size;
    }
    return EVFOLLOW_OK;
}

static evfollow_rc visit_group(read_state *state, const evfollow_closed *closed) {
    evfollow *follower = state->follower;
    evfollow_place next_place = {follower->place.offset + closed->bytes + RAWFILE_COMMIT_BYTES,
                                 follower->place.group + 1u, closed->crc};
    evfollow_rc result = check_stop_for_group(&next_place, state->stop);
    if (result != EVFOLLOW_OK) return result;
    follower->file.synced_end = next_place.offset;
    result = deliver_records(state, closed->bytes);
    if (result != EVFOLLOW_OK) return result;
    follower->place = next_place;
    follower->file.next_group = next_place.group == UINT64_MAX ? UINT64_MAX : next_place.group + 1u;
    if (state->groups_read != NULL) *state->groups_read += 1u;
    if (state->stop != NULL && evfollow_same_place(&follower->place, state->stop)) return EVFOLLOW_STOPPED;
    return EVFOLLOW_OK;
}

static evfollow_rc deliver_held(read_state *state, bool *delivered) {
    evfollow_rc result = EVFOLLOW_OK;
    evfollow_closed closed = {0, 0};
    evfollow_span span = held_span(state->follower);
    while (result == EVFOLLOW_OK && evfollow_scan_group(state->follower, &span, &closed)) {
        result = visit_group(state, &closed);
        span = held_span(state->follower);
        *delivered = true;
    }
    return result;
}

static uint32_t window_limit(const evfollow *follower) {
    return follower->file.group_max + RAWFILE_COMMIT_BYTES;
}

static uint64_t bytes_left(const read_state *state) {
    return state->file_size - state->follower->place.offset;
}

static evfollow_rc fill_window(read_state *state, bool *short_read) {
    evfollow *follower = state->follower;
    uint64_t left = bytes_left(state);
    uint32_t limit = window_limit(follower);
    uint32_t want = left < limit ? left & UINT32_MAX : limit;
    uint32_t got = 0;
    evfollow_read_ask ask = {follower->place.offset, follower->buffer, want, &got};
    evfollow_rc result = evfollow_read_some(follower->file.files, follower->file.name, &ask);
    follower->window_at = follower->place.offset;
    follower->window_bytes = got;
    *short_read = got < want;
    return result;
}

static evfollow_rc look_again(read_state *state) {
    evfollow *follower = state->follower;
    uint64_t size = 0;
    evfollow_rc result = evfollow_probe_size(follower->file.files, follower->file.name, &size);
    if (result != EVFOLLOW_OK) return result;
    if (size < state->file_size) state->file_size = size;
    return evfollow_check_place(follower, &follower->place, size, EVFOLLOW_TAKEN_BACK);
}

static evfollow_rc tail_verdict(const read_state *state, bool short_read) {
    if (short_read) return EVFOLLOW_NONE;
    if (bytes_left(state) > window_limit(state->follower)) return EVFOLLOW_CORRUPT;
    return tail_has_commit_frame(state->follower) ? EVFOLLOW_CORRUPT : EVFOLLOW_NONE;
}

static evfollow_rc read_window(read_state *state) {
    bool short_read = false;
    bool delivered = false;
    evfollow_rc result;
    if (bytes_left(state) == 0) return EVFOLLOW_NONE;
    result = fill_window(state, &short_read);
    if (result == EVFOLLOW_OK) result = deliver_held(state, &delivered);
    if (result != EVFOLLOW_OK) return result;
    if (!delivered) return tail_verdict(state, short_read);
    return bytes_left(state) == 0 ? EVFOLLOW_NONE : look_again(state);
}

static evfollow_rc begin_read(read_state *state) {
    evfollow_rc result;
    if (state->follower == NULL || state->visit.ops == NULL || state->visit.ops->call == NULL) return EVFOLLOW_ARG;
    if (!state->follower->open) return EVFOLLOW_CLOSED;
    result = look_again(state);
    if (result != EVFOLLOW_OK || state->stop == NULL) return result;
    return stop_shape(state->follower, state->stop);
}

evfollow_rc evfollow_read(evfollow *follower, const evfollow_place *stop, evfollow_visit visit, uint64_t *groups_read) {
    read_state state = {follower, stop, visit, groups_read, UINT64_MAX};
    evfollow_rc result;
    if (groups_read != NULL) *groups_read = 0;
    result = begin_read(&state);
    while (result == EVFOLLOW_OK) result = read_window(&state);
    return result;
}

evfollow_rc evfollow_resolve(const evfollow *follower, rawfile_record *record, unsigned char *window,
                             uint32_t window_cap) {
    rawfile_rc result;
    if (follower == NULL || record == NULL) return EVFOLLOW_ARG;
    if (!follower->open) return EVFOLLOW_CLOSED;
    result = rawfile_resolve(&follower->file, record, window, window_cap);
    if (result == RAWFILE_OK) return EVFOLLOW_OK;
    if (result == RAWFILE_ARG) return EVFOLLOW_ARG;
    if (result == RAWFILE_CLOSED) return EVFOLLOW_CLOSED;
    if (result == RAWFILE_CORRUPT) return EVFOLLOW_CORRUPT;
    return EVFOLLOW_IO;
}
