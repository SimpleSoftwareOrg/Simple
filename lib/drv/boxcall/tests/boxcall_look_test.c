#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxcall/boxcall.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { OWNER = 0700, PATH_BYTES = 512, MODE = 0600, NEVER_HAPPENS = 1000, NEWER = 300, LIFE_CALLS = 6 };

typedef struct kit {
    posix_fs_t plain;
    posix_fs_t watched;
    boxcall call;
    bool taken;
    bool mine;
    bool broken_lock;
    uint32_t calls;
    uint32_t life_at;
    uint32_t bad_name;
    uint32_t removals;
    uint32_t bad_removal;
    char ran[64];
} kit;

static posix_fs_sys_t quick;
static posix_fs_sys_t watching;
static kit box;
static const attemptfile_key key7 = {7, 1, 1};

static ports_kfs_err_t put(const char *name, const void *bytes, size_t count) {
    ports_kfs_t disk = posix_fs_port(&box.plain);
    return disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, MODE);
}

static bool there(const char *name) {
    size_t count = 0;
    ports_kfs_t disk = posix_fs_port(&box.plain);
    return disk.ops->read_all(disk.ctx, core_str_from_cstr(name), (ports_room_t){NULL, 0}, &count) != PORTS_KFS_E_NOT_FOUND;
}

static void put_started(const attemptfile_key *key) {
    attemptfile_started started = {*key, 5};
    uint8_t bytes[ATTEMPTFILE_STARTED_BYTES];
    (void)attemptfile_started_write(bytes, &started);
    (void)put("c1-e1-a7.started", bytes, sizeof bytes);
}

static void put_end(const attemptfile_key *key) {
    attemptfile_end end = {.key = *key, .cause = ATTEMPTFILE_CAUSE_EXIT, .code = 9};
    uint8_t bytes[ATTEMPTFILE_END_BYTES];
    (void)attemptfile_end_write(bytes, &end);
    (void)put("c1-e1-a7.end", bytes, sizeof bytes);
}

static void put_closed(uint64_t from, uint64_t count) {
    static attemptfile_closed closed;
    static uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES];
    memset(&closed, 0, sizeof closed);
    for (uint64_t seq = from; seq < from + count; seq++) {
        attemptfile_key key = {seq, 1, 1};
        (void)attemptfile_close(&closed, &key);
    }
    (void)attemptfile_closed_write(bytes, &closed);
    (void)put("closed", bytes, sizeof bytes);
}

static void step(void) {
    box.calls++;
    if (box.calls == box.life_at) {
        put_started(&key7);
        put_end(&key7);
    }
}

static ports_lock_err_t lock_acquire(void *ctx, core_str_t path, uint64_t deadline_ms) {
    static const char hold[] = "/keep/c1-e1-a";
    (void)ctx;
    step();
    if (path.len < sizeof hold || memcmp(path.ptr, hold, sizeof hold - 1u) != 0 || deadline_ms != 1u || box.mine || box.broken_lock) {
        return PORTS_LOCK_E_ERROR;
    }
    box.mine = !box.taken;
    return box.taken ? PORTS_LOCK_E_BUSY : PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *ctx) {
    (void)ctx;
    step();
    box.mine = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *ctx) {
    (void)ctx;
    return box.mine;
}

static int64_t files_open(void *ctx, int32_t folder_fd, const char *name, posix_fs_open_kind_t kind) {
    if (kind == POSIX_FS_OPEN_READ) {
        step();
        if (box.calls == box.bad_name) {
            return -EIO;
        }
    }
    return posix_fs_sys_libc.openat(ctx, folder_fd, name, kind);
}

static int64_t files_unlink(void *ctx, int32_t folder_fd, const char *name) {
    box.removals++;
    if (!box.mine || !there("c1-e1-a7.hold") || box.removals == box.bad_removal) {
        return -EIO;
    }
    return posix_fs_sys_libc.unlinkat(ctx, folder_fd, name);
}

static int64_t no_rename(void *ctx, int32_t folder_fd, const char *from, const char *into) {
    (void)ctx;
    (void)folder_fd;
    (void)from;
    (void)into;
    return -EIO;
}

static int64_t files_sync(void *ctx, int32_t file) {
    (void)ctx;
    (void)file;
    return 0;
}

static void ran(void *ctx, const char *word, const char *key) {
    (void)ctx;
    (void)strncat(box.ran, word, sizeof box.ran - strlen(box.ran) - 1u);
    (void)strncat(box.ran, " ", sizeof box.ran - strlen(box.ran) - 1u);
    (void)strncat(box.ran, key, sizeof box.ran - strlen(box.ran) - 1u);
    (void)strncat(box.ran, ";", sizeof box.ran - strlen(box.ran) - 1u);
}

static bool open_folder(void) {
    static uint32_t number;
    static char path[PATH_BYTES];
    const char *own = getenv("TMPDIR");
    number++;
    quick = posix_fs_sys_libc;
    quick.fsync = files_sync;
    watching = quick;
    watching.openat = files_open;
    watching.unlinkat = files_unlink;
    return own != NULL && snprintf(path, sizeof path, "%s/box%d", own, (int32_t)number) < PATH_BYTES
           && posix_fs_open(&box.plain, &quick, NULL, (posix_fs_dir_t){path, OWNER}) == PORTS_KFS_OK
           && posix_fs_open(&box.watched, &watching, NULL, (posix_fs_dir_t){path, OWNER}) == PORTS_KFS_OK;
}

static void begin(ctest_t *test) {
    static const ports_lock_ops_t lock = {lock_acquire, lock_release, lock_held};
    if (box.call.folder.len > 0u) {
        posix_fs_close(&box.plain);
        posix_fs_close(&box.watched);
    }
    memset(&box, 0, sizeof box);
    CHECK(test, open_folder());
    box.call.files = posix_fs_port(&box.watched);
    box.call.lock = (ports_lock_t){&lock, NULL};
    box.call.runner.run = ran;
    box.call.folder = core_str_from_cstr("/keep");
}

static boxcall_answer look(void) {
    attemptfile_end end = {0};
    boxcall_answer answer;
    box.calls = 0;
    answer = boxcall_look(&box.call, &key7, &end);
    return answer == BOXCALL_ENDED && end.code != 9 ? BOXCALL_UNKNOWN : answer;
}

static boxcall_answer look_at(ctest_t *test, uint32_t row) {
    begin(test);
    box.taken = (row & 1u) != 0u;
    if ((row & 2u) != 0u) {
        put_end(&key7);
    }
    if ((row & 4u) != 0u) {
        put_started(&key7);
    }
    if ((row & 8u) != 0u) {
        put_closed(7, 1);
    }
    return look();
}

static boxcall_answer expected(uint32_t row) {
    if ((row & 2u) != 0u) {
        return BOXCALL_ENDED;
    }
    if ((row & 1u) != 0u) {
        return BOXCALL_WAIT;
    }
    if ((row & 4u) != 0u) {
        return BOXCALL_SETTLE;
    }
    return (row & 8u) != 0u ? BOXCALL_NEVER : BOXCALL_MAY_START;
}

static void t_each_row_of_the_table(ctest_t *test) {
    for (uint32_t row = 0; row < 16u; row++) {
        CHECK_EQ_I64(test, look_at(test, row), expected(row));
        CHECK(test, !box.mine);
    }
    begin(test);
    put_closed(20, NEWER);
    CHECK_EQ_I64(test, look(), BOXCALL_NEVER);
}

static void t_a_whole_life_between_the_two_reads_is_not_missed(ctest_t *test) {
    for (uint32_t place = 1; place < NEVER_HAPPENS; place++) {
        boxcall_answer answer;
        begin(test);
        box.life_at = place;
        answer = look();
        if (box.calls < place) {
            CHECK(test, place > LIFE_CALLS - 1);
            return;
        }
        CHECK_EQ_I64(test, answer, BOXCALL_ENDED);
    }
    CHECK(test, false);
}

static void t_what_cannot_be_told_is_unknown(ctest_t *test) {
    static const attemptfile_key other = {8, 1, 1};
    static const attemptfile_key none = {0, 1, 1};
    attemptfile_end end;
    for (uint32_t place = 3; place <= 5u; place++) {
        begin(test);
        box.bad_name = place;
        CHECK_EQ_I64(test, look(), BOXCALL_UNKNOWN);
    }
    begin(test);
    box.broken_lock = true;
    CHECK_EQ_I64(test, look(), BOXCALL_UNKNOWN);
    CHECK_EQ_I64(test, boxcall_look(&box.call, &none, &end), BOXCALL_UNKNOWN);
    begin(test);
    put_started(&other);
    CHECK_EQ_I64(test, look(), BOXCALL_UNKNOWN);
    begin(test);
    put_end(&other);
    CHECK_EQ_I64(test, look(), BOXCALL_UNKNOWN);
    begin(test);
    (void)put("closed", "x", 1);
    CHECK_EQ_I64(test, look(), BOXCALL_UNKNOWN);
}

static void t_the_orders(ctest_t *test) {
    static const attemptfile_key none = {7, 0, 1};
    begin(test);
    CHECK(test, boxcall_order(&box.call, &key7, BOXCALL_WORD_START));
    CHECK(test, boxcall_order(&box.call, &key7, BOXCALL_WORD_SETTLE));
    CHECK(test, !boxcall_order(&box.call, &none, BOXCALL_WORD_START));
    CHECK_EQ_STR(test, box.ran, "start c1-e1-a7;settle c1-e1-a7;");
    CHECK(test, boxcall_stop(&box.call, &key7) && there("c1-e1-a7.stop"));
    CHECK(test, !boxcall_stop(&box.call, &none));
    watching.renameat = no_rename;
    CHECK(test, !boxcall_stop(&box.call, &key7));
}

static void put_all(ctest_t *test) {
    static const char *const names[] = {"c1-e1-a7.order", "c1-e1-a7.hold", "c1-e1-a7.out", "c1-e1-a7.err", "c1-e1-a7.stop", "c1-e1-a7.spec"};
    begin(test);
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        (void)put(names[place], "x", 1);
    }
    put_started(&key7);
}

static void t_forget_is_refused(ctest_t *test) {
    put_all(test);
    put_closed(7, 1);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_NO_END);
    put_end(&key7);
    box.taken = true;
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_HELD);
    box.taken = false;
    put_closed(8, 1);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_OPEN);
    (void)put("closed", "x", 1);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_FAILED);
    put_closed(7, 1);
    (void)put("c1-e1-a7.end", "x", 1);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_FAILED);
    CHECK_EQ_U64(test, box.removals, 0);
    CHECK(test, !box.mine);
}

static void t_forget_keeps_all_beside_a_damaged_started(ctest_t *test) {
    put_all(test);
    CHECK_EQ_I64(test, put("c1-e1-a7.started", "x", 1), PORTS_KFS_OK);
    put_closed(7, 1);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_NO_END);
    CHECK_EQ_U64(test, box.removals, 0);
    CHECK(test, there("c1-e1-a7.order") && !box.mine);
}

static uint32_t left_of(const char *const names[], size_t count) {
    uint32_t left = 0;
    for (size_t place = 0; place < count; place++) {
        left += there(names[place]) ? 1u : 0u;
    }
    return left;
}

static void t_forget_goes_on_where_it_stopped(ctest_t *test) {
    static const char *const kept[] = {"c1-e1-a7.order", "c1-e1-a7.out", "c1-e1-a7.err", "c1-e1-a7.stop", "c1-e1-a7.hold"};
    static const char *const others[] = {"c1-e1-a7.spec", "c1-e1-a7.started", "c1-e1-a7.end", "closed"};
    for (uint32_t place = 1; place <= 5u; place++) {
        put_all(test);
        put_end(&key7);
        put_closed(7, 1);
        box.bad_removal = place;
        CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_FAILED);
        CHECK(test, there("c1-e1-a7.hold") && !box.mine);
        CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_GONE);
        CHECK_EQ_U64(test, left_of(kept, 5), 0);
        CHECK_EQ_U64(test, left_of(others, 4), 4);
        CHECK(test, !box.mine);
    }
}

static void t_an_open_key_below_the_floor_keeps_its_files(ctest_t *test) {
    put_all(test);
    box.taken = true;
    for (uint64_t seq = 20; seq < 20u + NEWER; seq++) {
        attemptfile_key newer = {seq, 1, 1};
        put_closed(20, seq - 19u);
        box.taken = false;
        CHECK_EQ_I64(test, boxcall_forget(&box.call, &newer), BOXCALL_GONE);
        box.taken = true;
    }
    CHECK_EQ_I64(test, look(), BOXCALL_WAIT);
    box.taken = false;
    CHECK_EQ_I64(test, look(), BOXCALL_SETTLE);
    CHECK_EQ_I64(test, boxcall_forget(&box.call, &key7), BOXCALL_NO_END);
    CHECK(test, there("c1-e1-a7.order") && there("c1-e1-a7.hold") && there("c1-e1-a7.out") && there("c1-e1-a7.started"));
}

CTEST_SUITE("boxcall_look", {"each_row_of_the_table", t_each_row_of_the_table},
            {"a_whole_life_between_the_two_reads_is_not_missed", t_a_whole_life_between_the_two_reads_is_not_missed},
            {"what_cannot_be_told_is_unknown", t_what_cannot_be_told_is_unknown}, {"the_orders", t_the_orders},
            {"forget_is_refused", t_forget_is_refused},
            {"forget_keeps_all_beside_a_damaged_started", t_forget_keeps_all_beside_a_damaged_started},
            {"forget_goes_on_where_it_stopped", t_forget_goes_on_where_it_stopped},
            {"an_open_key_below_the_floor_keeps_its_files", t_an_open_key_below_the_floor_keeps_its_files})
