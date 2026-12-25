#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

enum { ROWS = 80, KEYS = 96, FACTS = 384, RECORD = 4, KINDS = 8, HALF = 128, PLACES = KEYS + 1 };

enum { LOOSE = 0, NARROW, WIDE, SHAPES };

enum { NUMBERS = 6, PROJECTS = 2, SORTS = 2, ENDED = 64 };

enum { DAY_MS = 86400000, DAYS = 32, WEEK = 7, MONTH = 30 };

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

typedef struct last_close {
    uint64_t item;
    uint64_t time_ms;
    itembook_how how;
} last_close;

_Static_assert(NUMBERS * PROJECTS * SORTS < ENDED, "all causes stand in the part that is compared");

static store g_store;
static store g_before;
static store g_again;
static const itembook g_book = {.state = &g_store.state, .rows = g_store.rows, .capacity = ROWS};
static const itembook g_second = {.state = &g_again.state, .rows = g_again.rows, .capacity = ROWS};
static any_fact g_facts[FACTS];
static any_fact g_fact;
static uint32_t g_accepted;
static itembook_why g_waits[PLACES][PLACES];
static bool g_moves[PLACES];
static last_close g_closes[PROJECTS][SORTS][NUMBERS];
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

static bool has_cause(const itembook_item *item, const itembook_cause *cause) {
    return item->cause == cause->number && item->project == cause->project && item->cause_kind == cause->kind;
}

static uint64_t open_with(const itembook_cause *cause) {
    uint64_t found = 0;
    for (uint32_t slot = 0; slot < ROWS; slot++) {
        const itembook_row *row = &g_store.rows[slot];
        if (!used(row) || row->how != ITEMBOOK_OPEN || !has_cause(&row->item, cause)) continue;
        require(found == 0);
        found = row->item.key.seq;
    }
    return found;
}

static void check_answer(const itembook_cause *cause, uint64_t now_ms, uint64_t item, itembook_how how) {
    itembook_known known = itembook_knows(&g_book, cause, now_ms);
    require(known.item.seq == item && known.how == how);
}

static uint32_t check_cause(const itembook_cause *cause) {
    const last_close *last = &g_closes[cause->project][cause->kind][cause->number];
    uint64_t open = open_with(cause);
    uint64_t end_ms = last->time_ms + (uint64_t)MONTH * DAY_MS;
    check_answer(cause, end_ms, open == 0 ? last->item : open, open == 0 ? last->how : ITEMBOOK_OPEN);
    check_answer(cause, end_ms + 1u, open, ITEMBOOK_OPEN);
    return last->item == 0 ? 0u : 1u;
}

static void check_ages(void) {
    const itembook_state *state = &g_store.state;
    uint32_t older = 0;
    uint32_t count = 0;
    for (uint32_t place = state->oldest; place != 0; place = state->ended[place - 1u].newer) {
        require(count < state->ended_count && state->ended[place - 1u].older == older);
        require(older == 0 || state->ended[older - 1u].closed_ms <= state->ended[place - 1u].closed_ms);
        older = place;
        count++;
    }
    require(count == state->ended_count && older == state->newest);
}

static void check_causes(void) {
    uint32_t ended = 0;
    for (uint32_t place = 0; place < PROJECTS * SORTS * NUMBERS; place++) {
        itembook_cause cause = {.number = place % NUMBERS, .project = place / NUMBERS % PROJECTS, .kind = place >= PROJECTS * NUMBERS};
        if (cause.number != 0) ended += check_cause(&cause);
    }
    require(ended == g_store.state.ended_count);
    check_ages();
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
        if (g_waits[seq][other] != ITEMBOOK_WAITS_NOT && mark(&g_end[other])) fresh = true;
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
        for (uint32_t other = 1; other <= KEYS; other++) pairs += g_waits[waiter][other] != ITEMBOOK_WAITS_NOT ? 1u : 0u;
    }
    require(pairs == g_store.state.pair_count);
}

static void check_wait(uint32_t waiter, uint32_t other) {
    itembook_key item = {.seq = waiter};
    itembook_key awaited = {.seq = other};
    require(itembook_waits_for(&g_book, &item, &awaited) == g_waits[waiter][other]);
    require(g_waits[waiter][other] == ITEMBOOK_WAITS_NOT || !leads_back(waiter, other));
}

static void check_waits(void) {
    for (uint32_t waiter = 1; waiter <= KEYS; waiter++) {
        for (uint32_t other = 1; other <= KEYS; other++) check_wait(waiter, other);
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
    itembook_why *waits = &g_waits[need->item.seq][need->other.seq];
    bool there = *waits != ITEMBOOK_WAITS_NOT;
    if (need->waits) require(rc == ITEMBOOK_RING ? ring : rc != ITEMBOOK_APPLIED || !ring);
    require(rc != ITEMBOOK_APPLIED || there != need->waits);
    require(rc != ITEMBOOK_WAITS_ALREADY || there);
    if (rc == ITEMBOOK_APPLIED) *waits = need->waits ? ITEMBOOK_WAITS_BY_NEED : ITEMBOOK_WAITS_NOT;
}

static uint64_t matter_of(const itembook_close *close) {
    uint64_t seq = close->other.seq;
    for (uint32_t step = 0; step <= KEYS; step++) {
        const itembook_row *row = row_of(seq);
        if (row == NULL || seq == close->item.seq) return 0;
        if (row->how == ITEMBOOK_OPEN) return seq;
        if (row->how != ITEMBOOK_DOUBLE) return 0;
        seq = row->other.seq;
    }
    return 0;
}

static uint64_t plan_moves(const itembook_close *close) {
    uint64_t matter = close->how == ITEMBOOK_DOUBLE ? matter_of(close) : 0;
    memset(g_moves, 0, sizeof g_moves);
    if (matter == 0) return 0;
    leads_back(matter, matter);
    for (uint32_t waiter = 1; waiter <= KEYS; waiter++) {
        bool both = g_waits[waiter][close->item.seq] != ITEMBOOK_WAITS_NOT && g_waits[waiter][matter] != ITEMBOOK_WAITS_NOT;
        g_moves[waiter] = g_waits[waiter][close->item.seq] != ITEMBOOK_WAITS_NOT && !both && !g_start[waiter];
    }
    return matter;
}

static void remember_close(const itembook_close *close) {
    const itembook_item *item = &row_of(close->item.seq)->item;
    last_close *last = &g_closes[item->project][item->cause_kind][item->cause];
    if (item->cause == 0 || last->time_ms > close->time_ms) return;
    *last = (last_close){.item = item->key.seq, .time_ms = close->time_ms, .how = close->how};
}

static void follow_close(const itembook_close *close, uint64_t matter) {
    for (uint32_t other = 1; other <= KEYS; other++) {
        if (g_moves[other]) g_waits[other][matter] = ITEMBOOK_WAITS_BY_DOUBLE;
        g_waits[close->item.seq][other] = ITEMBOOK_WAITS_NOT;
        g_waits[other][close->item.seq] = ITEMBOOK_WAITS_NOT;
    }
    remember_close(close);
}

static bool same_state(const itembook_state *first, const itembook_state *second) {
    size_t tail = offsetof(itembook_state, ended_count);
    size_t size = offsetof(itembook_state, ended) + ENDED * sizeof(itembook_ended) - tail;
    if (memcmp(first, second, offsetof(itembook_state, index)) != 0) return false;
    return memcmp((const unsigned char *)first + tail, (const unsigned char *)second + tail, size) == 0;
}

static void keep_state(void) {
    size_t tail = offsetof(itembook_state, ended_count);
    size_t size = offsetof(itembook_state, ended) + ENDED * sizeof(itembook_ended) - tail;
    memcpy(&g_before.state, &g_store.state, offsetof(itembook_state, index));
    memcpy((unsigned char *)&g_before.state + tail, (const unsigned char *)&g_store.state + tail, size);
    memcpy(g_before.rows, g_store.rows, sizeof g_store.rows);
}

static uint32_t count_left(void) {
    uint32_t left = 0;
    for (uint32_t slot = 0; slot < ROWS; slot++) left += used(&g_before.rows[slot]) && !used(&g_store.rows[slot]) ? 1u : 0u;
    return left;
}

static void step(const any_fact *fact) {
    bool ring = fact->kind == NEEDS && fact->need.waits && leads_back(fact->need.item.seq, fact->need.other.seq);
    uint32_t gone = fact->kind == SWEPT ? leaving(fact->now_ms) : 0;
    uint64_t matter = fact->kind == CLOSED ? plan_moves(&fact->close) : 0;
    itembook_rc rc;
    keep_state();
    rc = apply(&g_book, fact);
    if (fact->kind == NEEDS) follow_need(&fact->need, rc, ring);
    if (rc != ITEMBOOK_APPLIED) {
        require(same_state(&g_before.state, &g_store.state));
        require(memcmp(g_before.rows, g_store.rows, sizeof g_store.rows) == 0);
        return;
    }
    g_facts[g_accepted] = *fact;
    g_accepted++;
    if (fact->kind == CLOSED) follow_close(&fact->close, matter);
    require(count_left() == gone);
    check_book();
    check_causes();
    check_pairs();
}

static void make_fact(const uint8_t *data) {
    static const fact_kind kinds[KINDS] = {OPENED, OPENED, NEEDS, NEEDS, NEEDS, CLOSED, MOVED, SWEPT};
    itembook_key first = {.seq = data[1] % KEYS + 1u};
    itembook_key second = {.seq = data[2] % KEYS + 1u};
    g_fact.kind = kinds[data[0] % KINDS];
    g_fact.item = (itembook_item){.key = first, .cause = data[3] % NUMBERS, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_USER};
    if (data[2] < HALF) g_fact.item.parent = second;
    g_fact.item.sight = data[3] < HALF ? ITEMBOOK_PUBLIC : ITEMBOOK_PRIVATE;
    g_fact.item.project = data[0] / KINDS % PROJECTS;
    g_fact.item.cause_kind = data[0] / (KINDS * PROJECTS) % SORTS;
    g_fact.item.title_length = data[3];
    g_fact.move = (itembook_move){.item = first, .table = data[2] % 2u, .stage = data[3] % 4u};
    g_fact.need = (itembook_need){.item = first, .other = second, .waits = data[3] >= HALF / 4};
    g_fact.close = (itembook_close){.item = first, .other = second, .time_ms = data[3] % DAYS * (uint64_t)DAY_MS};
    g_fact.close.how = data[3] < HALF ? ITEMBOOK_DOUBLE : (itembook_how)(data[3] / DAYS % 4u * 2u + data[2] % 2u);
    g_fact.now_ms = data[3] % (2u * DAYS) * (uint64_t)DAY_MS + data[2] % 2u;
}

static uint64_t first_parent(uint8_t shape, uint32_t seq) {
    if (shape % SHAPES == NARROW) return seq / 2u;
    return shape % SHAPES == WIDE ? (seq + ITEMBOOK_CHILDREN_MOST - 2u) / ITEMBOOK_CHILDREN_MOST : 0;
}

static void begin(uint8_t shape) {
    memset(&g_store, 0, sizeof g_store);
    memset(&g_again, 0, sizeof g_again);
    memset(g_waits, 0, sizeof g_waits);
    memset(g_closes, 0, sizeof g_closes);
    g_accepted = 0;
    for (uint32_t seq = 1; seq <= shape % ROWS; seq++) {
        g_fact.kind = OPENED;
        g_fact.item = (itembook_item){.key = {.seq = seq}, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER, .sight = ITEMBOOK_PUBLIC};
        g_fact.item.parent.seq = first_parent(shape, seq);
        step(&g_fact);
    }
    for (uint32_t seq = 3; shape % SHAPES == LOOSE && seq <= shape % ROWS; seq++) {
        g_fact.kind = NEEDS;
        g_fact.need = (itembook_need){.item = {.seq = seq}, .other = {.seq = seq / 3u + 1u}, .waits = true};
        step(&g_fact);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0]);
    for (size_t place = 1; place + RECORD <= size && g_accepted < FACTS; place += RECORD) {
        make_fact(&data[place]);
        step(&g_fact);
    }
    check_waits();
    for (uint32_t index = 0; index < g_accepted; index++) require(apply(&g_second, &g_facts[index]) == ITEMBOOK_APPLIED);
    require(memcmp(&g_again, &g_store, sizeof g_store) == 0);
    return 0;
}
