#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/attemptfile/src/attemptfile_rules.h"

bool attemptfile_key_valid(const attemptfile_key *key) {
    return key->seq != 0u && key->cluster != 0u && key->epoch != 0u;
}

static bool attemptfile_same_epoch(const attemptfile_key *left, const attemptfile_key *right) {
    return left->cluster == right->cluster && left->epoch == right->epoch;
}

static bool attemptfile_unused(const attemptfile_closed *closed) {
    return closed->floor.seq == 0u && closed->floor.cluster == 0u && closed->floor.epoch == 0u && closed->count == 0u;
}

static uint64_t attemptfile_place(const attemptfile_closed *closed, uint64_t seq) {
    uint64_t place = 0;
    while (place < closed->count && closed->seqs[place] < seq) {
        place++;
    }
    return place;
}

static bool attemptfile_ordered(const attemptfile_closed *closed) {
    uint64_t before = closed->floor.seq;
    for (uint64_t place = 0; place < ATTEMPTFILE_CLOSED_KEYS; place++) {
        uint64_t seq = closed->seqs[place];
        if (place < closed->count ? seq <= before : seq != 0u) {
            return false;
        }
        before = seq;
    }
    return true;
}

bool attemptfile_closed_valid(const attemptfile_closed *closed) {
    if (closed->count > ATTEMPTFILE_CLOSED_KEYS || !attemptfile_ordered(closed)) {
        return false;
    }
    return attemptfile_unused(closed) || (closed->floor.cluster != 0u && closed->floor.epoch != 0u && closed->count != 0u);
}

bool attemptfile_is_closed(const attemptfile_closed *closed, const attemptfile_key *key) {
    uint64_t place;
    if (!attemptfile_key_valid(key) || !attemptfile_same_epoch(&closed->floor, key)) {
        return false;
    }
    place = attemptfile_place(closed, key->seq);
    return key->seq <= closed->floor.seq || (place < closed->count && closed->seqs[place] == key->seq);
}

static void attemptfile_insert(attemptfile_closed *closed, uint64_t seq) {
    uint64_t place = attemptfile_place(closed, seq);
    memmove(&closed->seqs[place + 1u], &closed->seqs[place], (size_t)(closed->count - place) * sizeof closed->seqs[0]);
    closed->seqs[place] = seq;
    closed->count++;
}

static void attemptfile_raise_floor(attemptfile_closed *closed) {
    closed->floor.seq = closed->seqs[0];
    closed->count--;
    memmove(&closed->seqs[0], &closed->seqs[1], (size_t)closed->count * sizeof closed->seqs[0]);
}

bool attemptfile_close(attemptfile_closed *closed, const attemptfile_key *key) {
    if (!attemptfile_key_valid(key) || !(attemptfile_unused(closed) || attemptfile_same_epoch(&closed->floor, key))) {
        return false;
    }
    if (attemptfile_is_closed(closed, key)) {
        return true;
    }
    closed->floor.cluster = key->cluster;
    closed->floor.epoch = key->epoch;
    if (closed->count == ATTEMPTFILE_CLOSED_KEYS && key->seq < closed->seqs[0]) {
        closed->floor.seq = key->seq;
        return true;
    }
    if (closed->count == ATTEMPTFILE_CLOSED_KEYS) {
        attemptfile_raise_floor(closed);
    }
    attemptfile_insert(closed, key->seq);
    return true;
}
