#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

enum { ROWS = 80, KEYS = 96, FACTS = 256, RECORD = 4, KINDS = 8, CAUSES = 16, HALF = 128, DAY_MS = 86400000, DAYS = 32, WEEK = 7, PLACES = KEYS + 1 };

typedef enum { OPENED = 0, MOVED, NEEDS, CLOSED, SWEPT } fact_kind;

typedef struct any_fact {
    fact_kind kind;
    itembook_item item;
    itembook_move move;
    itembook_need need;
    itembook_close close;
    uint64_t now_ms;
} any_fact;

typedef struct store {
    itembook_state state;
    itembook_row rows[ROWS];
} store;

typedef struct counts {
    uint32_t children[ROWS];
    uint32_t open_children[ROWS];
    uint32_t below[ROWS];
    uint64_t newest[ROWS];
} counts;

static store g_store;
static store g_before;
static store g_again;
static const itembook g_book = {.state = &g_store.state, .rows = g_store.rows, .capacity = ROWS};
static const itembook g_second = {.state = &g_again.state, .rows = g_again.rows, .capacity = ROWS};
static any_fact g_facts[FACTS];
static any_fact g_fact;
static uint32_t g_accepted;
static bool g_waits[PLACES][PLACES];
static bool g_start[PLACES];
static bool g_end[PLACES];
static counts g_counts;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool used(const itembook_row *row) {
    return row->item.key.seq != 0;
}

static const itembook_row *row_of(uint64_t seq) {
    itembook_key key = {.seq = seq};
    return itembook_find(&g_book, &key);
}

static uint32_t root_of(uint32_t slot) {
    uint32_t level = 1;
    for (; g_store.rows[slot].parent != 0; level++) {
        require(level < ITEMBOOK_LEVELS_MOST && g_store.rows[slot].parent <= ROWS);
        slot = g_store.rows[slot].parent - 1u;
        require(used(&g_store.rows[slot]));
    }
    return slot;
}

static void count_row(uint32_t slot) {
    const itembook_row *row = &g_store.rows[slot];
    uint32_t root = root_of(slot);
    if (row->closed_ms > g_counts.newest[root]) g_counts.newest[root] = row->closed_ms;
    if (row->parent == 0) return;
    g_counts.below[root]++;
    g_counts.children[row->parent - 1u]++;
    if (row->how == ITEMBOOK_OPEN) g_counts.open_children[row->parent - 1u]++;
}

static void count_rows(void) {
    memset(&g_counts, 0, sizeof g_counts);
    for (uint32_t slot = 0; slot < ROWS; slot++) {
        if (used(&g_store.rows[slot])) count_row(slot);
    }
}

static void check_parent(const itembook_row *row) {
    const itembook_row *parent;
    require((row->parent == 0) == (row->item.parent.seq == 0));
    if (row->parent == 0) return;
    parent = &g_store.rows[row->parent - 1u];
    require(parent == row_of(row->item.parent.seq));
    require(row->how != ITEMBOOK_OPEN || parent->how == ITEMBOOK_OPEN);
    require(parent->item.sight == ITEMBOOK_PUBLIC || row->item.sight == ITEMBOOK_PRIVATE);
}

static void check_counts(uint32_t slot) {
    const itembook_row *row = &g_store.rows[slot];
    uint32_t listed = 0;
    require(row->children == g_counts.children[slot] && row->children <= ITEMBOOK_CHILDREN_MOST);
    require(row->open_children == g_counts.open_children[slot] && row->below == g_counts.below[slot]);
    require(row->below <= ITEMBOOK_BELOW_MOST && row->walk == 0);
    for (uint32_t child = row->first_child; child != 0 && listed <= ROWS; listed++) {
        require(g_store.rows[child - 1u].parent == slot + 1u);
        child = g_store.rows[child - 1u].next_sibling;
    }
    require(listed == row->children);
}

static void check_cause(uint32_t slot) {
    const itembook_row *row = &g_store.rows[slot];
    if (row->how != ITEMBOOK_OPEN || row->item.cause == 0) return;
    for (uint32_t other = 0; other < slot; other++) {
        const itembook_row *second = &g_store.rows[other];
        require(!used(second) || second->how != ITEMBOOK_OPEN || second->item.cause != row->item.cause);
    }
}

static void check_book(void) {
    uint32_t open = 0;
    count_rows();
    for (uint32_t slot = 0; slot < ROWS; slot++) {
        const itembook_row *row = &g_store.rows[slot];
        if (!used(row)) continue;
        require(row == row_of(row->item.key.seq));
        open += row->how == ITEMBOOK_OPEN ? 1u : 0u;
        check_parent(row);
        check_counts(slot);
        check_cause(slot);
    }
    require(open == g_store.state.open);
}

static bool mark(bool *place) {
    bool fresh = !*place;
    *place = true;
    return fresh;
}

static bool spread_start(uint32_t seq, uint64_t parent) {
    bool fresh = parent != 0 && mark(&g_start[parent]);
    for (uint32_t other = 1; other <= KEYS; other++) {
        if (g_waits[seq][other] && mark(&g_end[other])) fresh = true;
    }
    return fresh;
}

static bool spread(uint32_t seq) {
    const itembook_row *row = row_of(seq);
    uint64_t parent = row == NULL ? 0 : row->item.parent.seq;
    bool fresh = false;
    if (row == NULL) return false;
    if (parent != 0 && g_end[parent] && mark(&g_end[seq])) fresh = true;
    if (g_end[seq] && mark(&g_start[seq])) fresh = true;
    if (g_start[seq] && spread_start(seq, parent)) fresh = true;
    return fresh;
}

static bool leads_back(uint64_t waiter, uint64_t other) {
    bool fresh = true;
    memset(g_start, 0, sizeof g_start);
    memset(g_end, 0, sizeof g_end);
    g_end[other] = true;
    while (fresh) {
        fresh = false;
        for (uint32_t seq = 1; seq <= KEYS; seq++) fresh = spread(seq) || fresh;
    }
    return g_start[waiter];
}

static void check_pairs(void) {
    uint32_t pairs = 0;
    for (uint32_t waiter = 1; waiter <= KEYS; waiter++) {
        for (uint32_t other = 1; other <= KEYS; other++) pairs += g_waits[waiter][other] ? 1u : 0u;
    }
    require(pairs == g_store.state.pair_count);
}

static void check_no_ring(void) {
    for (uint32_t waiter = 1; waiter <= KEYS; waiter++) {
        for (uint32_t other = 1; other <= KEYS; other++) require(!g_waits[waiter][other] || !leads_back(waiter, other));
    }
}

static uint32_t leaving(uint64_t now_ms) {
    uint32_t count = 0;
    count_rows();
    for (uint32_t slot = 0; slot < ROWS; slot++) {
        uint32_t root = used(&g_store.rows[slot]) ? root_of(slot) : ROWS;
        if (root == ROWS || g_store.rows[root].how == ITEMBOOK_OPEN) continue;
        if (now_ms > g_counts.newest[root] + (uint64_t)WEEK * DAY_MS) count++;
    }
    return count;
}

static itembook_rc apply(const itembook *book, const any_fact *fact) {
    if (fact->kind == OPENED) return itembook_opened(book, &fact->item).rc;
    if (fact->kind == MOVED) return itembook_moved(book, &fact->move);
    if (fact->kind == NEEDS) return itembook_needs(book, &fact->need);
    if (fact->kind == CLOSED) return itembook_closed(book, &fact->close);
    itembook_sweep(book, fact->now_ms);
    return ITEMBOOK_APPLIED;
}

static void follow_need(const itembook_need *need, itembook_rc rc, bool ring) {
    bool *waits = &g_waits[need->item.seq][need->other.seq];
    if (need->waits) require(rc == ITEMBOOK_RING ? ring : rc != ITEMBOOK_APPLIED || !ring);
    require(rc != ITEMBOOK_APPLIED || *waits != need->waits);
    require(rc != ITEMBOOK_WAITS_ALREADY || *waits);
    if (rc == ITEMBOOK_APPLIED) *waits = need->waits;
}

static void follow_close(uint64_t seq) {
    for (uint32_t other = 1; other <= KEYS; other++) {
        g_waits[seq][other] = false;
        g_waits[other][seq] = false;
    }
}

static void step(const any_fact *fact) {
    bool ring = fact->kind == NEEDS && fact->need.waits && leads_back(fact->need.item.seq, fact->need.other.seq);
    uint32_t gone = fact->kind == SWEPT ? leaving(fact->now_ms) : 0;
    uint32_t left = 0;
    itembook_rc rc;
    memcpy(&g_before.state, &g_store.state, offsetof(itembook_state, index));
    memcpy(g_before.rows, g_store.rows, sizeof g_store.rows);
    rc = apply(&g_book, fact);
    if (fact->kind == NEEDS) follow_need(&fact->need, rc, ring);
    if (rc != ITEMBOOK_APPLIED) {
        require(memcmp(&g_before.state, &g_store.state, offsetof(itembook_state, index)) == 0);
        require(memcmp(g_before.rows, g_store.rows, sizeof g_store.rows) == 0);
        return;
    }
    g_facts[g_accepted] = *fact;
    g_accepted++;
    if (fact->kind == CLOSED) follow_close(fact->close.item.seq);
    for (uint32_t slot = 0; slot < ROWS; slot++) left += used(&g_before.rows[slot]) && !used(&g_store.rows[slot]) ? 1u : 0u;
    require(left == gone);
    check_book();
    check_pairs();
}

static void make_fact(const uint8_t *data) {
    static const fact_kind kinds[KINDS] = {OPENED, OPENED, OPENED, NEEDS, NEEDS, CLOSED, MOVED, SWEPT};
    itembook_key first = {.seq = data[1] % KEYS + 1u};
    itembook_key second = {.seq = data[2] % KEYS + 1u};
    g_fact.kind = kinds[data[0] % KINDS];
    g_fact.item = (itembook_item){.key = first, .cause = data[3] % CAUSES, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_USER};
    if (data[2] < HALF) g_fact.item.parent = second;
    g_fact.item.sight = data[3] < HALF ? ITEMBOOK_PUBLIC : ITEMBOOK_PRIVATE;
    g_fact.item.title_length = data[3];
    g_fact.move = (itembook_move){.item = first, .table = data[2] % 2u, .stage = data[3] % 4u};
    g_fact.need = (itembook_need){.item = first, .other = second, .waits = data[3] >= HALF / 4};
    g_fact.close = (itembook_close){.item = first, .other = second, .time_ms = data[3] % DAYS * (uint64_t)DAY_MS};
    g_fact.close.how = (itembook_how)(data[2] % (ITEMBOOK_ALREADY_DONE + 2));
    g_fact.now_ms = data[3] % (2u * DAYS) * (uint64_t)DAY_MS + data[2] % 2u;
}

static void begin(uint8_t shape) {
    memset(&g_store, 0, sizeof g_store);
    memset(&g_again, 0, sizeof g_again);
    memset(g_waits, 0, sizeof g_waits);
    g_accepted = 0;
    for (uint32_t seq = 1; seq <= shape % ROWS; seq++) {
        g_fact.kind = OPENED;
        g_fact.item = (itembook_item){.key = {.seq = seq}, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER, .sight = ITEMBOOK_PUBLIC};
        g_fact.item.parent.seq = shape < HALF ? seq / 2u : (seq + ITEMBOOK_CHILDREN_MOST - 2u) / ITEMBOOK_CHILDREN_MOST;
        step(&g_fact);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0]);
    for (size_t place = 1; place + RECORD <= size && g_accepted < FACTS; place += RECORD) {
        make_fact(&data[place]);
        step(&g_fact);
    }
    check_no_ring();
    for (uint32_t index = 0; index < g_accepted; index++) require(apply(&g_second, &g_facts[index]) == ITEMBOOK_APPLIED);
    require(memcmp(&g_again, &g_store, sizeof g_store) == 0);
    return 0;
}
