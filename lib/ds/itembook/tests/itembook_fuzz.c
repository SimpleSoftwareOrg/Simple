#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

enum { ROWS = 80, KEYS = 96, FACTS = 384, RECORD = 4, KINDS = 16, HALF = 128, PLACES = KEYS + 1, LOOSE = 0, NARROW, WIDE, SHAPES };

enum { NUMBERS = 6, PROJECTS = 2, SORTS = 2, ENDED = 64, VERSIONS = 4, DAY_MS = 86400000, DAYS = 32, WEEK = 7, MONTH = 30 };

typedef enum { OPENED = 0, MOVED, STAGE_OPENED, STAGE_CLOSED, REWORDED, NEEDS, CLOSED, SWEPT } fact_kind;

typedef struct any_fact {
    fact_kind kind;
    itembook_item item;
    itembook_move move;
    itembook_stage stage;
    itembook_words words;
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
    itembook_version version;
    itembook_how how;
} last_close;

typedef struct said {
    uint64_t stages;
    uint64_t words_length;
    uint32_t title_length;
} said;

_Static_assert(NUMBERS * PROJECTS * SORTS < ENDED, "all causes stand in the part that is compared");

static store g_store;
static store g_before;
static store g_again;
static const itembook g_book = {.state = &g_store.state, .rows = g_store.rows, .capacity = ROWS};
static const itembook g_second = {.state = &g_again.state, .rows = g_again.rows, .capacity = ROWS};
static any_fact g_facts[FACTS];
static any_fact g_fact;
static uint32_t g_accepted;
static uint32_t g_waits[PLACES][PLACES];
static said g_said[PLACES];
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

static void check_version(const itembook_cause *cause, uint64_t now_ms, itembook_version version, bool same) {
    require(itembook_closed_for(&g_book, cause, &version, now_ms) == same);
}

static void check_versions(const itembook_cause *cause, uint64_t end_ms, const itembook_version *last, bool closed) {
    itembook_version other_kind = {.number = last->number, .kind = (last->kind + 1u) % VERSIONS};
    itembook_version other_number = {.number = last->number + 1u, .kind = last->kind};
    check_version(cause, end_ms, *last, closed && last->number != 0);
    check_version(cause, end_ms + 1u, *last, false);
    check_version(cause, end_ms, other_kind, false);
    check_version(cause, end_ms, other_number, false);
}

static uint32_t check_cause(const itembook_cause *cause) {
    const last_close *last = &g_closes[cause->project][cause->kind][cause->number];
    uint64_t open = open_with(cause);
    uint64_t end_ms = last->time_ms + (uint64_t)MONTH * DAY_MS;
    check_answer(cause, end_ms, open == 0 ? last->item : open, open == 0 ? last->how : ITEMBOOK_OPEN);
    check_answer(cause, end_ms + 1u, open, ITEMBOOK_OPEN);
    check_versions(cause, end_ms, &last->version, open == 0);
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

static void check_said(const itembook_row *row) {
    const said *wanted = &g_said[row->item.key.seq];
    require(itembook_stages(&g_book, &row->item.key) == wanted->stages);
    require(row->item.words_length == wanted->words_length && row->item.title_length == wanted->title_length);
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
        check_said(row);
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
        if (g_waits[seq][other] != 0 && mark(&g_end[other])) fresh = true;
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
        for (uint32_t other = 1; other <= KEYS; other++) pairs += g_waits[waiter][other] != 0 ? 1u : 0u;
    }
    require(pairs == g_store.state.pair_count);
}

static void check_wait(uint32_t waiter, uint32_t other) {
    itembook_key item = {.seq = waiter};
    itembook_key awaited = {.seq = other};
    require(itembook_waits_for(&g_book, &item, &awaited) == g_waits[waiter][other]);
    require(g_waits[waiter][other] == 0 || !leads_back(waiter, other));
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
    if (fact->kind == STAGE_OPENED) return itembook_stage_opened(book, &fact->stage);
    if (fact->kind == STAGE_CLOSED) return itembook_stage_closed(book, &fact->stage);
    if (fact->kind == REWORDED) return itembook_reworded(book, &fact->words);
    if (fact->kind == NEEDS) return itembook_needs(book, &fact->need);
    if (fact->kind == CLOSED) return itembook_closed(book, &fact->close);
    (void)itembook_sweep(book, fact->now_ms);
    return ITEMBOOK_APPLIED;
}

static bool refuses_first(itembook_rc rc) {
    return rc == ITEMBOOK_UNKNOWN_VALUE || rc == ITEMBOOK_NO_SUCH_ITEM || rc == ITEMBOOK_ITEM_CLOSED;
}

static void check_ring(uint32_t waits, itembook_rc rc, bool ring) {
    require(rc != ITEMBOOK_RING || (ring && waits == 0));
    require(rc != ITEMBOOK_APPLIED || !ring);
}

static void follow_need(const itembook_need *need, itembook_rc rc, bool ring) {
    uint32_t *waits = &g_waits[need->item.seq][need->other.seq];
    uint32_t reason = (1u << need->why >> 1u) & UINT16_MAX;
    bool there = (*waits & reason) != 0;
    require(reason != 0 || refuses_first(rc));
    if (need->waits) check_ring(*waits, rc, ring);
    require(rc != ITEMBOOK_APPLIED || there != need->waits);
    require(rc != ITEMBOOK_WAITS_ALREADY || there);
    require(rc != ITEMBOOK_DOES_NOT_WAIT || !there);
    if (rc == ITEMBOOK_APPLIED) *waits ^= reason;
}

static void follow_stage(const itembook_stage *stage, itembook_rc rc, bool opens) {
    uint64_t *stages = &g_said[stage->item.seq].stages;
    bool there = stage->stage < ITEMBOOK_STAGES_MOST && (*stages >> stage->stage & 1u) != 0;
    require(stage->stage < ITEMBOOK_STAGES_MOST || rc != ITEMBOOK_APPLIED);
    require(rc != ITEMBOOK_APPLIED || there != opens);
    require(rc != ITEMBOOK_SAME_STAGE || (there && opens));
    require(rc != ITEMBOOK_STAGE_NOT_OPEN || !(there || opens));
    if (rc == ITEMBOOK_APPLIED) *stages ^= UINT64_C(1) << stage->stage;
}

static void follow_words(const any_fact *fact) {
    if (fact->kind == OPENED) {
        const itembook_item *item = &fact->item;
        g_said[item->key.seq] = (said){.stages = item->stages, .words_length = item->words_length, .title_length = item->title_length};
    }
    if (fact->kind != REWORDED) return;
    g_said[fact->words.item.seq].words_length = fact->words.words_length;
    if (fact->words.title_length != 0) g_said[fact->words.item.seq].title_length = fact->words.title_length;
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
        g_moves[waiter] = g_waits[waiter][close->item.seq] != 0 && !g_start[waiter];
    }
    return matter;
}

static void remember_close(const itembook_close *close) {
    const itembook_item *item = &row_of(close->item.seq)->item;
    last_close *last = &g_closes[item->project][item->cause_kind][item->cause];
    if (item->cause == 0 || last->time_ms > close->time_ms) return;
    *last = (last_close){.item = item->key.seq, .time_ms = close->time_ms, .version = close->version, .how = close->how};
}

static void follow_close(const itembook_close *close, uint64_t matter) {
    for (uint32_t other = 1; other <= KEYS; other++) {
        if (g_moves[other]) g_waits[other][matter] |= 1u << (ITEMBOOK_WHY_DOUBLE - 1);
        g_waits[close->item.seq][other] = 0;
        g_waits[other][close->item.seq] = 0;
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

static void follow(const any_fact *fact, itembook_rc rc, bool ring) {
    if (fact->kind == NEEDS) follow_need(&fact->need, rc, ring);
    if (fact->kind == STAGE_OPENED || fact->kind == STAGE_CLOSED) follow_stage(&fact->stage, rc, fact->kind == STAGE_OPENED);
    if (rc == ITEMBOOK_APPLIED) follow_words(fact);
}

static void step(const any_fact *fact) {
    bool ring = fact->kind == NEEDS && fact->need.waits && leads_back(fact->need.item.seq, fact->need.other.seq);
    uint32_t gone = fact->kind == SWEPT ? leaving(fact->now_ms) : 0;
    uint64_t matter = fact->kind == CLOSED ? plan_moves(&fact->close) : 0;
    itembook_rc rc;
    keep_state();
    rc = apply(&g_book, fact);
    follow(fact, rc, ring);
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

static void make_change(const uint8_t *data, itembook_key item) {
    g_fact.move = (itembook_move){.item = item, .table = data[2] % 2u};
    g_fact.stage = (itembook_stage){.item = item, .stage = data[3] < HALF ? data[2] % 3u : data[3] % (ITEMBOOK_STAGES_MOST + 1u)};
    g_fact.words = (itembook_words){.item = item, .words_length = data[2], .title_length = data[3]};
    memset(g_fact.words.title, data[2], sizeof g_fact.words.title);
}

static uint64_t choose(uint8_t choice, uint64_t near) {
    return choice < HALF ? near : choice % KEYS + 1u;
}

static void make_fact(const uint8_t *data) {
    static const fact_kind kinds[KINDS] = {OPENED, OPENED, OPENED, NEEDS, NEEDS, NEEDS, NEEDS, NEEDS,
                                           CLOSED, CLOSED, MOVED, SWEPT, STAGE_OPENED, STAGE_OPENED, STAGE_CLOSED, REWORDED};
    itembook_key first = {.seq = data[1] % KEYS + 1u};
    itembook_key second = {.seq = data[2] % KEYS + 1u};
    g_fact.kind = kinds[data[0] % KINDS];
    g_fact.item = (itembook_item){.key = first, .cause = data[3] % NUMBERS, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_USER};
    if (data[2] < HALF) g_fact.item.parent = second;
    g_fact.item.sight = data[3] < HALF ? ITEMBOOK_PUBLIC : ITEMBOOK_PRIVATE;
    g_fact.item.project = data[0] / KINDS % PROJECTS;
    g_fact.item.cause_kind = data[0] / (KINDS * PROJECTS) % SORTS;
    g_fact.item.title_length = data[3];
    g_fact.item.stages = data[2];
    make_change(data, first);
    g_fact.need = (itembook_need){.item = first, .why = data[3] % (data[3] < HALF ? 3u : ITEMBOOK_WHY_MOST + 2u), .waits = data[3] % 64u >= 20u};
    g_fact.need.other.seq = choose(data[2], first.seq / 3u + 1u + data[2] % 2u);
    g_fact.close = (itembook_close){.item = first, .time_ms = data[3] % DAYS * (uint64_t)DAY_MS};
    g_fact.close.other.seq = choose(data[2], first.seq % KEYS + 1u);
    g_fact.close.how = data[3] < HALF ? ITEMBOOK_DOUBLE : (itembook_how)(data[3] / DAYS % 4u * 2u + data[2] % 2u);
    g_fact.close.version = (itembook_version){.number = data[0] / KINDS % VERSIONS, .kind = data[0] / KINDS / VERSIONS % VERSIONS};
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
    memset(g_said, 0, sizeof g_said);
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
        g_fact.need = (itembook_need){.item = {.seq = seq}, .other = {.seq = seq / 3u + 1u}, .why = seq % 3u + 1u, .waits = true};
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
