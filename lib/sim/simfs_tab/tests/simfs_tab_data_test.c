#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define NFILES 8u
#define DATA_CAP 1024u
#define MN 4u
#define MD 48u

static uint64_t g_store[(NFILES * sizeof(simtab_ent_t) + DATA_CAP + 7u) / 8u];
static simtab_t g_t;

static void fresh(void) {
    memset(g_store, 0xA5, sizeof g_store);
    simtab_init(&g_t, g_store, NFILES);
}

static void add(core_str_t name) {
    simtab_insert(&g_t, simtab_first_ge(&g_t, name), name);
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

static void set(uint32_t i, size_t keep, const char *s) {
    simtab_set_data(&g_t, i, (simtab_edit_t){keep, s, strlen(s)});
}

static bool data_is(const char *want) {
    size_t n = strlen(want);
    return simtab_used(&g_t) == n && mem_eq(g_t.data, want, n);
}

static void check_initial_data(ctest_t *t) {
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 0), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 0);
    set(2, 0, "CCCC");
    set(0, 0, "AAA");
    set(1, 0, "BB");
    CHECK(t, data_is("AAABBCCCC"));
    CHECK_EQ_U64(t, g_t.ents[0].size, 3);
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    CHECK_EQ_U64(t, g_t.ents[2].size, 4);
    CHECK_EQ_U64(t, simtab_used(&g_t), 9);
    CHECK_EQ_U64(t, simtab_off(&g_t, 0), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 3);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 5);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 9);
}

static void check_edits_middle(ctest_t *t) {
    set(1, 1, "xyz");
    CHECK(t, data_is("AAABxyzCCCC"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 4);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 7);
    CHECK_EQ_U64(t, simtab_used(&g_t), 11);
    set(1, 4, "");
    CHECK(t, data_is("AAABxyzCCCC"));
    simtab_set_data(&g_t, 1, (simtab_edit_t){2, NULL, 0});
    CHECK(t, data_is("AAABxCCCC"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    set(0, 3, "!");
    CHECK(t, data_is("AAA!BxCCCC"));
    set(2, 4, "?");
    CHECK(t, data_is("AAA!BxCCCC?"));
}

static void check_edits_empty(ctest_t *t) {
    set(2, 0, "");
    CHECK(t, data_is("AAA!Bx"));
    CHECK_EQ_U64(t, g_t.ents[2].size, 0);
    set(0, 1, "");
    CHECK(t, data_is("ABx"));
    set(0, 0, "0123456789");
    set(1, 2, "");
    CHECK(t, data_is("0123456789Bx"));
    set(0, 10, "");
    set(2, 0, "tail");
    set(1, 0, "");
    CHECK(t, data_is("0123456789tail"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 10);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 10);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 14);
}

static void t_data_and_offsets(ctest_t *t) {
    fresh();
    add(LIT("c"));
    add(LIT("a"));
    add(LIT("b"));
    check_initial_data(t);
    check_edits_middle(t);
    check_edits_empty(t);
}

static void t_big_sizes(ctest_t *t) {
    static unsigned char blob[400];
    fresh();
    for (size_t i = 0; i < sizeof blob; i++) blob[i] = (unsigned char)(i * 7 + 1);
    add(LIT("a"));
    add(LIT("b"));
    simtab_set_data(&g_t, 1, (simtab_edit_t){0, blob, 300});
    simtab_set_data(&g_t, 0, (simtab_edit_t){0, blob + 100, 260});
    CHECK_EQ_U64(t, g_t.ents[0].size, 260);
    CHECK_EQ_U64(t, g_t.ents[1].size, 300);
    CHECK_EQ_U64(t, simtab_used(&g_t), 560);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 260);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 560);
    CHECK_EQ_MEM(t, g_t.data, 260, blob + 100, 260);
    CHECK_EQ_MEM(t, g_t.data + 260, 300, blob, 300);
    simtab_set_data(&g_t, 0, (simtab_edit_t){258, blob, 2});
    CHECK_EQ_MEM(t, g_t.data + 258, 2, blob, 2);
    CHECK_EQ_MEM(t, g_t.data + 260, 300, blob, 300);
    simtab_set_data(&g_t, 0, (simtab_edit_t){256, NULL, 0});
    CHECK_EQ_U64(t, g_t.ents[0].size, 256);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 256);
    CHECK_EQ_MEM(t, g_t.data + 256, 300, blob, 300);
    CHECK_EQ_U64(t, simtab_used(&g_t), 556);
}

static void check_insert_front(ctest_t *t) {
    simtab_insert(&g_t, 0, LIT("a"));
    CHECK_EQ_U64(t, g_t.count, 3);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));
    CHECK(t, name_is(&g_t.ents[1], "b", 1));
    CHECK(t, name_is(&g_t.ents[2], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[0].size, 0);
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    CHECK_EQ_U64(t, g_t.ents[2].size, 3);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 0x1111);
    CHECK_EQ_U64(t, g_t.ents[2].mode, 0x3333);
    CHECK(t, data_is("BBDDD"));
}

static void check_insert_mid_and_end(ctest_t *t) {
    simtab_insert(&g_t, 2, LIT("c"));
    CHECK_EQ_U64(t, g_t.count, 4);
    CHECK(t, name_is(&g_t.ents[2], "c", 1));
    CHECK(t, name_is(&g_t.ents[3], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[3].size, 3);
    CHECK_EQ_U64(t, g_t.ents[3].mode, 0x3333);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 0x1111);
    CHECK(t, data_is("BBDDD"));
    simtab_insert(&g_t, 4, LIT("e"));
    CHECK_EQ_U64(t, g_t.count, 5);
    CHECK(t, name_is(&g_t.ents[4], "e", 1));
    CHECK_EQ_U64(t, g_t.ents[4].size, 0);
    CHECK_EQ_U64(t, g_t.ents[3].mode, 0x3333);
    CHECK(t, data_is("BBDDD"));
    CHECK_EQ_U64(t, simtab_off(&g_t, 4), 5);
}

static void t_insert_and_mode(ctest_t *t) {
    fresh();
    g_t.ents[0].mode = 0xBEEF;
    simtab_insert(&g_t, 0, LIT("b"));
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 0xBEEF);
    CHECK_EQ_U64(t, g_t.ents[0].size, 0);
    CHECK(t, name_is(&g_t.ents[0], "b", 1));
    g_t.ents[0].mode = 0x1111;
    g_t.ents[1].mode = 0x2222;
    simtab_insert(&g_t, 1, LIT("d"));
    g_t.ents[1].mode = 0x3333;
    set(0, 0, "BB");
    set(1, 0, "DDD");
    g_t.ents[2].mode = 0x4444;
    check_insert_front(t);
    check_insert_mid_and_end(t);
}

static void check_erase_mid(ctest_t *t) {
    simtab_erase(&g_t, 1);
    CHECK_EQ_U64(t, g_t.count, 3);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));
    CHECK(t, name_is(&g_t.ents[1], "c", 1));
    CHECK(t, name_is(&g_t.ents[2], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[1].size, 3);
    CHECK_EQ_U64(t, g_t.ents[2].size, 4);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 1);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 3);
    CHECK_EQ_U64(t, g_t.ents[2].mode, 4);
    CHECK(t, data_is("AACCCDDDD"));
}

static void check_erase_rest(ctest_t *t) {
    simtab_erase(&g_t, 2);
    CHECK_EQ_U64(t, g_t.count, 2);
    CHECK(t, name_is(&g_t.ents[1], "c", 1));
    CHECK(t, data_is("AACCC"));
    simtab_erase(&g_t, 0);
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK(t, name_is(&g_t.ents[0], "c", 1));
    CHECK_EQ_U64(t, g_t.ents[0].size, 3);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 3);
    CHECK(t, data_is("CCC"));
    simtab_erase(&g_t, 0);
    CHECK_EQ_U64(t, g_t.count, 0);
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    add(LIT("x"));
    add(LIT("y"));
    set(1, 0, "YY");
    simtab_erase(&g_t, 0);
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK(t, name_is(&g_t.ents[0], "y", 1));
    CHECK(t, data_is("YY"));
}

static void t_erase(ctest_t *t) {
    fresh();
    add(LIT("a"));
    add(LIT("b"));
    add(LIT("c"));
    add(LIT("d"));
    set(0, 0, "AA");
    set(1, 0, "B");
    set(2, 0, "CCC");
    set(3, 0, "DDDD");
    g_t.ents[0].mode = 1;
    g_t.ents[1].mode = 2;
    g_t.ents[2].mode = 3;
    g_t.ents[3].mode = 4;
    CHECK(t, data_is("AABCCCDDDD"));
    check_erase_mid(t);
    check_erase_rest(t);
}

static void t_full_table(ctest_t *t) {
    char nm[NFILES][1];
    fresh();
    for (uint32_t i = 0; i < NFILES; i++) {
        nm[i][0] = (char)('a' + (NFILES - 1 - i));
        add((core_str_t){nm[i], 1});
        set(simtab_first_ge(&g_t, (core_str_t){nm[i], 1}), 0, "#");
    }
    CHECK_EQ_U64(t, g_t.count, NFILES);
    for (uint32_t i = 0; i < NFILES; i++) {
        CHECK(t, name_is(&g_t.ents[i], &(char){(char)('a' + i)}, 1));
        CHECK_EQ_U64(t, g_t.ents[i].size, 1);
        CHECK_EQ_U64(t, simtab_off(&g_t, i), i);
    }
    CHECK_EQ_U64(t, simtab_used(&g_t), NFILES);
    for (uint32_t i = 0; i < NFILES; i++) {
        simtab_erase(&g_t, 0);
        CHECK_EQ_U64(t, g_t.count, NFILES - 1 - i);
        CHECK_EQ_U64(t, simtab_used(&g_t), NFILES - 1 - i);
    }
}

typedef struct model_t {
    unsigned char name[NFILES][MN];
    size_t nlen[NFILES];
    unsigned char data[NFILES][MD];
    size_t size[NFILES];
    uint16_t mode[NFILES];
    size_t count;
} model_t;

static model_t g_m;
static uint64_t g_rng = 88172645463325252ull;

static int mcmp(const unsigned char *a, size_t la, const unsigned char *b, size_t lb) {
    for (size_t i = 0; i < la && i < lb; i++) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return la == lb ? 0 : la < lb ? -1 : 1;
}

static size_t m_ge(const unsigned char *nm, size_t n) {
    size_t i = 0;
    while (i < g_m.count && mcmp(g_m.name[i], g_m.nlen[i], nm, n) < 0) i++;
    return i;
}

static uint32_t rnd(uint32_t n) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)((g_rng >> 11) % n);
}

static void check_model(ctest_t *t) {
    size_t off = 0, total = 0;
    CHECK_EQ_U64(t, g_t.count, g_m.count);
    for (size_t i = 0; i < g_m.count && i < NFILES; i++) {
        CHECK_EQ_U64(t, g_t.ents[i].len, g_m.nlen[i]);
        CHECK_EQ_MEM(t, g_t.ents[i].name, g_m.nlen[i], g_m.name[i], g_m.nlen[i]);
        CHECK_EQ_U64(t, g_t.ents[i].size, g_m.size[i]);
        CHECK_EQ_U64(t, g_t.ents[i].mode, g_m.mode[i]);
        CHECK_EQ_U64(t, simtab_off(&g_t, (uint32_t)i), off);
        CHECK_EQ_MEM(t, g_t.data + off, g_m.size[i], g_m.data[i], g_m.size[i]);
        CHECK(t, simtab_is_at(&g_t, (uint32_t)i, (core_str_t){(const char *)g_m.name[i], g_m.nlen[i]}));
        off += g_m.size[i];
        total += g_m.size[i];
    }
    CHECK_EQ_U64(t, simtab_off(&g_t, (uint32_t)g_m.count), total);
    CHECK_EQ_U64(t, simtab_used(&g_t), total);
}

static void copy_model_slot(size_t dst, size_t src) {
    memcpy(g_m.name[dst], g_m.name[src], MN);
    g_m.nlen[dst] = g_m.nlen[src];
    memcpy(g_m.data[dst], g_m.data[src], MD);
    g_m.size[dst] = g_m.size[src];
    g_m.mode[dst] = g_m.mode[src];
}

static void model_add(ctest_t *t) {
    static const unsigned char alpha[] = {'a', 'b', 0x80, 0xff, 'A'};
    unsigned char nm[MN];
    size_t n = 1 + rnd(MN);
    for (size_t i = 0; i < n; i++) nm[i] = alpha[rnd(sizeof alpha)];
    size_t at = m_ge(nm, n);
    core_str_t s = {(const char *)nm, n};
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, s), at);
    if (at < g_m.count && mcmp(g_m.name[at], g_m.nlen[at], nm, n) == 0) {
        CHECK(t, simtab_is_at(&g_t, (uint32_t)at, s));
        return;
    }
    CHECK(t, !simtab_is_at(&g_t, (uint32_t)at, s));
    simtab_insert(&g_t, (uint32_t)at, s);
    g_t.ents[at].mode = (uint16_t)(1 + rnd(60000));
    for (size_t i = g_m.count; i > at; i--) copy_model_slot(i, i - 1);
    memcpy(g_m.name[at], nm, n);
    g_m.nlen[at] = n;
    g_m.size[at] = 0;
    g_m.mode[at] = g_t.ents[at].mode;
    g_m.count++;
}

static void model_write(void) {
    size_t i = rnd((uint32_t)g_m.count);
    size_t keep = rnd((uint32_t)g_m.size[i] + 1u);
    size_t n = rnd(MD - (uint32_t)keep + 1u);
    unsigned char fill[MD];
    for (size_t k = 0; k < n; k++) fill[k] = (unsigned char)rnd(256);
    simtab_set_data(&g_t, (uint32_t)i, (simtab_edit_t){keep, n == 0 && rnd(2) == 0 ? NULL : fill, n});
    memcpy(g_m.data[i] + keep, fill, n);
    g_m.size[i] = keep + n;
}

static void model_erase(void) {
    size_t i = rnd((uint32_t)g_m.count);
    simtab_erase(&g_t, (uint32_t)i);
    for (size_t k = i; k + 1 < g_m.count; k++) copy_model_slot(k, k + 1);
    g_m.count--;
}

static void t_model(ctest_t *t) {
    fresh();
    memset(&g_m, 0, sizeof g_m);
    for (unsigned step = 0; step < 3000; step++) {
        uint32_t op = rnd(10);
        if (op < 4 && g_m.count < NFILES) model_add(t);
        else if (op < 8 && g_m.count > 0) model_write();
        else if (g_m.count > 0) model_erase();
        check_model(t);
    }
}

CTEST_SUITE("simfs_tab_data",
    {"data_and_offsets", t_data_and_offsets},
    {"big_sizes", t_big_sizes},
    {"insert_and_mode", t_insert_and_mode},
    {"erase", t_erase},
    {"full_table", t_full_table},
    {"model", t_model})
