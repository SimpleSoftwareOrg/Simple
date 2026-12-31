#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/tailcopy/tests/tailcopy_kit.h"

enum {
    DEATH_SET = TAILCOPY_KIT_SET_BASE,
    DEATH_COPIES = TAILCOPY_KIT_COPIES,
    DEATH_TWO = (1u << 1) | (1u << 2),
    DEATH_ROW_BYTES = 256,
    DEATH_CHUNK_ROWS = 256,
    DEATH_PIECE = 3584
};

static tailcopy_kit_world world;
static unsigned char death_bad_row[DEATH_ROW_BYTES];
static unsigned char death_good_row[DEATH_ROW_BYTES];
static unsigned char death_piece[DEATH_PIECE];
static listframe death_frame;

static core_str_t cstr(const char *text) {
    return core_str_from_cstr(text);
}

static void setup_death(void) {
    tailcopy_kit_reset(&world, DEATH_TWO);
    tailcopy_kit_connect_all(&world);
    (void)tailcopy_into(&world.copies[0], 2u);
    (void)tailcopy_kit_put(&world.disks[0], DEATH_SET, cstr("d"), (tailcopy_kit_blob){"dropme\n", 7u});
    (void)tailcopy_kit_put(&world.disks[0], DEATH_SET, cstr("keep"), (tailcopy_kit_blob){"stayme\n", 7u});
    (void)tailcopy_follow(&world.copies[0], 0u, cstr("d"));
    (void)tailcopy_follow(&world.copies[0], 0u, cstr("keep"));
    tailcopy_kit_pass(&world, 2500u);
    world.disks[0].steps = 0;
    world.disks[1].steps = 0;
}

static bool finish_death(uint32_t mach, tailcopy_rc first) {
    uint32_t idx = mach - 1u;
    tailcopy_kit_revive(&world.disks[idx]);
    (void)simfs_revive(&world.books[idx]);
    if (tailcopy_kit_start(&world, mach) != TAILCOPY_OK) return false;
    tailcopy_kit_connect_all(&world);
    if (first != TAILCOPY_OK) (void)tailcopy_drop(&world.copies[0], cstr("sessions/1/d"), world.now_ms);
    tailcopy_kit_pass(&world, 10000u);
    if (tailcopy_kit_has(&world.disks[0], DEATH_SET, cstr("d"))) return false;
    if (tailcopy_kit_has(&world.disks[1], DEATH_COPIES, cstr("sessions/1/d~1"))) return false;
    if (!tailcopy_kit_equal(&world.disks[0], DEATH_SET, cstr("keep"), (tailcopy_kit_blob){"stayme\n", 7u})) return false;
    if (!tailcopy_kit_equal(&world.disks[1], DEATH_COPIES, cstr("sessions/1/keep~1"), (tailcopy_kit_blob){"stayme\n", 7u})) return false;
    return tailcopy_kit_count_told(&world, 1u, TAILCOPY_SAYS_DROPPED) >= 1u ||
           tailcopy_drop(&world.copies[0], cstr("sessions/1/d"), world.now_ms) == TAILCOPY_DROPPED;
}

static ports_kfs_ops_t end_ops;
static ports_kfs_t end_inner;
static uint32_t end_mach;

static ports_kfs_err_t end_append(void *ctx, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_err_t err;
    err = world.disks[end_mach - 1u].dead ? PORTS_KFS_E_IO : end_inner.ops->append_sync(ctx, name, bytes, count);
    if (err != PORTS_KFS_OK) {
        world.disks[end_mach - 1u].dead = true;
        tailcopy_kit_cut(&world, 1u, 2u, true);
    }
    return err;
}

static void end_wrap(uint32_t mach) {
    end_mach = mach;
    end_inner = simfs_port(&world.books[mach - 1u]);
    end_ops = *end_inner.ops;
    end_ops.append_sync = end_append;
    world.copies[mach - 1u].config.book.ops = &end_ops;
}

static void run_case(ctest_t *test, uint32_t mach, bool book, uint64_t step) {
    tailcopy_rc first;
    setup_death();
    if (book) {
        (void)simfs_fault(&world.books[mach - 1u], &(simfs_fault_t){.kind = SIMFS_FAULT_CRASH, .arg = step});
    } else {
        world.disks[mach - 1u].die_at = step;
    }
    end_wrap(mach);
    first = tailcopy_drop(&world.copies[0], cstr("sessions/1/d"), world.now_ms);
    tailcopy_kit_pass(&world, 1000u);
    tailcopy_kit_cut(&world, 1u, 2u, false);
    CHECK(test, finish_death(mach, first));
}

static void t_a_drop_survives_an_end_at_every_file_step(ctest_t *test) {
    for (uint64_t step = 1u; step <= 9u; step++) run_case(test, 1u, true, step);
    for (uint64_t step = 1u; step <= 2u; step++) run_case(test, 1u, false, step);
    for (uint64_t step = 1u; step <= 5u; step++) run_case(test, 2u, true, step);
    for (uint64_t step = 1u; step <= 2u; step++) run_case(test, 2u, false, step);
}

static void fill_book_255(void) {
    char name[32];
    tailcopy_kit_reset(&world, DEATH_TWO);
    for (uint32_t idx = 0; idx < DEATH_CHUNK_ROWS - 1u; idx++) {
        int len = snprintf(name, sizeof name, "sessions/1/b%u", idx);
        (void)tailcopy_drop(&world.copies[0], (core_str_t){name, (size_t)len}, world.now_ms);
    }
    memset(death_bad_row, 0xaa, sizeof death_bad_row);
}

static void t_a_torn_last_row_at_chunk_edge_truncates(ctest_t *test) {
    ports_kfs_t book;
    unsigned char probe = 0;
    size_t got = 0;
    fill_book_255();
    book = simfs_port(&world.books[0]);
    CHECK_EQ_I64(test, book.ops->read_at(book.ctx, cstr("drops"), (ports_kfs_window_t){0u, death_good_row, DEATH_ROW_BYTES}, &got), PORTS_KFS_OK);
    CHECK_EQ_U64(test, got, DEATH_ROW_BYTES);
    CHECK_EQ_I64(test, book.ops->append_sync(book.ctx, cstr("drops"), death_bad_row, DEATH_ROW_BYTES), PORTS_KFS_OK);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_OK);
    CHECK_EQ_I64(test, book.ops->read_at(book.ctx, cstr("drops"), (ports_kfs_window_t){TAILCOPY_WORK_BYTES - DEATH_ROW_BYTES, &probe, 1u}, &got), PORTS_KFS_OK);
    CHECK_EQ_U64(test, got, 0u);
    CHECK_EQ_I64(test, tailcopy_follow(&world.copies[0], 0u, cstr("b254")), TAILCOPY_DROPPED);
    CHECK_EQ_I64(test, book.ops->append_sync(book.ctx, cstr("drops"), death_bad_row, DEATH_ROW_BYTES), PORTS_KFS_OK);
    CHECK_EQ_I64(test, book.ops->append_sync(book.ctx, cstr("drops"), death_good_row, DEATH_ROW_BYTES), PORTS_KFS_OK);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 1u), TAILCOPY_DAMAGED);
}

static void start_with_two_unsynced(ctest_t *test) {
    tailcopy_kit_reset(&world, DEATH_TWO);
    memset(death_piece, 'x', sizeof death_piece);
    death_piece[DEATH_PIECE - 1] = '\n';
    death_frame = (listframe){.kind = LISTFRAME_TAIL, .name = cstr("sessions/1/u"), .bytes = death_piece, .count = DEATH_PIECE,
                              .body = {.tail = {.generation = 1u, .whole = DEATH_PIECE}}};
    tailcopy_frame(&world.copies[1], 1u, &death_frame, world.now_ms);
    death_frame.count = 100u;
    death_frame.body.tail.generation = 2u;
    death_frame.body.tail.whole = 100u;
    tailcopy_frame(&world.copies[1], 1u, &death_frame, world.now_ms);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
}

static void check_older_offered(ctest_t *test) {
    tailcopy_reading reading = {0};
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/u"), &reading), TAILCOPY_OK);
    CHECK_EQ_U64(test, reading.generation, 1u);
    CHECK_EQ_U64(test, reading.bytes, DEATH_PIECE);
    CHECK_EQ_U64(test, reading.whole, DEATH_PIECE);
}

static void t_an_older_generation_is_synced_after_a_start(ctest_t *test) {
    start_with_two_unsynced(test);
    check_older_offered(test);
    tailcopy_kit_revive(&world.disks[1]);
    CHECK_EQ_I64(test, tailcopy_kit_start(&world, 2u), TAILCOPY_OK);
    check_older_offered(test);
}

static int64_t older_sync_fails(void *context, const tailcopy_spot *spot, bool fresh) {
    return core_str_eq(spot->path, cstr("sessions/1/u~1")) ? -EIO : tailcopy_kit_sys.sync(context, spot, fresh);
}

static void t_an_older_generation_that_does_not_sync_is_not_offered(ctest_t *test) {
    static tailcopy_sys bad_sys;
    tailcopy_reading reading = {0};
    start_with_two_unsynced(test);
    bad_sys = tailcopy_kit_sys;
    bad_sys.sync = older_sync_fails;
    world.copies[1].config.sys = &bad_sys;
    CHECK_EQ_I64(test, tailcopy_whole(&world.copies[1], cstr("sessions/1/u"), &reading), TAILCOPY_NO_SUCH);
    world.copies[1].config.sys = &tailcopy_kit_sys;
    check_older_offered(test);
}

CTEST_SUITE("tailcopy_death",
            {"an_older_generation_is_synced_after_a_start", t_an_older_generation_is_synced_after_a_start},
            {"an_older_generation_that_does_not_sync_is_not_offered", t_an_older_generation_that_does_not_sync_is_not_offered},
            {"a_drop_survives_an_end_at_every_file_step", t_a_drop_survives_an_end_at_every_file_step},
            {"a_torn_last_row_at_chunk_edge_truncates", t_a_torn_last_row_at_chunk_edge_truncates})
