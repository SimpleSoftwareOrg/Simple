/* Tests for jkidx/jkidx.h: duplicate detection and the red-black invariants after every insert. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jkidx/jkidx.h"

#define MAXN 200u

static jkidx_node_t g_node[MAXN * 2];
static char g_key[MAXN][12];
static size_t g_klen[MAXN];
static size_t g_order[MAXN];
static jkidx_node_t *g_root;

/* Keys "0".."n-1" shifted by `shift` and spread so that lengths and prefixes mix: key i = decimal of i*stride. */
static void make_keys(size_t n, unsigned stride) {
    size_t i;
    for (i = 0; i < n; i++) {
        g_klen[i] = (size_t)snprintf(g_key[i], sizeof g_key[i], "%u", (unsigned)(i * stride));
    }
}

static void make_order(size_t n, unsigned pattern) {
    size_t i;
    uint32_t x = 12345u + pattern;
    for (i = 0; i < n; i++) {
        g_order[i] = i;
    }
    if (pattern == 1) {
        for (i = 0; i < n; i++) {
            g_order[i] = n - 1 - i;
        }
    } else if (pattern == 2) {
        for (i = 0; i < n; i++) {
            g_order[i] = (i % 2 == 0) ? i / 2 : n - 1 - i / 2;
        }
    } else if (pattern >= 3) {
        for (i = n; i > 1; i--) {
            size_t j;
            x = x * 1103515245u + 12345u;
            j = (size_t)((x >> 8) % i);
            {
                size_t tmp = g_order[i - 1];
                g_order[i - 1] = g_order[j];
                g_order[j] = tmp;
            }
        }
    }
}

static int cmp(const jkidx_node_t *a, const jkidx_node_t *b) {
    if (a->key.len != b->key.len) {
        return a->key.len < b->key.len ? -1 : 1;
    }
    return a->key.len == 0 ? 0 : memcmp(a->key.ptr, b->key.ptr, a->key.len);
}

typedef struct check_bounds_t {
    const jkidx_node_t *lo;
    const jkidx_node_t *hi;
    size_t *count;
    uint32_t depth;
} check_bounds_t;

static bool order_ok(const jkidx_node_t *m, const check_bounds_t *b) {
    if (b->lo != NULL && cmp(b->lo, m) >= 0) {
        return false;
    }
    return b->hi == NULL || cmp(m, b->hi) < 0;
}

static bool color_ok(const jkidx_node_t *m) {
    return !m->red || (!((m->kid[0] != NULL && m->kid[0]->red) || (m->kid[1] != NULL && m->kid[1]->red)));
}

static int check(const jkidx_node_t *m, check_bounds_t b) {
    if (m == NULL) {
        return 1;
    }
    if (b.depth > 20u || ++*b.count > MAXN * 2u || !order_ok(m, &b) || !color_ok(m)) {
        return -1;
    }
    int l = check(m->kid[0], (check_bounds_t){b.lo, m, b.count, b.depth + 1u});
    int r = check(m->kid[1], (check_bounds_t){m, b.hi, b.count, b.depth + 1u});
    if (l < 0 || r < 0 || l != r) {
        return -1;
    }
    return l + (m->red ? 0 : 1);
}

static bool valid(ctest_t *t, size_t want_count) {
    size_t count = 0;
    bool ok = (g_root == NULL || !g_root->red) &&
              check(g_root, (check_bounds_t){NULL, NULL, &count, 0}) > 0 && count == want_count;
    CHECK(t, ok);
    return ok;
}

static void set_node(size_t slot, size_t key) {
    memset(&g_node[slot], 0, sizeof g_node[slot]);
    g_node[slot].key.ptr = g_key[key];
    g_node[slot].key.len = g_klen[key];
}

/* Inserts the keys in g_order; every step the tree is valid; then every key again is a repeat. Stops at the first
 * failed check (a corrupt tree is not worth walking further). */
static bool build_and_repeat(ctest_t *t, size_t n) {
    size_t k, j;
    g_root = NULL;
    for (k = 0; k < n; k++) {
        set_node(k, g_order[k]);
        if (!jkidx_insert(&g_root, &g_node[k])) {
            CHECK(t, false);
            return false;
        }
        if (!valid(t, k + 1)) {
            return false;
        }
        /* every key so far is a repeat, and a repeat changes nothing about the set */
        for (j = 0; j <= k; j++) {
            set_node(MAXN + j, g_order[j]);
            if (jkidx_insert(&g_root, &g_node[MAXN + j])) {
                CHECK(t, false);
                return false;
            }
            if (!valid(t, k + 1)) {
                return false;
            }
        }
    }
    return true;
}

static void t_distinct_orders_stay_valid(ctest_t *t) {
    size_t n;
    unsigned pattern;
    for (n = 1; n <= 24; n++) {
        make_keys(n, 7);
        for (pattern = 0; pattern < 8; pattern++) {
            make_order(n, pattern);
            if (!build_and_repeat(t, n)) {
                return;
            }
        }
    }
}

static bool check_large_order(ctest_t *t, size_t n, unsigned pattern) {
    make_order(n, pattern);
    g_root = NULL;
    for (size_t k = 0; k < n; k++) {
        set_node(k, g_order[k]);
        if (!jkidx_insert(&g_root, &g_node[k])) {
            CHECK(t, false);
            return false;
        }
    }
    if (!valid(t, n)) {
        return false;
    }
    for (size_t k = 0; k < n; k++) {
        set_node(MAXN + k, k);
        if (jkidx_insert(&g_root, &g_node[MAXN + k])) {
            CHECK(t, false);
            return false;
        }
    }
    return valid(t, n);
}

static void t_larger_trees(ctest_t *t) {
    static const size_t sizes[] = {50, 100, 199};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        make_keys(sizes[i], 3);
        for (unsigned pattern = 0; pattern < 6; pattern++) {
            if (!check_large_order(t, sizes[i], pattern)) {
                return;
            }
        }
    }
}

static bool is_black_root_without_left(const jkidx_node_t *root, const jkidx_node_t *node) {
    return root == node && !node->red && node->kid[0] == NULL;
}

static void t_first_insert_is_a_black_root(ctest_t *t) {
    jkidx_node_t a, b;
    jkidx_node_t *root = NULL;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    a.key = (core_str_t){"k", 1};
    b.key = (core_str_t){"m", 1};
    a.red = true;
    CHECK(t, jkidx_insert(&root, &a));
    CHECK(t, is_black_root_without_left(root, &a));
    CHECK(t, a.kid[1] == NULL);
    CHECK(t, jkidx_insert(&root, &b));
    CHECK(t, is_black_root_without_left(root, &a));
    CHECK(t, a.kid[1] == &b);
    CHECK(t, b.red);
}

static size_t insert_near_misses(ctest_t *t, jkidx_node_t **root, const char *const *keys, size_t key_count) {
    static jkidx_node_t more[22];
    static char alt[22][8];
    size_t used = 0;
    for (size_t i = 0; i < key_count; i++) {
        size_t n = strlen(keys[i]);
        memcpy(alt[used], keys[i], n);
        alt[used][n] = '~';
        memset(&more[used], 0, sizeof more[used]);
        more[used].key = (core_str_t){alt[used], n + 1};
        CHECK(t, jkidx_insert(root, &more[used]));
        used++;
        if (n > 0) {
            memcpy(alt[used], keys[i], n);
            alt[used][n - 1] = (char)(alt[used][n - 1] ^ 0x40);
            memset(&more[used], 0, sizeof more[used]);
            more[used].key = (core_str_t){alt[used], n};
            CHECK(t, jkidx_insert(root, &more[used]));
            used++;
        }
    }
    return used;
}

static void t_order_is_by_length_then_bytes(ctest_t *t) {
    static const char *const keys[] = {"b", "a", "aa", "ab", "ba", "", "zzz", "aaa", "aab", "c", "bb"};
    static jkidx_node_t nodes[11], dup;
    jkidx_node_t *root = NULL;
    size_t count = 0;
    for (size_t i = 0; i < 11; i++) {
        memset(&nodes[i], 0, sizeof nodes[i]);
        nodes[i].key = (core_str_t){keys[i], strlen(keys[i])};
        CHECK(t, jkidx_insert(&root, &nodes[i]));
    }
    CHECK(t, check(root, (check_bounds_t){NULL, NULL, &count, 0}) > 0);
    CHECK_EQ_U64(t, count, 11);
    for (size_t i = 0; i < 11; i++) {
        memset(&dup, 0, sizeof dup);
        dup.key = (core_str_t){keys[i], strlen(keys[i])};
        CHECK(t, !jkidx_insert(&root, &dup));
    }
    size_t used = insert_near_misses(t, &root, keys, 11);
    count = 0;
    CHECK(t, check(root, (check_bounds_t){NULL, NULL, &count, 0}) > 0);
    CHECK_EQ_U64(t, count, 11 + used);
}

static void t_empty_key_with_null_pointer(ctest_t *t) {
    jkidx_node_t a, b, c;
    jkidx_node_t *root = NULL;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    memset(&c, 0, sizeof c);
    b.key = (core_str_t){"x", 1};
    CHECK(t, jkidx_insert(&root, &a));
    CHECK(t, jkidx_insert(&root, &b));
    CHECK(t, !jkidx_insert(&root, &c));
}

/* The mutants of the rotations and of the repair step break the tree without crashing only for particular insertion
 * orders (for most orders they dereference a NULL link inside jkidx_insert). Each sequence below is one such order;
 * the keys are the single digits of the sequence, so the order is the numeric one. After every insert the tree is
 * exactly the red-black tree of the keys so far, with a black root, and the insert reports true. */
static void insert_digits(ctest_t *t, const char *digits) {
    size_t n = strlen(digits), k;
    for (k = 0; k < n; k++) {
        g_key[k][0] = digits[k];
        g_klen[k] = 1;
    }
    g_root = NULL;
    for (k = 0; k < n; k++) {
        set_node(k, k);
        CHECK(t, jkidx_insert(&g_root, &g_node[k]));
        if (!valid(t, k + 1)) {
            return;
        }
    }
    for (k = 0; k < n; k++) {
        set_node(MAXN + k, k);
        CHECK(t, !jkidx_insert(&g_root, &g_node[MAXN + k]));
    }
    (void)valid(t, n);
}

static void t_seq_root_rotation(ctest_t *t) { insert_digits(t, "21345"); }
static void t_seq_double_rotation(ctest_t *t) { insert_digits(t, "132"); }
static void t_seq_inner_single_rotation(ctest_t *t) { insert_digits(t, "21436578"); }
static void t_seq_inner_alternating(ctest_t *t) { insert_digits(t, "13254768"); }
static void t_seq_inner_double_rotation(ctest_t *t) { insert_digits(t, "179264835"); }

CTEST_SUITE("jkidx",
    {"seq_root_rotation", t_seq_root_rotation},
    {"seq_double_rotation", t_seq_double_rotation},
    {"seq_inner_single_rotation", t_seq_inner_single_rotation},
    {"seq_inner_alternating", t_seq_inner_alternating},
    {"seq_inner_double_rotation", t_seq_inner_double_rotation},
    {"distinct_orders_stay_valid", t_distinct_orders_stay_valid},
    {"larger_trees", t_larger_trees},
    {"first_insert_is_a_black_root", t_first_insert_is_a_black_root},
    {"order_is_by_length_then_bytes", t_order_is_by_length_then_bytes},
    {"empty_key_with_null_pointer", t_empty_key_with_null_pointer})
