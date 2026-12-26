#include "lib/ds/itembook/tests/itembook_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

typedef struct itembook_kit_store {
    itembook_state state;
    itembook_row rows[KIT_ROWS];
} itembook_kit_store;

static itembook_kit_store g_store;
static itembook_kit_store g_before;
static itembook g_book;

const itembook *itembook_kit_begin(uint32_t capacity) {
    memset(&g_store, 0, sizeof g_store);
    g_book = (itembook){.state = &g_store.state, .rows = g_store.rows, .capacity = capacity};
    return &g_book;
}

itembook_key itembook_kit_key(uint64_t seq) {
    return (itembook_key){.seq = seq};
}

itembook_item itembook_kit_item(uint64_t seq, uint64_t parent) {
    itembook_item item = {.key = {.seq = seq}, .parent = {.seq = parent}, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER};
    item.sight = ITEMBOOK_PUBLIC;
    item.stages = 1u << KIT_STAGE;
    return item;
}

itembook_answer itembook_kit_enter(const itembook_item *item) {
    return itembook_opened(&g_book, item);
}

itembook_answer itembook_kit_enter_cause(uint64_t seq, uint64_t parent, const itembook_cause *cause) {
    itembook_item item = itembook_kit_item(seq, parent);
    item.cause = cause->number;
    item.project = cause->project;
    item.cause_kind = cause->kind;
    return itembook_kit_enter(&item);
}

itembook_rc itembook_kit_open(uint64_t seq, uint64_t parent) {
    itembook_item item = itembook_kit_item(seq, parent);
    return itembook_kit_enter(&item).rc;
}

itembook_rc itembook_kit_move(uint64_t seq, uint32_t table) {
    return itembook_moved(&g_book, &(itembook_move){.item = {.seq = seq}, .table = table});
}

itembook_rc itembook_kit_begin_stage(uint64_t seq, uint32_t stage) {
    return itembook_stage_opened(&g_book, &(itembook_stage){.item = {.seq = seq}, .stage = stage});
}

itembook_rc itembook_kit_end_stage(uint64_t seq, uint32_t stage) {
    return itembook_stage_closed(&g_book, &(itembook_stage){.item = {.seq = seq}, .stage = stage});
}

uint64_t itembook_kit_stages(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_stages(&g_book, &key);
}

itembook_rc itembook_kit_name(uint64_t seq, char letter, uint32_t title_length) {
    itembook_words fact = {.item = {.seq = seq}, .words_length = title_length + 1u, .title_length = title_length};
    memset(fact.words_hash, letter, sizeof fact.words_hash);
    memset(fact.title, letter, sizeof fact.title);
    return itembook_reworded(&g_book, &fact);
}

itembook_rc itembook_kit_wait(uint64_t seq, uint64_t other) {
    return itembook_kit_wait_why(seq, other, KIT_WHY);
}

itembook_rc itembook_kit_free(uint64_t seq, uint64_t other) {
    return itembook_kit_free_why(seq, other, KIT_WHY);
}

itembook_rc itembook_kit_wait_why(uint64_t seq, uint64_t other, uint32_t why) {
    return itembook_needs(&g_book, &(itembook_need){.item = {.seq = seq}, .other = {.seq = other}, .why = why, .waits = true});
}

itembook_rc itembook_kit_free_why(uint64_t seq, uint64_t other, uint32_t why) {
    return itembook_needs(&g_book, &(itembook_need){.item = {.seq = seq}, .other = {.seq = other}, .why = why});
}

itembook_rc itembook_kit_close(uint64_t seq) {
    return itembook_kit_close_at(seq, KIT_TIME);
}

itembook_rc itembook_kit_close_at(uint64_t seq, uint64_t time_ms) {
    return itembook_closed(&g_book, &(itembook_close){.item = {.seq = seq}, .time_ms = time_ms, .how = ITEMBOOK_DONE});
}

itembook_rc itembook_kit_double(uint64_t seq, uint64_t other) {
    itembook_close fact = {.item = {.seq = seq}, .other = {.seq = other}, .time_ms = KIT_TIME, .how = ITEMBOOK_DOUBLE};
    return itembook_closed(&g_book, &fact);
}

const itembook_row *itembook_kit_row(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_find(&g_book, &key);
}

bool itembook_kit_waits(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_waits(&g_book, &key);
}

uint32_t itembook_kit_why(uint64_t seq, uint64_t other) {
    itembook_key item = itembook_kit_key(seq);
    itembook_key awaited = itembook_kit_key(other);
    return itembook_waits_for(&g_book, &item, &awaited);
}

uint32_t itembook_kit_state_pairs(void) {
    return g_store.state.pair_count;
}

uint32_t itembook_kit_state_open(void) {
    return g_store.state.open;
}

uint32_t itembook_kit_state_ended(void) {
    return g_store.state.ended_count;
}

void itembook_kit_remember(void) {
    memcpy(&g_before, &g_store, sizeof g_before);
}

bool itembook_kit_unchanged(void) {
    return memcmp(&g_before, &g_store, sizeof g_before) == 0;
}

static bool all_zero(const void *from, size_t count) {
    const unsigned char *bytes = from;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool itembook_kit_tree_is_zero(void) {
    return all_zero(&g_store.state, offsetof(itembook_state, ended_count)) && all_zero(g_store.rows, sizeof g_store.rows);
}

itembook_rc itembook_kit_start(uint64_t item, uint64_t step) {
    return itembook_step_started(&g_book, &(itembook_begin){.item = {.seq = item}, .step = {.seq = step}});
}

itembook_rc itembook_kit_end(uint64_t item, uint64_t step, itembook_costs costs) {
    return itembook_step_ended(&g_book, &(itembook_end){.item = {.seq = item}, .step = {.seq = step}, .costs = costs});
}

itembook_rc itembook_kit_spend(uint64_t item, uint64_t step, uint64_t tokens, uint32_t seconds) {
    itembook_end fact = {.item = {.seq = item}, .step = {.seq = step}, .tokens = tokens, .money = UINT64_MAX, .seconds = seconds};
    itembook_rc rc = itembook_kit_start(item, step);
    if (rc != ITEMBOOK_APPLIED) return rc;
    return itembook_step_ended(&g_book, &fact);
}

itembook_rc itembook_kit_limit(uint64_t item, uint64_t tokens, uint32_t minutes) {
    itembook_limit fact = {.item = {.seq = item}, .tokens = tokens, .money = UINT64_MAX, .minutes = minutes};
    return itembook_limited(&g_book, &fact);
}

itembook_rc itembook_kit_go_on(uint64_t item) {
    itembook_key key = itembook_kit_key(item);
    return itembook_goes_on(&g_book, &key);
}

itembook_rc itembook_kit_may_start(uint64_t item) {
    itembook_key key = itembook_kit_key(item);
    return itembook_may_start(&g_book, &key);
}

itembook_question itembook_kit_asks(uint64_t item) {
    itembook_key key = itembook_kit_key(item);
    return itembook_asks(&g_book, &key);
}

itembook_room itembook_kit_left(uint64_t item) {
    itembook_key key = itembook_kit_key(item);
    return itembook_left(&g_book, &key);
}

itembook_rc itembook_kit_goal(uint64_t seq, uint64_t parks) {
    itembook_item item = itembook_kit_item(seq, 0);
    itembook_key parked = itembook_kit_key(parks);
    item.kind = ITEMBOOK_GOAL;
    return itembook_goal_opened(&g_book, &item, &parked).rc;
}

itembook_rc itembook_kit_park(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_goal_parked(&g_book, &key);
}

itembook_rc itembook_kit_resume(uint64_t seq, uint64_t parks) {
    itembook_key key = itembook_kit_key(seq);
    itembook_key parked = itembook_kit_key(parks);
    return itembook_goal_resumed(&g_book, &key, &parked);
}

void itembook_kit_goals_most(uint32_t most) {
    g_book.goals = most;
}

uint32_t itembook_kit_state_steps(void) {
    return g_store.state.step_count;
}

uint32_t itembook_kit_state_goals(void) {
    return g_store.state.goals;
}
