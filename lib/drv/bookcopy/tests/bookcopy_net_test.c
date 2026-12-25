#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"

enum {
    SMALL_BYTES = 5000,
    MEDIUM_BYTES = 69848,
    LOSSY_LIMIT_MS = 60000,
    LOSSY_PPM = 100000,
    LOSSY_SEEDS = 20,
    SHORT_WAIT_MS = 2000,
    AFTER_MS = 1000,
    REPLACED_WAIT_MS = 7000
};

static bookcopy_kit kit;
static unsigned char temp_bytes[BOOKCOPY_BOOK_BYTES];

static bool run_until_done(uint32_t limit_ms) {
    for (uint32_t step = 0; step < limit_ms; step++) {
        bookcopy_kit_step(&kit);
        if (bookcopy_sender_waiting(&kit.sender) == 0u && kit.event_count >= kit.receiver_count) return true;
    }
    return false;
}

static bool file_equals(uint32_t host, const char *name, uint32_t size, uint8_t seed) {
    size_t count = 0;
    if (bookcopy_kit_read(&kit, host, name, &count) != PORTS_KFS_OK) return false;
    return count == size && bookcopy_kit_same_bytes(kit.check_buf, size, seed);
}

static void check_exact_sizes(ctest_t *test) {
    static const uint32_t sizes[7] = {1, 3968, 3969, 63488, 63489, 69848, BOOKCOPY_BOOK_BYTES};
    static const uint64_t counts[7] = {4, 4, 5, 19, 21, 22, 319};
    for (uint32_t index = 0; index < 7u; index++) {
        CHECK(test, bookcopy_kit_init(&kit, 1, index + 1u));
        CHECK(test, bookcopy_kit_offer(&kit, sizes[index], 1, 1));
        CHECK(test, run_until_done(SHORT_WAIT_MS));
        CHECK_EQ_U64(test, kit.frames_sent, counts[index]);
        CHECK(test, file_equals(1, "keybook", sizes[index], 1));
        CHECK_EQ_U64(test, kit.event_count, 1);
    }
}

static void check_lossy_events(ctest_t *test) {
    bool seen[BOOKCOPY_KIT_MOST_RECEIVERS] = {false};
    CHECK_EQ_U64(test, kit.event_count, BOOKCOPY_KIT_MOST_RECEIVERS);
    for (uint32_t index = 0; index < BOOKCOPY_KIT_MOST_RECEIVERS; index++) {
        uint16_t machine = kit.events[index].machine;
        CHECK(test, machine >= 2u && machine <= 5u && !seen[machine - 2u]);
        if (machine >= 2u && machine <= 5u) seen[machine - 2u] = true;
        CHECK(test, file_equals(index + 1u, "keybook", MEDIUM_BYTES, 1));
    }
}

static void check_lossy_seed(ctest_t *test, uint64_t seed) {
    netsim_link bad = {.least_ms = 1, .most_ms = 40, .lost_ppm = LOSSY_PPM, .doubled_ppm = LOSSY_PPM};
    CHECK(test, bookcopy_kit_init(&kit, BOOKCOPY_KIT_MOST_RECEIVERS, seed));
    for (uint16_t peer = 1; peer <= BOOKCOPY_KIT_MOST_RECEIVERS; peer++) {
        CHECK(test, bookcopy_kit_set_link(&kit, 0, peer, &bad));
        CHECK(test, bookcopy_kit_set_link(&kit, peer, 0, &bad));
    }
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 1, 1));
    CHECK(test, run_until_done(LOSSY_LIMIT_MS));
    for (uint32_t step = 0; step < AFTER_MS; step++) bookcopy_kit_step(&kit);
    check_lossy_events(test);
}

static void t_a_new_book_is_on_the_other_machine(ctest_t *test) {
    check_exact_sizes(test);
    for (uint64_t seed = 1; seed <= LOSSY_SEEDS; seed++) {
        check_lossy_seed(test, seed);
    }
}

static void step_ms(uint32_t count) {
    for (uint32_t step = 0; step < count; step++) bookcopy_kit_step(&kit);
}

static void offer_from_fresh_sender(ctest_t *test, uint32_t size, uint8_t seed, uint64_t number) {
    CHECK(test, bookcopy_kit_open_sender(&kit));
    CHECK(test, bookcopy_kit_offer(&kit, size, seed, number));
    bookcopy_kit_reset_counts(&kit);
    step_ms(50);
}

static void t_an_older_book_never_replaces_a_newer_one(ctest_t *test) {
    size_t rec_len = 0;
    unsigned char saved_record[136];
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 5));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.number", &rec_len), PORTS_KFS_OK);
    CHECK_EQ_U64(test, rec_len, sizeof saved_record);
    memcpy(saved_record, kit.check_buf, rec_len);
    offer_from_fresh_sender(test, SMALL_BYTES, 2, 4);
    CHECK_EQ_U64(test, kit.asks_sent, 0);
    CHECK_EQ_U64(test, kit.have_count[1], 1);
    CHECK_EQ_U64(test, kit.last_have[1], 5);
    offer_from_fresh_sender(test, SMALL_BYTES, 3, 5);
    CHECK_EQ_U64(test, kit.asks_sent, 0);
    CHECK_EQ_U64(test, kit.have_count[1], 1);
    CHECK_EQ_U64(test, kit.last_have[1], 5);
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 1));
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.number", &rec_len), PORTS_KFS_OK);
    CHECK(test, rec_len == sizeof saved_record && memcmp(kit.check_buf, saved_record, rec_len) == 0);
}

static void inject_bad_last_part(ctest_t *test, const bookcopy_book *book) {
    uint32_t length = 0;
    uint32_t begin = 17u * LISTFRAME_PIECE_BYTES;
    uint32_t count = MEDIUM_BYTES - begin;
    memcpy(temp_bytes, kit.scratch + begin, count);
    temp_bytes[0] ^= 1u;
    memset(&kit.frame_work, 0, sizeof kit.frame_work);
    kit.frame_work.kind = LISTFRAME_PART;
    kit.frame_work.count = count;
    kit.frame_work.bytes = temp_bytes;
    memcpy(kit.frame_work.body.part.digest, book->digest, BOOKCOPY_DIGEST_BYTES);
    kit.frame_work.body.part.whole = MEDIUM_BYTES;
    kit.frame_work.body.part.begin = begin;
    CHECK_EQ_I64(test, listframe_write(kit.frame_bytes, &length, &kit.frame_work), LISTFRAME_OK);
    kit.wire.path = (netsim_path){0, 1};
    kit.wire.len = length;
    memcpy(kit.wire.bytes, kit.frame_bytes, length);
    CHECK_EQ_I64(test, netsim_send(&kit.net, &kit.wire, kit.now_ms), NETSIM_OK);
}

static void check_unchanged_then_arrives(ctest_t *test, uint64_t steps_before) {
    step_ms(50);
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 1));
    CHECK_EQ_U64(test, kit.have_count[1], 0);
    CHECK_EQ_U64(test, simfs_steps(&kit.disks[1]), steps_before);
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, false));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, file_equals(1, "keybook", MEDIUM_BYTES, 2));
}

static void check_half_cut_case(ctest_t *test) {
    uint64_t steps_before;
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    steps_before = simfs_steps(&kit.disks[1]);
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 2, 2));
    CHECK(test, bookcopy_kit_half(&kit, 0));
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, true));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    check_unchanged_then_arrives(test, steps_before);
}

static void check_bad_part_case(ctest_t *test) {
    bookcopy_book book = {0};
    uint64_t steps_before;
    CHECK(test, bookcopy_kit_init(&kit, 1, 2));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    steps_before = simfs_steps(&kit.disks[1]);
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, bookcopy_kit_make(&book, kit.scratch, MEDIUM_BYTES, 2));
    book.number = 2;
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 2, 2));
    CHECK(test, bookcopy_kit_half(&kit, 0));
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, true));
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, false));
    inject_bad_last_part(test, &book);
    check_unchanged_then_arrives(test, steps_before);
}

static void t_a_half_or_changed_book_never_counts(ctest_t *test) {
    check_half_cut_case(test);
    check_bad_part_case(test);
}

static void t_a_newer_book_takes_over(ctest_t *test) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 2, 2));
    CHECK(test, bookcopy_kit_half(&kit, 0));
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 3, 3));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, file_equals(1, "keybook", MEDIUM_BYTES, 3));
    CHECK(test, file_equals(1, "keybook.before", SMALL_BYTES, 1));
}

static void t_a_replaced_sender_brings_its_own_book(ctest_t *test) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 4));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 2, 5));
    CHECK(test, bookcopy_kit_half(&kit, 0));
    CHECK(test, bookcopy_kit_open_sender(&kit));
    CHECK(test, bookcopy_kit_offer(&kit, MEDIUM_BYTES, 3, 5));
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, run_until_done(REPLACED_WAIT_MS));
    CHECK_EQ_U64(test, kit.event_count, 1);
    CHECK(test, file_equals(1, "keybook", MEDIUM_BYTES, 3));
}

static void offer_skipped_books(ctest_t *test) {
    bookcopy_book book = {0};
    for (uint8_t number = 2; number <= 4u; number++) {
        CHECK(test, bookcopy_kit_make(&book, kit.scratch, SMALL_BYTES, number));
        bookcopy_kit_watch_digest(&kit, book.digest);
        CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, number, number));
        step_ms(SHORT_WAIT_MS);
    }
}

static void t_a_machine_that_was_away_gets_the_newest_only(ctest_t *test) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, true));
    offer_skipped_books(test);
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 5, 5));
    step_ms(SHORT_WAIT_MS);
    CHECK(test, bookcopy_kit_cut_both(&kit, 0, false));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 5));
    CHECK(test, file_equals(1, "keybook.before", SMALL_BYTES, 1));
    CHECK_EQ_U64(test, bookcopy_kit_watched_parts(&kit, 0, 1), 0);
    CHECK_EQ_U64(test, bookcopy_kit_watched_parts(&kit, 1, 1), 0);
    CHECK_EQ_U64(test, bookcopy_kit_watched_parts(&kit, 2, 1), 0);
    CHECK_EQ_U64(test, kit.event_count, 1);
    CHECK_EQ_U64(test, kit.events[0].number, 5);
}

CTEST_SUITE("bookcopy_net",
            {"a_new_book_is_on_the_other_machine", t_a_new_book_is_on_the_other_machine},
            {"an_older_book_never_replaces_a_newer_one", t_an_older_book_never_replaces_a_newer_one},
            {"a_half_or_changed_book_never_counts", t_a_half_or_changed_book_never_counts},
            {"a_newer_book_takes_over", t_a_newer_book_takes_over},
            {"a_replaced_sender_brings_its_own_book", t_a_replaced_sender_brings_its_own_book},
            {"a_machine_that_was_away_gets_the_newest_only", t_a_machine_that_was_away_gets_the_newest_only})
