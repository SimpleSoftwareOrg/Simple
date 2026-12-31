#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"

enum {
    SMALL_BYTES = 5000,
    DISK_ROOM = 200000,
    DISK_LIMIT = 100000,
    BOOKS = 3,
    HELD = 0,
    LOST = 1,
    LATER = 2,
    LOST_MACHINE = 2,
    OTHER_MACHINE = 3,
    STRANGE_MACHINE = 9,
    MACHINES = 10
};

static bookcopy_receiver receiver;
static simfs_t disk;
static _Alignas(16) unsigned char storage[DISK_ROOM];
static bookcopy_book books[BOOKS];
static unsigned char contents[BOOKS][SMALL_BYTES];
static unsigned char on_disk[SMALL_BYTES];
static unsigned char waiting[LISTFRAME_MOST_BYTES];
static uint32_t waiting_length;
static uint16_t waiting_from;
static listframe work;
static uint32_t asks_to[MACHINES];
static uint32_t haves_to[MACHINES];
static bookcopy_book last_have;

static bool lost_send(void *context, uint16_t machine, const unsigned char *frame, uint32_t length) {
    bookcopy_book seen = {0};
    (void)context;
    if (machine >= MACHINES) return false;
    if (bookcopy_wire_read(frame, length, &seen) == BOOKCOPY_HAVE) {
        haves_to[machine]++;
        last_have = seen;
    }
    if (listframe_read(frame, length, &work) == LISTFRAME_OK && work.kind == LISTFRAME_ASK) asks_to[machine]++;
    return true;
}

static uint32_t lost_take(void *context, uint16_t *machine, unsigned char frame[LISTFRAME_MOST_BYTES]) {
    uint32_t length = waiting_length;
    (void)context;
    if (length == 0u) return 0;
    *machine = waiting_from;
    memcpy(frame, waiting, length);
    waiting_length = 0;
    return length;
}

static void give_offer(uint16_t machine, uint32_t which, uint64_t now_ms) {
    waiting_from = machine;
    waiting_length = bookcopy_wire_write(waiting, BOOKCOPY_OFFER, &books[which]);
    bookcopy_receiver_turn(&receiver, now_ms);
}

static void give_part(ctest_t *test, uint32_t which, uint32_t piece, uint64_t now_ms) {
    uint32_t begin = piece * LISTFRAME_PIECE_BYTES;
    uint32_t left = SMALL_BYTES - begin;
    memset(&work, 0, sizeof work);
    work.kind = LISTFRAME_PART;
    work.count = left < LISTFRAME_PIECE_BYTES ? left : LISTFRAME_PIECE_BYTES;
    work.bytes = contents[which] + begin;
    memcpy(work.body.part.digest, books[which].digest, BOOKCOPY_DIGEST_BYTES);
    work.body.part.whole = SMALL_BYTES;
    work.body.part.begin = begin;
    CHECK_EQ_I64(test, listframe_write(waiting, &waiting_length, &work), LISTFRAME_OK);
    bookcopy_receiver_turn(&receiver, now_ms);
}

static void forget_counts(void) {
    memset(asks_to, 0, sizeof asks_to);
    memset(haves_to, 0, sizeof haves_to);
    memset(&last_have, 0, sizeof last_have);
}

static void make_books(ctest_t *test, uint64_t later_number) {
    static const uint8_t seeds[BOOKS] = {1, 2, 3};
    for (uint32_t which = 0; which < BOOKS; which++) {
        CHECK(test, bookcopy_kit_make(&books[which], contents[which], SMALL_BYTES, seeds[which]));
    }
    books[HELD].number = 3;
    books[LOST].number = 5;
    books[LATER].number = later_number;
}

static const bookcopy_line_ops lost_line_ops = {.send = lost_send, .take = lost_take};

static void start_with_held(ctest_t *test, uint64_t later_number) {
    bookcopy_config config = {
        .files = simfs_port(&disk),
        .name = core_str_from_cstr("keybook"),
        .line = {NULL, &lost_line_ops},
        .machines = {LOST_MACHINE, OTHER_MACHINE},
        .machine_count = 2u,
    };
    make_books(test, later_number);
    waiting_length = 0;
    CHECK(test, simfs_init(&disk, (simfs_storage){storage, sizeof storage}, 8, DISK_LIMIT));
    CHECK(test, bookcopy_receiver_open(&receiver, &config));
    give_offer(LOST_MACHINE, HELD, 0);
    give_part(test, HELD, 0, 0);
    give_part(test, HELD, 1, 0);
    CHECK_EQ_U64(test, receiver.held.number, 3);
    forget_counts();
}

static bool collects_only(uint32_t which) {
    return receiver.collects && bookcopy_same_book(&receiver.coming, &books[which]);
}

static bool disk_has(uint32_t which) {
    size_t count = 0;
    ports_kfs_t files = simfs_port(&disk);
    if (files.ops->read_all(files.ctx, core_str_from_cstr("keybook"), (ports_room_t){on_disk, sizeof on_disk}, &count) != PORTS_KFS_OK) {
        return false;
    }
    return count == SMALL_BYTES && memcmp(on_disk, contents[which], SMALL_BYTES) == 0;
}

static void check_give_way(ctest_t *test, uint64_t later_number) {
    start_with_held(test, later_number);
    give_offer(LOST_MACHINE, LOST, 1000);
    for (uint64_t now_ms = 2000; now_ms < 6000; now_ms += 1000) give_offer(OTHER_MACHINE, LATER, now_ms);
    give_offer(OTHER_MACHINE, LATER, 5999);
    CHECK(test, collects_only(LOST));
    CHECK_EQ_U64(test, asks_to[OTHER_MACHINE], 0);
    forget_counts();
    bookcopy_receiver_turn(&receiver, 6000);
    CHECK(test, !receiver.collects);
    bookcopy_receiver_turn(&receiver, 6500);
    CHECK_EQ_U64(test, asks_to[LOST_MACHINE], 0);
    give_offer(OTHER_MACHINE, LATER, 7000);
    CHECK(test, collects_only(LATER));
    CHECK_EQ_U64(test, asks_to[OTHER_MACHINE], 1);
    give_part(test, LATER, 0, 7001);
    give_part(test, LATER, 1, 7002);
    CHECK_EQ_U64(test, haves_to[OTHER_MACHINE], 1);
    CHECK(test, bookcopy_same_book(&last_have, &books[LATER]));
    CHECK(test, disk_has(LATER));
}

static void t_a_silent_source_gives_way_to_another_book(ctest_t *test) {
    check_give_way(test, 5);
    check_give_way(test, 4);
}

static void t_only_a_new_part_keeps_a_source(ctest_t *test) {
    start_with_held(test, 5);
    give_offer(LOST_MACHINE, LOST, 1000);
    give_part(test, LOST, 0, 5000);
    give_part(test, LOST, 0, 9000);
    give_offer(LOST_MACHINE, LOST, 9500);
    give_offer(OTHER_MACHINE, LATER, 9999);
    CHECK(test, collects_only(LOST));
    bookcopy_receiver_turn(&receiver, 10000);
    CHECK(test, !receiver.collects);
}

static void t_a_part_that_waited_still_counts(ctest_t *test) {
    start_with_held(test, 5);
    give_offer(LOST_MACHINE, LOST, 1000);
    give_part(test, LOST, 0, 1001);
    give_part(test, LOST, 0, 1002);
    CHECK_EQ_U64(test, receiver.missing, 1);
    give_part(test, LOST, 1, 20000);
    CHECK_EQ_U64(test, haves_to[LOST_MACHINE], 1);
    CHECK(test, disk_has(LOST));
}

static void t_a_machine_that_is_not_listed_is_not_asked(ctest_t *test) {
    start_with_held(test, 5);
    give_offer(STRANGE_MACHINE, LOST, 1000);
    CHECK(test, !receiver.collects);
    give_offer(STRANGE_MACHINE, HELD, 1001);
    CHECK_EQ_U64(test, asks_to[STRANGE_MACHINE], 0);
    CHECK_EQ_U64(test, haves_to[STRANGE_MACHINE], 0);
}

CTEST_SUITE("bookcopy_lost",
            {"a_silent_source_gives_way_to_another_book", t_a_silent_source_gives_way_to_another_book},
            {"only_a_new_part_keeps_a_source", t_only_a_new_part_keeps_a_source},
            {"a_part_that_waited_still_counts", t_a_part_that_waited_still_counts},
            {"a_machine_that_is_not_listed_is_not_asked", t_a_machine_that_is_not_listed_is_not_asked})
