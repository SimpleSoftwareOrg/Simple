/* Tests for simfs read_at (ports.h contract plus simfs.h): the window rules, cap 0, offsets at and past the size,
 * the last-4096-bytes window of a larger file, argument errors (with a passing control next to each), no steps and
 * no fault consumed, and what read_at sees after replace, append_sync and remove. Public headers only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

#define NF 8u
#define DCAP 32768u
#define BIGN 10000u
#define SENT 0xEEu
#define E_OK PORTS_KFS_OK
#define E_IO PORTS_KFS_E_IO
#define E_NF PORTS_KFS_E_NOT_FOUND
#define E_NAME PORTS_KFS_E_NAME
#define E_ARG PORTS_KFS_E_ARG

static _Alignas(16) unsigned char g_raw[NF * 128u + DCAP + 256u];
static simfs_t g_fs;
static ports_kfs_t g_k;
static unsigned char g_buf[BIGN + 64u];
static unsigned char g_big[BIGN];

static core_str_t S(const char *c) {
    core_str_t s = {c, strlen(c)};
    return s;
}

static void rig(ctest_t *t) {
    size_t b = simfs_storage_bytes(NF, DCAP);
    CHECK(t, b > 0 && b <= sizeof g_raw);
    CHECK(t, simfs_init(&g_fs, (simfs_storage){g_raw, b}, NF, DCAP));
    g_k = simfs_port(&g_fs);
}

static ports_kfs_err_t put(const char *nm, const void *d, size_t n) {
    return g_k.ops->replace(g_k.ctx, S(nm), (ports_bytes_t){d, n}, 0644);
}

/* read_at into the sentinel-filled g_buf; *n starts at 99. */
static ports_kfs_err_t at(const char *nm, uint64_t off, size_t cap, size_t *n) {
    memset(g_buf, SENT, sizeof g_buf);
    *n = 99u;
    return g_k.ops->read_at(g_k.ctx, S(nm), (ports_kfs_window_t){off, g_buf, cap}, n);
}

typedef struct window_expect {
    uint64_t off;
    size_t cap;
    const void *data;
    size_t want_n;
} window_expect;

static void window(ctest_t *t, const char *nm, window_expect expect) {
    size_t n = 0;
    CHECK_EQ_I64(t, at(nm, expect.off, expect.cap, &n), E_OK);
    CHECK_EQ_U64(t, n, expect.want_n);
    if (n == expect.want_n && expect.want_n > 0) {
        CHECK_EQ_MEM(t, g_buf, expect.want_n, (const unsigned char *)expect.data + expect.off, expect.want_n);
    }
    for (size_t i = expect.want_n; i < expect.want_n + 8u; i++) {
        CHECK_EQ_U64(t, g_buf[i], SENT);
    }
}

static void check_win(ctest_t *t, const char *nm, uint64_t off, window_expect rest) {
    rest.off = off;
    window(t, nm, rest);
}

static void t_window_basics(ctest_t *t) {
    const char *d = "0123456789";
    rig(t);
    CHECK_EQ_I64(t, put("k", d, 10), E_OK);
    check_win(t, "k", 0, (window_expect){.cap = 4, .data = d, .want_n = 4});
    check_win(t, "k", 3, (window_expect){.cap = 4, .data = d, .want_n = 4});
    check_win(t, "k", 0, (window_expect){.cap = 1, .data = d, .want_n = 1});
    check_win(t, "k", 9, (window_expect){.cap = 1, .data = d, .want_n = 1});
    check_win(t, "k", 8, (window_expect){.cap = 4, .data = d, .want_n = 2});
    check_win(t, "k", 0, (window_expect){.cap = 10, .data = d, .want_n = 10});
    check_win(t, "k", 0, (window_expect){.cap = 11, .data = d, .want_n = 10});
    check_win(t, "k", 5, (window_expect){.cap = 5, .data = d, .want_n = 5});
    check_win(t, "k", 5, (window_expect){.cap = 6, .data = d, .want_n = 5});
    check_win(t, "k", 5, (window_expect){.cap = 4, .data = d, .want_n = 4});
}

static void t_offset_at_and_past_the_size(ctest_t *t) {
    const char *d = "0123456789";
    size_t n;
    rig(t);
    CHECK_EQ_I64(t, put("k", d, 10), E_OK);
    window(t, "k", (window_expect){9, 4, d, 1});
    window(t, "k", (window_expect){10, 4, d, 0});
    window(t, "k", (window_expect){11, 4, d, 0});
    window(t, "k", (window_expect){4096, 4, d, 0});
    window(t, "k", (window_expect){0xffffffffull, 4, d, 0});
    window(t, "k", (window_expect){0x100000000ull, 4, d, 0});
    window(t, "k", (window_expect){UINT64_MAX, 4, d, 0});
    window(t, "k", (window_expect){UINT64_MAX, 1, d, 0});
    CHECK_EQ_I64(t, at("k", 10, 4, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_empty_file(ctest_t *t) {
    size_t n;
    rig(t);
    CHECK_EQ_I64(t, put("e", "", 0), E_OK);
    CHECK_EQ_I64(t, put("k", "x", 1), E_OK);
    window(t, "k", (window_expect){0, 4, "x", 1});
    window(t, "e", (window_expect){0, 4, "", 0});
    window(t, "e", (window_expect){1, 4, "", 0});
    CHECK_EQ_I64(t, at("e", 0, 4, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_cap_zero(ctest_t *t) {
    size_t n = 99u;
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc", 3), E_OK);
    memset(g_buf, SENT, sizeof g_buf);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, NULL, 0}, &n), E_OK); /* NULL buf is fine */
    CHECK_EQ_U64(t, n, 0);
    n = 99u;
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){1, g_buf, 0}, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, g_buf[0], SENT);
    n = 99u;
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){77, NULL, 0}, &n), E_OK); /* past the size too */
    CHECK_EQ_U64(t, n, 0);
    n = 99u;
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, g_buf, 1}, &n), E_OK); /* control: cap 1 reads a byte */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_buf[0], 'a');
    /* cap 0 still reports the name rules and NOT_FOUND */
    n = 99u;
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("nope"), (ports_kfs_window_t){0, NULL, 0}, &n), E_NF);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("a/b"), (ports_kfs_window_t){0, NULL, 0}, &n), E_NAME);
    CHECK_EQ_U64(t, n, 99u);
}

static void t_not_found_and_name(ctest_t *t) {
    static const char *const bad[] = {".", "..", ".hidden", "a/b", "/a", "a\x01", "a\x7f", ""};
    char long_name[PORTS_KFS_NAME_MAX + 2u];
    size_t n;
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc", 3), E_OK);
    CHECK_EQ_I64(t, at("nope", 0, 4, &n), E_NF);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], SENT);
    CHECK_EQ_I64(t, at("k", 0, 4, &n), E_OK); /* control: the key that exists */
    CHECK_EQ_U64(t, n, 3);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK_EQ_I64(t, at(bad[i], 0, 4, &n), E_NAME);
        CHECK_EQ_U64(t, n, 99u);
        CHECK_EQ_U64(t, g_buf[0], SENT);
    }
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, (core_str_t){"a\0b", 3}, (ports_kfs_window_t){0, g_buf, 4}, &n), E_NAME);
    memset(long_name, 'n', sizeof long_name);
    long_name[PORTS_KFS_NAME_MAX + 1u] = '\0';
    CHECK_EQ_I64(t, at(long_name, 0, 4, &n), E_NAME);
    long_name[PORTS_KFS_NAME_MAX] = '\0'; /* exactly NAME_MAX bytes is valid (and missing) */
    CHECK_EQ_I64(t, at(long_name, 0, 4, &n), E_NF);
}

static void t_arg_errors(ctest_t *t) {
    size_t n = 99u;
    rig(t);
    CHECK_EQ_I64(t, put("k", "abc", 3), E_OK);
    memset(g_buf, SENT, sizeof g_buf);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, g_buf, 4}, NULL), E_ARG); /* NULL n */
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, g_buf, 0}, NULL), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, NULL, 4}, &n), E_ARG); /* NULL buf, cap > 0 */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){50, NULL, 4}, &n), E_ARG); /* even past the size */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, g_k.ops->read_at(NULL, S("k"), (ports_kfs_window_t){0, g_buf, 4}, &n), E_ARG); /* NULL ctx */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, (core_str_t){NULL, 1}, (ports_kfs_window_t){0, g_buf, 4}, &n), E_ARG); /* NULL name */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_I64(t, g_k.ops->read_at(g_k.ctx, S("k"), (ports_kfs_window_t){0, g_buf, (size_t)SIMFS_MAX_IO + 1u}, &n), E_ARG);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], SENT);
    window(t, "k", (window_expect){0, 4, "abc", 3});
}

static void t_last_4096_bytes_window(ctest_t *t) {
    size_t n = 0;
    uint64_t off;
    rig(t);
    for (size_t i = 0; i < BIGN; i++) {
        g_big[i] = (unsigned char)(i * 7u + i / 251u);
    }
    CHECK_EQ_I64(t, put("day", g_big, BIGN), E_OK);
    off = BIGN - 4096u;
    window(t, "day", (window_expect){off, 4096, g_big, 4096});
    window(t, "day", (window_expect){off, 8192, g_big, 4096});
    window(t, "day", (window_expect){off - 1u, 4096, g_big, 4096});
    window(t, "day", (window_expect){off + 1u, 4096, g_big, 4095});
    window(t, "day", (window_expect){0, 4096, g_big, 4096});
    window(t, "day", (window_expect){4096, 4096, g_big, 4096});
    window(t, "day", (window_expect){8192, 4096, g_big, 1808});
    /* the whole file in two reads equals read_all */
    CHECK_EQ_I64(t, at("day", 0, 5000, &n), E_OK);
    CHECK_EQ_U64(t, n, 5000);
    CHECK_EQ_MEM(t, g_buf, 5000, g_big, 5000);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("day"), (ports_room_t){g_buf, sizeof g_buf}, &n), E_OK);
    CHECK_EQ_U64(t, n, BIGN);
    CHECK_EQ_MEM(t, g_buf, BIGN, g_big, BIGN);
}

static void t_read_at_changes_nothing_and_costs_no_step(ctest_t *t) {
    size_t n;
    uint64_t steps, fsyncs, freeb = 0, freeb2 = 0;
    rig(t);
    CHECK_EQ_I64(t, put("k", "hello", 5), E_OK);
    steps = simfs_steps(&g_fs);
    fsyncs = simfs_fsyncs(&g_fs);
    CHECK_EQ_I64(t, g_k.ops->free_bytes(g_k.ctx, &freeb), E_OK);
    for (unsigned i = 0; i < 6u; i++) {
        CHECK_EQ_I64(t, at("k", i, 3, &n), E_OK);
    }
    CHECK_EQ_U64(t, simfs_bytes_read(&g_fs), 3u + 3u + 3u + 2u + 1u);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("k"), (ports_room_t){NULL, 0}, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("k"), (ports_room_t){g_buf, sizeof g_buf}, &n), E_OK);
    CHECK_EQ_U64(t, simfs_bytes_read(&g_fs), 12u + 5u);
    CHECK_EQ_I64(t, at("nope", 0, 3, &n), E_NF);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), fsyncs);
    CHECK_EQ_I64(t, g_k.ops->free_bytes(g_k.ctx, &freeb2), E_OK);
    CHECK_EQ_U64(t, freeb2, freeb);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("k"), (ports_room_t){g_buf, sizeof g_buf}, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, g_buf, 5, "hello", 5);
    CHECK_EQ_I64(t, put("k2", "x", 1), E_OK); /* control: a counted call does move the counters */
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps + 4u);
}

static void t_read_at_consumes_no_armed_fault(ctest_t *t) {
    size_t n;
    simfs_fault_t f = {SIMFS_FAULT_FSYNC_IO, 1};
    rig(t);
    CHECK_EQ_I64(t, put("k", "hello", 5), E_OK);
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, at("k", 0, 3, &n), E_OK); /* neither a step nor an fsync: the fault is still armed */
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, at("k", 3, 3, &n), E_OK);
    CHECK_EQ_I64(t, put("k", "other", 5), E_IO); /* fires on the first fsync step of the next counted call */
    CHECK_EQ_I64(t, at("k", 0, 9, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, g_buf, 5, "hello", 5);
    CHECK_EQ_I64(t, put("k", "other", 5), E_OK); /* control: one-shot, disarmed now */
    f.kind = SIMFS_FAULT_CRASH;
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK_EQ_I64(t, at("k", 2, 9, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, put("k", "third", 5), E_IO); /* the crash was still armed: it fires on the first step */
    CHECK_EQ_I64(t, at("k", 0, 9, &n), E_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, g_buf, 5, "other", 5);
}

static void t_sees_replace_append_remove(ctest_t *t) {
    size_t n;
    rig(t);
    CHECK_EQ_I64(t, put("k", "AAAAAAAA", 8), E_OK);
    window(t, "k", (window_expect){2, 4, "AAAAAAAA", 4});
    CHECK_EQ_I64(t, put("k", "BBBB", 4), E_OK); /* a shorter replacement: no bytes of the old version */
    CHECK_EQ_I64(t, at("k", 2, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_MEM(t, g_buf, 2, "BB", 2);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("k"), "CC", 2), E_OK);
    CHECK_EQ_I64(t, at("k", 2, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, g_buf, 4, "BBCC", 4);
    CHECK_EQ_I64(t, at("k", 5, 8, &n), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_I64(t, g_k.ops->remove(g_k.ctx, S("k")), E_OK);
    CHECK_EQ_I64(t, at("k", 0, 8, &n), E_NF);
}

static void t_keys_are_independent(ctest_t *t) {
    rig(t);
    CHECK_EQ_I64(t, put("a", "aaaa", 4), E_OK);
    CHECK_EQ_I64(t, put("b", "bbbbbb", 6), E_OK);
    window(t, "a", (window_expect){1, 8, "aaaa", 3});
    window(t, "b", (window_expect){1, 8, "bbbbbb", 5});
    window(t, "a", (window_expect){4, 8, "aaaa", 0});
    window(t, "b", (window_expect){4, 8, "bbbbbb", 2});
}

CTEST_SUITE("simfs_read_at",
    {"window_basics", t_window_basics},
    {"offset_at_and_past_the_size", t_offset_at_and_past_the_size},
    {"empty_file", t_empty_file},
    {"cap_zero", t_cap_zero},
    {"not_found_and_name", t_not_found_and_name},
    {"arg_errors", t_arg_errors},
    {"last_4096_bytes_window", t_last_4096_bytes_window},
    {"read_at_changes_nothing_and_costs_no_step", t_read_at_changes_nothing_and_costs_no_step},
    {"read_at_consumes_no_armed_fault", t_read_at_consumes_no_armed_fault},
    {"sees_replace_append_remove", t_sees_replace_append_remove},
    {"keys_are_independent", t_keys_are_independent})
