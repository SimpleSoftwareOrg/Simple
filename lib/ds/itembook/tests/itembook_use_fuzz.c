#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

enum { ROWS = 16, ITEMS = 12, PLACES = ITEMS + 1, FACTS = 256, RECORD = 4, MINUTE_S = 60, KINDS = 8 };

typedef enum { F_GOAL = 0, F_PARK, F_RESUME, F_START, F_END, F_LIMIT, F_GO_ON, F_CLOSE } fuzz_kind;

typedef struct fuzz_fact {
    fuzz_kind kind;
    uint32_t item;
    uint32_t other;
    uint32_t parent;
    uint32_t costs;
    uint64_t tokens;
    uint64_t money;
    uint32_t span;
    itembook_kind item_kind;
} fuzz_fact;

typedef struct fuzz_store {
    itembook_state state;
    itembook_row rows[ROWS];
} fuzz_store;

typedef struct model_item {
    bool exists;
    bool open;
    bool is_goal;
    bool is_note;
    uint32_t parent;
    uint32_t parked;
    itembook_use used;
    uint64_t limit_tokens;
    uint64_t limit_money;
    uint32_t limit_minutes;
    itembook_tries tries;
} model_item;

typedef struct model_step {
    uint32_t step;
    uint32_t item;
} model_step;

typedef struct model_state {
    model_item items[PLACES];
    model_step steps[FACTS];
    uint32_t step_count;
    uint32_t goals;
} model_state;

static fuzz_store g_store;
static fuzz_store g_before;
static fuzz_store g_again;
static itembook g_book = {.state = &g_store.state, .rows = g_store.rows, .capacity = ROWS};
static itembook g_second = {.state = &g_again.state, .rows = g_again.rows, .capacity = ROWS};
static fuzz_fact g_facts[FACTS];
static uint32_t g_accepted;
static model_state g_model;
static uint32_t g_most_goals;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void model_add(uint64_t *sum, uint64_t more) {
    uint64_t most = UINT64_MAX - 1u;
    if (more == UINT64_MAX) return;
    if (*sum == UINT64_MAX) *sum = 0;
    *sum = more < most - *sum ? *sum + more : most;
}

static uint64_t model_rest(uint64_t limit, uint64_t used) {
    if (limit == UINT64_MAX || used == UINT64_MAX) return UINT64_MAX;
    return used < limit ? limit - used : 0;
}

static uint64_t model_seconds(const model_item *item) {
    if (item->limit_minutes == UINT32_MAX) return UINT64_MAX;
    return model_rest((uint64_t)item->limit_minutes * MINUTE_S, item->used.seconds);
}

static uint32_t model_minutes(uint64_t seconds) {
    uint64_t most = UINT32_MAX - 1u;
    uint64_t mins;
    if (seconds == UINT64_MAX) return UINT32_MAX;
    mins = seconds / MINUTE_S + (seconds % MINUTE_S != 0 ? 1u : 0u);
    return (mins < most ? mins : most) & UINT32_MAX;
}

static uint32_t model_root(uint32_t seq) {
    while (g_model.items[seq].parent != 0) seq = g_model.items[seq].parent;
    return seq;
}

static itembook_question model_limit_q(const model_item *item) {
    if (model_rest(item->limit_tokens, item->used.tokens) == 0) return ITEMBOOK_ASKS_TOKENS;
    return model_seconds(item) == 0 ? ITEMBOOK_ASKS_MINUTES : ITEMBOOK_ASKS_NOTHING;
}

static itembook_question model_question(const model_item *item) {
    if (item->tries.work - item->tries.work_from >= ITEMBOOK_WORK_TRIES) return ITEMBOOK_ASKS_WORK_FAULTS;
    if (item->tries.outside - item->tries.outside_from >= ITEMBOOK_OUTSIDE_TRIES) return ITEMBOOK_ASKS_OUTSIDE_FAULTS;
    return model_limit_q(item);
}

static bool model_has_parked(uint32_t seq) {
    while (seq != 0 && g_model.items[seq].parked == 0) seq = g_model.items[seq].parent;
    return seq != 0;
}

static itembook_rc model_may_start(uint32_t seq) {
    const model_item *item = &g_model.items[seq];
    if (!item->exists) return ITEMBOOK_NO_SUCH_ITEM;
    if (!item->open) return ITEMBOOK_ITEM_CLOSED;
    if (item->is_note) return ITEMBOOK_NEVER_READY;
    if (model_has_parked(seq)) return ITEMBOOK_GOAL_PARKED;
    if (item->parent != 0 && model_limit_q(&g_model.items[model_root(seq)]) != ITEMBOOK_ASKS_NOTHING) return ITEMBOOK_ROOT_EMPTY;
    return model_question(item) == ITEMBOOK_ASKS_NOTHING ? ITEMBOOK_APPLIED : ITEMBOOK_IS_STUCK;
}

static itembook_question model_asks(uint32_t seq) {
    if (model_may_start(seq) != ITEMBOOK_IS_STUCK) return ITEMBOOK_ASKS_NOTHING;
    return model_question(&g_model.items[seq]);
}

static void model_spend(model_item *item, const fuzz_fact *fact) {
    model_add(&item->used.tokens, fact->tokens);
    model_add(&item->used.money, fact->money);
    model_add(&item->used.seconds, fact->span == UINT32_MAX ? UINT64_MAX : fact->span);
}

static void model_drop_step(uint32_t place) {
    uint32_t last = --g_model.step_count;
    g_model.steps[place] = g_model.steps[last];
}

static void model_end_step(const fuzz_fact *fact) {
    model_item *item = &g_model.items[fact->item];
    uint32_t place = 0;
    while (place < g_model.step_count && g_model.steps[place].step != fact->other) place++;
    require(place < g_model.step_count && g_model.steps[place].item == fact->item);
    model_spend(item, fact);
    if (item->parent != 0) model_spend(&g_model.items[model_root(fact->item)], fact);
    if (fact->costs == ITEMBOOK_FAULT_OF_THE_WORK) item->tries.work++;
    if (fact->costs == ITEMBOOK_FAULT_FROM_OUTSIDE) item->tries.outside++;
    model_drop_step(place);
}

static void model_open_goal(const fuzz_fact *fact) {
    model_item *item = &g_model.items[fact->item];
    *item = (model_item){.exists = true, .open = true, .parent = fact->parent};
    item->is_goal = fact->item_kind == ITEMBOOK_GOAL;
    item->is_note = fact->item_kind == ITEMBOOK_NOTE;
    item->limit_tokens = UINT64_MAX;
    item->limit_money = UINT64_MAX;
    item->used.money = UINT64_MAX;
    item->limit_minutes = UINT32_MAX;
    if (item->is_goal) g_model.goals++;
    if (fact->other != 0) {
        g_model.items[fact->other].parked = 1;
        g_model.goals--;
    }
}

static void model_close(uint32_t seq) {
    model_item *item = &g_model.items[seq];
    uint32_t place = g_model.step_count;
    item->open = false;
    if (item->is_goal && item->parked == 0) g_model.goals--;
    while (place > 0) {
        place--;
        if (g_model.steps[place].item == seq) model_drop_step(place);
    }
}

static void model_park_or_resume(const fuzz_fact *fact) {
    if (fact->kind == F_PARK) {
        g_model.items[fact->item].parked = 1;
        g_model.goals--;
        return;
    }
    g_model.items[fact->item].parked = 0;
    g_model.goals++;
    if (fact->other != 0) {
        g_model.items[fact->other].parked = 1;
        g_model.goals--;
    }
}

static void model_apply(const fuzz_fact *fact) {
    model_item *item = &g_model.items[fact->item];
    if (fact->kind == F_GOAL) model_open_goal(fact);
    if (fact->kind == F_PARK || fact->kind == F_RESUME) model_park_or_resume(fact);
    if (fact->kind == F_START) g_model.steps[g_model.step_count++] = (model_step){.step = fact->other, .item = fact->item};
    if (fact->kind == F_END) model_end_step(fact);
    if (fact->kind == F_LIMIT) {
        item->limit_tokens = fact->tokens;
        item->limit_money = fact->money;
        item->limit_minutes = fact->span;
    }
    if (fact->kind == F_GO_ON) {
        item->tries.work_from = item->tries.work;
        item->tries.outside_from = item->tries.outside;
    }
    if (fact->kind == F_CLOSE) model_close(fact->item);
}

static void rebuild_model(void) {
    memset(&g_model, 0, sizeof g_model);
    for (uint32_t index = 0; index < g_accepted; index++) model_apply(&g_facts[index]);
}

static uint32_t tries_room(uint32_t limit, uint32_t count, uint32_t from) {
    uint32_t used = count - from;
    return used < limit ? limit - used : 0;
}

static uint64_t smaller(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

static void check_row_item(uint32_t seq) {
    const model_item *want = &g_model.items[seq];
    itembook_key key = {.seq = seq};
    const itembook_row *row = itembook_find(&g_book, &key);
    if (!want->exists) {
        require(row == NULL);
        return;
    }
    require(row != NULL);
    require(row->used.tokens == want->used.tokens && row->used.money == want->used.money && row->used.seconds == want->used.seconds);
    require(row->limit_tokens == want->limit_tokens && row->limit_money == want->limit_money);
    require(row->limit_minutes == want->limit_minutes && row->parked == want->parked);
    require(row->tries.work == want->tries.work && row->tries.work_from == want->tries.work_from);
    require(row->tries.outside == want->tries.outside && row->tries.outside_from == want->tries.outside_from);
}

static void check_left(uint32_t seq) {
    itembook_key key = {.seq = seq};
    itembook_room got = itembook_left(&g_book, &key);
    const model_item *item = &g_model.items[seq];
    const model_item *root;
    if (!item->exists) {
        require(got.tokens == 0 && got.money == 0 && got.minutes == 0 && got.work_tries == 0 && got.outside_tries == 0);
        return;
    }
    root = &g_model.items[model_root(seq)];
    require(got.tokens == smaller(model_rest(item->limit_tokens, item->used.tokens), model_rest(root->limit_tokens, root->used.tokens)));
    require(got.money == smaller(model_rest(item->limit_money, item->used.money), model_rest(root->limit_money, root->used.money)));
    require(got.minutes == model_minutes(smaller(model_seconds(item), model_seconds(root))));
    require(got.work_tries == tries_room(ITEMBOOK_WORK_TRIES, item->tries.work, item->tries.work_from));
    require(got.outside_tries == tries_room(ITEMBOOK_OUTSIDE_TRIES, item->tries.outside, item->tries.outside_from));
}

static void check_all(void) {
    rebuild_model();
    require(g_store.state.step_count == g_model.step_count);
    require(g_store.state.goals == g_model.goals);
    require(g_store.state.goals <= g_most_goals);
    for (uint32_t seq = 1; seq <= ITEMS; seq++) {
        itembook_key key = {.seq = seq};
        check_row_item(seq);
        check_left(seq);
        require(itembook_may_start(&g_book, &key) == model_may_start(seq));
        require(itembook_asks(&g_book, &key) == model_asks(seq));
    }
}

static itembook_item g_fuzz_item;
static itembook_end g_fuzz_end;
static itembook_limit g_fuzz_limit;
static itembook_begin g_fuzz_begin;
static itembook_close g_fuzz_close;

static itembook_rc apply_goal(const itembook *book, const fuzz_fact *fact) {
    itembook_key parks = {.seq = fact->other};
    g_fuzz_item = (itembook_item){.key = {.seq = fact->item}, .parent = {.seq = fact->parent}, .kind = fact->item_kind};
    g_fuzz_item.origin = ITEMBOOK_OWNER;
    g_fuzz_item.sight = ITEMBOOK_PUBLIC;
    return itembook_goal_opened(book, &g_fuzz_item, &parks).rc;
}

static itembook_rc apply_fact(const itembook *book, const fuzz_fact *fact) {
    itembook_key key = {.seq = fact->item};
    itembook_key other = {.seq = fact->other};
    if (fact->kind == F_GOAL) return apply_goal(book, fact);
    if (fact->kind == F_PARK) return itembook_goal_parked(book, &key);
    if (fact->kind == F_RESUME) return itembook_goal_resumed(book, &key, &other);
    if (fact->kind == F_START) {
        g_fuzz_begin = (itembook_begin){.item = key, .step = other};
        return itembook_step_started(book, &g_fuzz_begin);
    }
    if (fact->kind == F_END) {
        g_fuzz_end = (itembook_end){.item = key, .step = other, .tokens = fact->tokens, .money = fact->money, .seconds = fact->span};
        g_fuzz_end.costs = (itembook_costs)fact->costs;
        return itembook_step_ended(book, &g_fuzz_end);
    }
    if (fact->kind == F_LIMIT) {
        g_fuzz_limit = (itembook_limit){.item = key, .tokens = fact->tokens, .money = fact->money, .minutes = fact->span};
        return itembook_limited(book, &g_fuzz_limit);
    }
    if (fact->kind == F_GO_ON) return itembook_goes_on(book, &key);
    g_fuzz_close = (itembook_close){.item = key, .time_ms = 1000, .how = ITEMBOOK_DONE};
    return itembook_closed(book, &g_fuzz_close);
}

static void save_before(void) {
    size_t tail = offsetof(itembook_state, step_count);
    memcpy(g_before.rows, g_store.rows, sizeof g_before.rows);
    memcpy((unsigned char *)&g_before.state + tail, (unsigned char *)&g_store.state + tail, sizeof g_store.state - tail);
}

static bool same_as_before(void) {
    size_t tail = offsetof(itembook_state, step_count);
    if (memcmp(g_before.rows, g_store.rows, sizeof g_before.rows) != 0) return false;
    return memcmp((unsigned char *)&g_before.state + tail, (unsigned char *)&g_store.state + tail, sizeof g_store.state - tail) == 0;
}

static uint64_t amount_64(uint8_t byte) {
    uint32_t pick = byte % 4u;
    if (pick == 0) return 0;
    if (pick == 1) return (byte / 4u) + 1u;
    return pick == 2 ? UINT64_MAX - 1u : UINT64_MAX;
}

static uint32_t amount_32(uint8_t byte) {
    uint32_t pick = byte % 4u;
    if (pick == 0) return 0;
    if (pick == 1) return (byte / 4u) + 1u;
    return pick == 2 ? UINT32_MAX - 1u : UINT32_MAX;
}

static fuzz_fact decode_fact(const uint8_t *rec) {
    fuzz_fact fact = {.kind = (fuzz_kind)(rec[0] % KINDS), .item = 1u + rec[1] % ITEMS, .costs = rec[0] / KINDS % 4u};
    fact.other = fact.kind == F_START || fact.kind == F_END ? (1u + rec[2] % ITEMS) : (rec[2] % (ITEMS + 1u));
    fact.parent = rec[1] / ITEMS % 6u;
    fact.item_kind = ITEMBOOK_GOAL;
    fact.tokens = amount_64(rec[3]);
    fact.money = amount_64((uint8_t)(rec[3] ^ rec[2]));
    fact.span = fact.kind == F_LIMIT ? (rec[3] % 4u == 3 ? UINT32_MAX : rec[3] % 5u) : amount_32(rec[3]);
    return fact;
}

static void seed_start(void) {
    static const fuzz_fact starts[5] = {
        {.kind = F_GOAL, .item = 1, .parent = 0, .item_kind = ITEMBOOK_GOAL},
        {.kind = F_GOAL, .item = 2, .parent = 1, .item_kind = ITEMBOOK_PART},
        {.kind = F_GOAL, .item = 3, .parent = 2, .item_kind = ITEMBOOK_PART},
        {.kind = F_GOAL, .item = 4, .parent = 0, .item_kind = ITEMBOOK_PART},
        {.kind = F_GOAL, .item = 5, .parent = 0, .item_kind = ITEMBOOK_NOTE},
    };
    for (uint32_t index = 0; index < 5; index++) {
        g_facts[g_accepted++] = starts[index];
        require(apply_fact(&g_book, &starts[index]) == ITEMBOOK_APPLIED);
    }
}

static void step_fuzz(const uint8_t *rec) {
    fuzz_fact fact = decode_fact(rec);
    itembook_rc rc;
    save_before();
    rc = apply_fact(&g_book, &fact);
    if (rc == ITEMBOOK_APPLIED) {
        g_facts[g_accepted++] = fact;
    } else {
        require(same_as_before());
    }
    check_all();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t setting = size > 0 ? data[0] % 6u : 0;
    size_t offset = 1;
    memset(&g_store, 0, sizeof g_store);
    memset(&g_again, 0, sizeof g_again);
    g_book.goals = setting;
    g_second.goals = setting;
    g_most_goals = setting == 0 ? ITEMBOOK_GOALS_USUAL : setting;
    g_accepted = 0;
    seed_start();
    check_all();
    for (; offset + RECORD <= size && g_accepted < FACTS; offset += RECORD) step_fuzz(data + offset);
    for (uint32_t index = 0; index < g_accepted; index++) require(apply_fact(&g_second, &g_facts[index]) == ITEMBOOK_APPLIED);
    require(memcmp(&g_store, &g_again, sizeof g_store) == 0);
    return 0;
}
