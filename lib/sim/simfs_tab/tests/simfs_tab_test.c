#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define NFILES 8u
#define DATA_CAP 1024u

static uint64_t g_store[(NFILES * sizeof(simtab_ent_t) + DATA_CAP + 7u) / 8u];
static simtab_t g_t;

static void fresh(void) {
    memset(g_store, 0xA5, sizeof g_store);
    simtab_init(&g_t, g_store, NFILES);
}

static uint32_t add(core_str_t name) {
    uint32_t i = simtab_first_ge(&g_t, name);
    simtab_insert(&g_t, i, name);
    return i;
}

static bool mem_eq(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    for (size_t i = 0; i < n; i++) {
        if (x[i] != y[i]) return false;
    }
    return true;
}

static bool name_is(const simtab_ent_t *e, const char *s, size_t n) {
    return e->len == n && mem_eq(e->name, s, n);
}

static void t_init(ctest_t *t) {
    memset(g_store, 0xA5, sizeof g_store);
    simtab_init(&g_t, g_store, NFILES);
    CHECK_EQ_U64(t, g_t.nfiles, NFILES);
    CHECK_EQ_U64(t, g_t.count, 0);
    CHECK(t, (void *)g_t.ents == (void *)g_store);
    CHECK(t, (void *)g_t.data == (void *)((unsigned char *)g_store + NFILES * sizeof(simtab_ent_t)));
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){NULL, 0}), 0);
    CHECK(t, !simtab_is_at(&g_t, 0, LIT("a")));
    CHECK(t, !simtab_is_at(&g_t, 1, LIT("a")));
    simtab_init(&g_t, g_store, 3);
    CHECK_EQ_U64(t, g_t.nfiles, 3);
    CHECK(t, (void *)g_t.data == (void *)((unsigned char *)g_store + 3 * sizeof(simtab_ent_t)));
    simtab_init(&g_t, g_store, 0);
    CHECK_EQ_U64(t, g_t.nfiles, 0);
    CHECK(t, (void *)g_t.data == (void *)g_store);
    CHECK_EQ_U64(t, g_t.count, 0);
}

static void t_str_bad(ctest_t *t) {
    CHECK(t, !simtab_str_bad((core_str_t){NULL, 0}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, 1}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, 64}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, SIZE_MAX}));
    CHECK(t, !simtab_str_bad((core_str_t){"a", 0}));
    CHECK(t, !simtab_str_bad((core_str_t){"a", 1}));
    CHECK(t, !simtab_str_bad(LIT("abc")));
}

static void t_name_err_alphabet(ctest_t *t) {
    for (unsigned c = 0; c < 256; c++) {
        char one[1] = {(char)c}, mid[3] = {'a', (char)c, 'b'}, last[2] = {'a', (char)c};
        bool bad = c < 0x20 || c == 0x7f || c == '/';
        ports_kfs_err_t want = bad ? PORTS_KFS_E_NAME : PORTS_KFS_OK;
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){mid, 3}), want);
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){last, 2}), want);
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){one, 1}), c == '.' ? PORTS_KFS_E_NAME : want);
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){last + 1, 1}), c == '.' ? PORTS_KFS_E_NAME : want);
        mid[0] = (char)c;
        mid[1] = 'a';
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){mid, 3}), (c == '.' || bad) ? PORTS_KFS_E_NAME : PORTS_KFS_OK);
    }
}

static void t_name_err_ok(ctest_t *t) {
    CHECK_EQ_I64(t, simtab_name_err(LIT("a")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("file.txt")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a.")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a..")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a b")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT(" ")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("~")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("\x80\xff")), PORTS_KFS_OK);
}

static void t_name_err_bad(ctest_t *t) {
    CHECK_EQ_I64(t, simtab_name_err(LIT("")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 0}), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT(".")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("..")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT(".a")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("/")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a/b")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a/")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a\x00" "b")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a\x7f")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 1}), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 70}), PORTS_KFS_E_ARG);
}

static char n64[65], n65[66];

static void t_name_err_len(ctest_t *t) {
    memset(n64, 'x', sizeof n64);
    memset(n65, 'x', sizeof n65);
    CHECK_EQ_U64(t, PORTS_KFS_NAME_MAX, 64);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 63}), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n65, 65}), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n65, 66}), PORTS_KFS_E_NAME);
    n64[63] = '/';
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_E_NAME);
    n64[63] = 'x';
    n64[0] = '.';
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_E_NAME);
}

static const char *const k_names[] = {"m", "b", "z", "a", "ab", "abc", "abd", "b\x01", "\x80", "\xff", "B", "aa", "zz", "mm", "m0"};

static int ord(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    for (size_t i = 0; i < la && i < lb; i++) {
        if ((unsigned char)a[i] != (unsigned char)b[i]) return (unsigned char)a[i] < (unsigned char)b[i] ? -1 : 1;
    }
    return la == lb ? 0 : la < lb ? -1 : 1;
}

static size_t rank_in(const char *const *sorted, size_t count, const char *name) {
    size_t rank = 0;
    for (size_t j = 0; j < count; j++) rank += ord(sorted[j], name) < 0 ? 1u : 0u;
    return rank;
}

static void insert_sorted_ref(ctest_t *t, const char *sorted[NFILES], size_t *count, const char *nm) {
    core_str_t s = {nm, strlen(nm)};
    uint32_t at = simtab_first_ge(&g_t, s);
    size_t want = rank_in(sorted, *count, nm);
    CHECK_EQ_U64(t, at, want);
    CHECK(t, !simtab_is_at(&g_t, at, s));
    simtab_insert(&g_t, at, s);
    for (size_t j = *count; j > want; j--) sorted[j] = sorted[j - 1];
    sorted[want] = nm;
    *count += 1;
    CHECK_EQ_U64(t, g_t.count, *count);
    for (size_t j = 0; j < *count; j++) {
        CHECK(t, name_is(&g_t.ents[j], sorted[j], strlen(sorted[j])));
        CHECK_EQ_U64(t, g_t.ents[j].size, 0);
    }
}

static void check_probes(ctest_t *t, const char *const *sorted, size_t n) {
    for (size_t i = 0; i < NELEM(k_names); i++) {
        const char *nm = k_names[i];
        core_str_t s = {nm, strlen(nm)};
        size_t rank = rank_in(sorted, n, nm);
        bool present = rank < n && ord(sorted[rank], nm) == 0;
        CHECK_EQ_U64(t, simtab_first_ge(&g_t, s), rank);
        CHECK_EQ_I64(t, simtab_is_at(&g_t, (uint32_t)rank, s), present);
        for (size_t j = 0; j <= n + 1; j++) {
            bool eq = j < n && ord(sorted[j], nm) == 0;
            CHECK_EQ_I64(t, simtab_is_at(&g_t, (uint32_t)j, s), eq);
        }
    }
}

static void t_sorted_insert_and_search(ctest_t *t) {
    const char *sorted[NFILES];
    size_t n = 0;
    fresh();
    for (size_t i = 0; i < NFILES; i++) insert_sorted_ref(t, sorted, &n, k_names[i]);
    check_probes(t, sorted, n);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){NULL, 0}), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){"", 0}), 0);
    CHECK(t, !simtab_is_at(&g_t, 0, (core_str_t){"", 0}));
    CHECK(t, !simtab_is_at(&g_t, 0, (core_str_t){NULL, 0}));
}

static void fill_order(void) {
    fresh();
    add(LIT("abc"));
    add(LIT("ab"));
    add(LIT("a"));
    add(LIT("abd"));
    add(LIT("b"));
    add(LIT("\x80"));
    add(LIT("z"));
}

static void t_order_details(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, g_t.count, 7);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));
    CHECK(t, name_is(&g_t.ents[1], "ab", 2));
    CHECK(t, name_is(&g_t.ents[2], "abc", 3));
    CHECK(t, name_is(&g_t.ents[3], "abd", 3));
    CHECK(t, name_is(&g_t.ents[4], "b", 1));
    CHECK(t, name_is(&g_t.ents[5], "z", 1));
    CHECK(t, name_is(&g_t.ents[6], "\x80", 1));
}

static void t_order_first_ge(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x7f")), 6);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\xff")), 7);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x80")), 6);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x80\x00")), 7);
}

static void t_order_first_ge_low(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("0")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a\x01")), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("aa")), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ab")), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ab\x01")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abb")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abc")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abcd")), 3);
}

static void check_is_at_edges(ctest_t *t) {
    CHECK(t, simtab_is_at(&g_t, 1, LIT("ab")));
    CHECK(t, !simtab_is_at(&g_t, 1, LIT("a")));
    CHECK(t, !simtab_is_at(&g_t, 0, LIT("ab")));
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("abd")));
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("bbc")));
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("aac")));
    CHECK(t, simtab_is_at(&g_t, 6, LIT("\x80")));
}

static void t_order_first_ge_high(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abd")), 3);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abe")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ac")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("b")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ba")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("y")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("z")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("za")), 6);
    check_is_at_edges(t);
    CHECK(t, !simtab_is_at(&g_t, 6, LIT("\x7f")));
    CHECK(t, !simtab_is_at(&g_t, 7, LIT("\x80")));
    CHECK(t, !simtab_is_at(&g_t, 8, LIT("\x80")));
    CHECK(t, !simtab_is_at(&g_t, 100, LIT("a")));
    CHECK(t, !simtab_is_at(&g_t, UINT32_MAX, LIT("a")));
}

static char g_ka[65], g_kb[65], g_kc[65];

static void fill_long(void) {
    fresh();
    memset(g_ka, 'k', sizeof g_ka);
    memcpy(g_kb, g_ka, sizeof g_kb);
    memcpy(g_kc, g_ka, sizeof g_kc);
    g_kb[63] = 'l';
    g_kc[0] = 'j';
    add((core_str_t){g_ka, 64});
    add((core_str_t){g_kb, 64});
    add((core_str_t){g_kc, 64});
    add((core_str_t){g_ka, 63});
}

static void t_long_names(ctest_t *t) {
    fill_long();
    CHECK_EQ_U64(t, g_t.count, 4);
    CHECK(t, g_t.ents[0].len == 64 && mem_eq(g_t.ents[0].name, g_kc, 64));
    CHECK(t, g_t.ents[1].len == 63 && mem_eq(g_t.ents[1].name, g_ka, 63));
    CHECK(t, g_t.ents[2].len == 64 && mem_eq(g_t.ents[2].name, g_ka, 64));
    CHECK(t, g_t.ents[3].len == 64 && mem_eq(g_t.ents[3].name, g_kb, 64));
}

static void t_long_names_find(ctest_t *t) {
    fill_long();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 64}), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 63}), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 62}), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_kb, 64}), 3);
    CHECK(t, simtab_is_at(&g_t, 2, (core_str_t){g_ka, 64}));
    CHECK(t, !simtab_is_at(&g_t, 2, (core_str_t){g_ka, 63}));
    CHECK(t, !simtab_is_at(&g_t, 1, (core_str_t){g_ka, 64}));
    CHECK(t, simtab_is_at(&g_t, 1, (core_str_t){g_ka, 63}));
    CHECK(t, simtab_is_at(&g_t, 3, (core_str_t){g_kb, 64}));
    CHECK(t, !simtab_is_at(&g_t, 2, (core_str_t){g_kb, 64}));
}

CTEST_SUITE("simfs_tab",
    {"init", t_init},
    {"str_bad", t_str_bad},
    {"name_err_alphabet", t_name_err_alphabet},
    {"name_err_ok", t_name_err_ok},
    {"name_err_bad", t_name_err_bad},
    {"name_err_len", t_name_err_len},
    {"sorted_insert_and_search", t_sorted_insert_and_search},
    {"order_details", t_order_details},
    {"order_first_ge", t_order_first_ge},
    {"order_first_ge_low", t_order_first_ge_low},
    {"order_first_ge_high", t_order_first_ge_high},
    {"long_names", t_long_names},
    {"long_names_find", t_long_names_find})
