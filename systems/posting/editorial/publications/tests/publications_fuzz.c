#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/publications/tests/publications_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, SEED_BYTES = 12, STORED_MAX = 10, REQUEST_MAX = 3 };

static publications_book refold_image;
static publications_book preset_image;
static publications_emitted fuzz_emitted;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t pick_u64(uint8_t selector) {
    if ((selector & 3u) == 0) return 0;
    if ((selector & 3u) == 1u) return UINT64_MAX;
    return (uint64_t)selector * 1000u;
}

static int64_t pick_time(uint8_t selector) {
    if ((selector & 3u) == 0) return INT64_MIN;
    if ((selector & 3u) == 1u) return INT64_MAX;
    return (int64_t)selector * 1000000;
}

static void apply_prelude(uint8_t selector) {
    if ((selector % 5u) == 0) return;
    memcpy(&preset_image, publications_bench_book(), sizeof preset_image);
    if ((selector % 5u) == 1u) preset_image.count = UINT32_MAX;
    if ((selector % 5u) == 2u) preset_image.count = 4096u;
    if ((selector % 5u) == 3u) preset_image.records[0].remote_id_bytes = UINT16_MAX;
    if ((selector % 5u) == 4u) preset_image.records[0].url_bytes = UINT16_MAX;
    require(publications_bench_preset(&preset_image));
}

static void fold_stored_due(const uint8_t *seed) {
    editorial_pub_due due = bench_make_due((uint32_t)(seed[1] % 6u) + 1u, (uint32_t)(seed[2] % 3u) + 1u,
                                           (uint8_t)((seed[3] % 16u) + 1u), (uint8_t)((seed[4] % 3u) + 1u));
    due.due_utc = pick_time(seed[5]);
    due.attempt = (uint16_t)(seed[6] % 110u);
    if ((seed[7] & 7u) == 0) due.pub_id[0] ^= 0x5Au;
    publications_bench_set_time(pick_time(seed[8]));
    (void)bench_fold_due(&due);
}

static void fold_stored_outcome(const editorial_pub_due *due, const uint8_t *seed, uint8_t choice) {
    if (choice == 2u) {
        editorial_pub_live live = {.live_utc = pick_time(seed[5]), .remote_id_bytes = 3, .url_bytes = 4,
                                   .channel = due->channel, .actor = (uint8_t)((seed[9] % 3u) + 1u),
                                   .confirmed = (uint8_t)(seed[10] & 1u)};
        memcpy(live.pub_id, due->pub_id, 16u);
        (void)bench_fold_live(&live, "abc", "http");
    } else if (choice == 3u) {
        editorial_pub_failed fail = {.http_status = (uint16_t)(seed[5] * 3u), .error_bytes = 3,
                                     .channel = due->channel, .outcome = (uint8_t)(seed[6] % 12u),
                                     .actor = (uint8_t)((seed[9] % 3u) + 1u), .retryable = (uint8_t)(seed[10] & 1u)};
        memcpy(fail.pub_id, due->pub_id, 16u);
        (void)bench_fold_failed(&fail, "err");
    } else if (choice == 4u) {
        editorial_pub_unknown unk = {.call_seq = pick_u64(seed[5]), .next_check_utc = pick_time(seed[6]),
                                     .http_status = (uint16_t)(seed[7] * 2u), .channel = due->channel,
                                     .reason = (uint8_t)((seed[9] % 6u) + 1u), .checks_done = (uint8_t)(seed[10] % 18u)};
        memcpy(unk.pub_id, due->pub_id, 16u);
        (void)bench_fold_unknown(&unk);
    } else {
        editorial_pub_waits_person wait = {.call_seq = pick_u64(seed[5]), .note_bytes = 4,
                                           .channel = due->channel, .reason = (uint8_t)((seed[9] % 5u) + 1u)};
        memcpy(wait.pub_id, due->pub_id, 16u);
        (void)bench_fold_wait(&wait, "note");
    }
}

static void fold_stored_record(const uint8_t *seed) {
    editorial_pub_due due = bench_make_due((uint32_t)(seed[1] % 6u) + 1u, (uint32_t)(seed[2] % 3u) + 1u,
                                           (uint8_t)((seed[3] % 16u) + 1u), (uint8_t)((seed[4] % 3u) + 1u));
    uint8_t choice = seed[0] % 6u;
    publications_bench_set_time(pick_time(seed[8]));
    if (choice == 0) {
        fold_stored_due(seed);
    } else if (choice == 1u) {
        editorial_pub_in_flight flight = {.call_seq = pick_u64(seed[5]), .deadline_utc = pick_time(seed[6]),
                                          .attempt = (uint16_t)((seed[7] % 100u) + 1u), .channel = due.channel,
                                          .actor = (uint8_t)((seed[9] % 2u) + 1u)};
        memcpy(flight.pub_id, due.pub_id, 16u);
        (void)bench_fold_in_flight(&flight);
    } else {
        fold_stored_outcome(&due, seed, choice);
    }
}

static void deliver_request(const uint8_t *seed) {
    editorial_pub_due due = bench_make_due((uint32_t)(seed[1] % 6u) + 1u, (uint32_t)(seed[2] % 3u) + 1u,
                                           (uint8_t)((seed[3] % 16u) + 1u), (uint8_t)((seed[4] % 3u) + 1u));
    publications_move move = {.time_us = pick_time(seed[5]), .actor = (uint8_t)((seed[6] % 4u))};
    uint8_t choice = seed[0] % 3u;
    if (choice == 0) {
        (void)publications_apply_due(publications_bench_book(), &move, &due, &fuzz_emitted);
    } else if (choice == 1u) {
        editorial_pub_in_flight flight = {.attempt = 1, .channel = due.channel, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM};
        memcpy(flight.pub_id, due.pub_id, 16u);
        (void)publications_apply_in_flight(publications_bench_book(), &move, &flight, &fuzz_emitted);
    } else {
        editorial_pub_live live = {.channel = due.channel, .actor = move.actor, .confirmed = seed[7] & 1u};
        publications_live_input input = {.event = &live};
        memcpy(live.pub_id, due.pub_id, 16u);
        (void)publications_apply_live(publications_bench_book(), &move, &input, &fuzz_emitted);
    }
    require(publications_count(publications_bench_book()) <= 4096u);
}

static void check_selectors(const uint8_t *seed) {
    uint8_t post_id[16];
    publications_channel_view views[4];
    publications_unknown_view unknowns[4];
    const publications_record *waits[4];
    bench_post_id(post_id, (uint32_t)(seed[1] % 6u) + 1u);
    (void)publications_by_post(publications_bench_book(), post_id, views, 4);
    (void)publications_waiting_person(publications_bench_book(), waits, 4);
    (void)publications_unknown_list(publications_bench_book(), unknowns, 4);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    require(publications_bench_open());
    if (size > 1) apply_prelude(data[1]);
    if (count > stored + REQUEST_MAX) count = stored + REQUEST_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * SEED_BYTES;
        if (index < stored) fold_stored_record(seed);
        else deliver_request(seed);
        check_selectors(seed);
    }
    if (size <= 1 || (data[1] % 5u) == 0) {
        memcpy(&refold_image, publications_bench_book(), sizeof refold_image);
        require(evtest_kit_refold(publications_bench_kit()) == EVTEST_OK);
        require(memcmp(&refold_image, publications_bench_book(), sizeof refold_image) == 0);
    }
    return 0;
}
