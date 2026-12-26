#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"

enum { SMALL_BYTES = 5000, SHORT_WAIT_MS = 2000, DIE_STEPS = 18, FSYNC_FAULTS = 8, RENAME_FAULTS = 4 };

static bookcopy_kit kit;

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

static void step_ms(uint32_t count) {
    for (uint32_t step = 0; step < count; step++) bookcopy_kit_step(&kit);
}

static void check_no_next(ctest_t *test) {
    size_t count = 0;
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.next", &count), PORTS_KFS_E_NOT_FOUND);
}

static void check_old_book_alone(ctest_t *test) {
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 1));
    check_no_next(test);
}

static void check_before_file(ctest_t *test, uint32_t kill_step) {
    size_t count = 0;
    if (kill_step >= 8u) {
        CHECK(test, file_equals(1, "keybook.before", SMALL_BYTES, 1));
    } else {
        CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.before", &count), PORTS_KFS_E_NOT_FOUND);
    }
}

static void check_after_revive(ctest_t *test, uint32_t kill_step) {
    uint64_t parts_before = kit.parts_sent;
    if (kill_step <= 15u) {
        CHECK_EQ_U64(test, kit.receivers[0].held.number, 1);
        CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 1));
        CHECK(test, run_until_done(SHORT_WAIT_MS));
        CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 2));
        CHECK_EQ_U64(test, kit.event_count, 1);
        return;
    }
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 2);
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 2));
    if (kill_step >= 17u) {
        CHECK(test, bookcopy_kit_open_sender(&kit));
        CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 2, 2));
        bookcopy_kit_reset_counts(&kit);
        parts_before = kit.parts_sent;
    }
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK_EQ_U64(test, kit.parts_sent, parts_before);
    CHECK_EQ_U64(test, kit.event_count, 1);
}

static void t_have_is_said_only_after_the_sync(ctest_t *test) {
    for (uint32_t kill_step = 1; kill_step <= DIE_STEPS; kill_step++) {
        CHECK(test, bookcopy_kit_init(&kit, 1, kill_step));
        CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
        CHECK(test, run_until_done(SHORT_WAIT_MS));
        bookcopy_kit_reset_counts(&kit);
        CHECK(test, simfs_fault(&kit.disks[1], &(simfs_fault_t){SIMFS_FAULT_DIE, kill_step}));
        CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 2, 2));
        step_ms(60);
        CHECK_EQ_U64(test, kit.have_count[1], kill_step >= 17u ? 1u : 0u);
        CHECK_EQ_U64(test, kit.event_count, kill_step >= 17u ? 1u : 0u);
        CHECK(test, bookcopy_kit_revive(&kit, 0));
        check_no_next(test);
        check_before_file(test, kill_step);
        check_after_revive(test, kill_step);
    }
}

static void check_disk_fault(ctest_t *test, simfs_fault_t fault) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, simfs_fault(&kit.disks[1], &fault));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 2, 2));
    step_ms(100);
    CHECK_EQ_U64(test, kit.have_count[1], 0);
    CHECK_EQ_U64(test, kit.event_count, 0);
    check_old_book_alone(test);
    CHECK(test, simfs_fault(&kit.disks[1], &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 2));
    CHECK_EQ_U64(test, kit.event_count, 1);
}

static void check_no_space(ctest_t *test) {
    uint64_t room = 0;
    CHECK(test, bookcopy_kit_init(&kit, 1, 9));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK_EQ_I64(test, simfs_free_bytes(&kit.disks[1], &room), PORTS_KFS_OK);
    CHECK(test, simfs_fault(&kit.disks[1], &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, BOOKCOPY_KIT_DISK_LIMIT - room}));
    bookcopy_kit_reset_counts(&kit);
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 2, 2));
    step_ms(100);
    CHECK_EQ_U64(test, kit.have_count[1], 0);
    check_old_book_alone(test);
    CHECK(test, simfs_fault(&kit.disks[1], &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 2));
}

static void t_a_failing_disk_is_no_have(ctest_t *test) {
    for (uint32_t step = 1; step <= FSYNC_FAULTS; step++) {
        check_disk_fault(test, (simfs_fault_t){SIMFS_FAULT_FSYNC_IO, step});
    }
    for (uint32_t step = 1; step <= RENAME_FAULTS; step++) {
        check_disk_fault(test, (simfs_fault_t){SIMFS_FAULT_RENAME_IO, step});
    }
    check_no_space(test);
}

static void t_a_book_that_reads_back_changed_is_not_stored(ctest_t *test) {
    bookcopy_receiver *receiver = &kit.receivers[0];
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 1, 1));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK(test, bookcopy_kit_make(&receiver->coming, receiver->bytes, SMALL_BYTES, 2));
    receiver->coming.number = 2;
    receiver->bytes[0] ^= 1u;
    CHECK(test, !bookcopy_store(receiver));
    CHECK_EQ_U64(test, receiver->held.number, 1);
    check_old_book_alone(test);
    receiver->bytes[0] ^= 1u;
    CHECK(test, bookcopy_store(receiver));
    CHECK(test, file_equals(1, "keybook", SMALL_BYTES, 2));
}

CTEST_SUITE("bookcopy_death",
            {"have_is_said_only_after_the_sync", t_have_is_said_only_after_the_sync},
            {"a_failing_disk_is_no_have", t_a_failing_disk_is_no_have},
            {"a_book_that_reads_back_changed_is_not_stored", t_a_book_that_reads_back_changed_is_not_stored})
