#include "lib/ds/itemup/tests/itemup_world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_plain.h"

enum { ITEMS = ITEMUP_PLAIN_ITEMS, STEPS = 24, EVENTS = 4, THINGS = 4, RESTS = 12, FRESH = 1000, LINES = 2 * ITEMS };

typedef struct itemup_world_design {
    designfit_part parts[ITEMS];
    designfit_line lines[LINES];
    designfit_tree tree;
} itemup_world_design;

typedef struct itemup_world {
    itembook_state state;
    itembook_row rows[ITEMS];
    itemup_world_design before;
    itemup_world_design after;
    itemup_place places[ITEMS];
    itemup_agreed agreed[THINGS];
    itemup_rest rests[RESTS];
    itemup_redesign redesign;
    itemup_plain plain;
    itemup_answer answer;
    bool paused[ITEMUP_PLAIN_ROOM];
    const uint8_t *data;
    size_t size;
    uint32_t items;
} itemup_world;

static const itembook_how g_hows[] = {ITEMBOOK_APPROVED, ITEMBOOK_DONE,     ITEMBOOK_DROPPED,
                                      ITEMBOOK_DOUBLE,   ITEMBOOK_REPLACED, ITEMBOOK_ALREADY_DONE};
static const itemup_agreed_kind g_kinds[] = {ITEMUP_EXAMPLE, ITEMUP_RULE, ITEMUP_MOCKUP};
static const itemup_problem g_problems[] = {ITEMUP_NOT_POSSIBLE, ITEMUP_TOO_SLOW, ITEMUP_TOO_COMPLEX, ITEMUP_FOREIGN_INTERFACE,
                                            ITEMUP_FOLDER_NOT_GIVEN};
static itemup_world g_world;
static const itembook g_book = {.state = &g_world.state, .rows = g_world.rows, .capacity = ITEMS};

static uint32_t take(size_t below) {
    uint32_t byte = 0;
    if (g_world.size == 0) return 0;
    byte = *g_world.data;
    g_world.data++;
    g_world.size--;
    return byte % below;
}

static bool open_item(uint32_t seq, uint32_t parent) {
    static itembook_item item = {.kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER};
    item.key.seq = seq;
    item.parent.seq = parent;
    return itembook_opened(&g_book, &item).rc == ITEMBOOK_APPLIED;
}

static void grow_tree(void) {
    itemup_plain *plain = &g_world.plain;
    g_world.items = 1 + take(ITEMS);
    plain->there[1] = open_item(1, 0);
    for (uint32_t seq = 2; seq <= g_world.items; seq++) {
        uint32_t parent = 1 + take(seq - 1);
        plain->there[seq] = plain->there[parent] && open_item(seq, parent);
        plain->parent[seq] = plain->there[seq] ? parent : 0;
    }
}

static void close_some(void) {
    uint32_t often = take(5);
    for (uint32_t seq = g_world.items; seq > 1; seq--) {
        itembook_close fact = {.item = {.seq = seq}, .time_ms = 1, .how = g_hows[take(sizeof g_hows / sizeof g_hows[0])]};
        if (take(5) >= often || !g_world.plain.there[seq]) continue;
        if (itembook_closed(&g_book, &fact) == ITEMBOOK_APPLIED) g_world.plain.how[seq] = fact.how;
    }
}

static void place_items(void) {
    itemup_redesign *redesign = &g_world.redesign;
    for (uint32_t seq = 1; seq <= g_world.items; seq++) {
        uint32_t luck = take(16);
        uint32_t name = luck == 1 ? 1 + take(g_world.items) : seq;
        if (luck == 2 || !g_world.plain.there[seq]) continue;
        g_world.plain.name[seq] = name;
        g_world.places[redesign->place_count] = (itemup_place){.item = {.seq = seq}, .name = name};
        redesign->place_count++;
    }
}

static void begin_design(itemup_world_design *design) {
    memset(design, 0, sizeof *design);
    for (uint32_t place = 0; place < g_world.items; place++) {
        design->parts[place] = (designfit_part){.name = place + 1, .parent = DESIGNFIT_NONE};
        design->lines[place] = (designfit_line){.part = place, .event = EVENTS, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED};
    }
    design->tree = (designfit_tree){.parts = design->parts, .lines = design->lines};
    design->tree.part_count = g_world.items;
    design->tree.line_count = g_world.items;
}

static uint32_t some_name(void) {
    return 1 + take(g_world.items);
}

static void change_events(void) {
    uint32_t times = take(EVENTS);
    for (uint32_t time = 0; time < times; time++) {
        uint32_t name = some_name();
        g_world.after.lines[name - 1].layout = 1;
        g_world.plain.other_events[name] = true;
    }
}

static void link_two(void) {
    uint32_t name = some_name();
    uint32_t other = some_name();
    designfit_line line = {.part = name - 1, .partner = other - 1, .way = DESIGNFIT_OUT};
    if (take(2) == 0) return;
    g_world.after.lines[g_world.after.tree.line_count] = line;
    g_world.after.tree.line_count++;
    g_world.plain.other_events[name] = true;
    g_world.plain.other_events[other] = true;
}

static void take_parts_out(void) {
    uint32_t times = take(8) == 1 ? 1 + take(2) : 0;
    for (uint32_t time = 0; time < times; time++) {
        uint32_t name = some_name();
        if (g_world.plain.left[name]) continue;
        g_world.after.parts[name - 1].name = FRESH + name;
        g_world.plain.left[name] = true;
    }
}

static void change_agreed(void) {
    itemup_redesign *redesign = &g_world.redesign;
    redesign->agreed_count = take(THINGS + 1);
    redesign->rest_count = redesign->agreed_count == 0 ? 0 : take(RESTS + 1);
    for (uint32_t index = 0; index < redesign->agreed_count; index++) {
        itemup_agreed agreed = {.kind = g_kinds[take(sizeof g_kinds / sizeof g_kinds[0])], .person = take(3)};
        agreed.after[take(ITEMUP_HASH_BYTES)] = take(4) == 1 ? 1 : 0;
        g_world.agreed[index] = agreed;
    }
    for (uint32_t index = 0; index < redesign->rest_count; index++) {
        itemup_rest rest = {.agreed = take(redesign->agreed_count), .name = some_name()};
        const itemup_agreed *agreed = &g_world.agreed[rest.agreed];
        bool changed = memcmp(agreed->before, agreed->after, sizeof agreed->after) != 0;
        g_world.rests[index] = rest;
        if (changed) g_world.plain.on_changed[rest.name] = true;
        if (changed && agreed->person != 0) g_world.plain.on_person[rest.name] = true;
    }
}

static void design_again(void) {
    itemup_plain *plain = &g_world.plain;
    memset(plain->other_events, 0, sizeof plain->other_events);
    memset(plain->left, 0, sizeof plain->left);
    memset(plain->on_changed, 0, sizeof plain->on_changed);
    memset(plain->on_person, 0, sizeof plain->on_person);
    begin_design(&g_world.after);
    change_events();
    link_two();
    take_parts_out();
    change_agreed();
    plain->other_change = take(8) == 1;
    g_world.redesign.other_change = plain->other_change;
}

static uint32_t count_questions(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_world.redesign.agreed_count; index++) {
        const itemup_agreed *agreed = &g_world.agreed[index];
        if (agreed->person != 0 && memcmp(agreed->before, agreed->after, sizeof agreed->after) != 0) count++;
    }
    return count;
}

static bool leaves_a_way(void) {
    static itemup_act acts[ITEMUP_PLAIN_ROOM];
    static bool waits[ITEMUP_PLAIN_ROOM];
    const itemup_answer *answer = &g_world.answer;
    if (answer->word == ITEMUP_ASKS || answer->question_count > 0) return true;
    memset(acts, 0, sizeof acts);
    memset(waits, 0, sizeof waits);
    for (uint32_t index = 0; index < answer->count; index++) {
        acts[answer->changes[index].item.seq] = answer->changes[index].act;
        waits[answer->changes[index].item.seq] = answer->changes[index].waits_for_person;
    }
    for (uint32_t seq = 1; seq <= g_world.items; seq++) {
        if (!g_world.plain.there[seq] || g_world.plain.how[seq] != ITEMBOOK_OPEN || waits[seq]) continue;
        if (acts[seq] != ITEMUP_PAUSES && acts[seq] != ITEMUP_IS_GONE) return true;
    }
    return false;
}

static bool forgets_nobody(void) {
    const itemup_answer *answer = &g_world.answer;
    for (uint32_t index = 0; index < answer->count; index++) {
        const itemup_change *change = &answer->changes[index];
        g_world.paused[change->item.seq] = change->act == ITEMUP_PAUSES;
    }
    for (uint32_t seq = 1; seq <= g_world.items; seq++) {
        if (g_world.paused[seq] && answer->word == ITEMUP_SETTLED) return false;
    }
    return true;
}

static void count_answer(itemup_world_counts *counts) {
    const itemup_answer *answer = &g_world.answer;
    counts->words[answer->word]++;
    for (uint32_t index = 0; index < answer->count; index++) counts->acts[answer->changes[index].act]++;
    if (g_world.state.open > counts->most_items) counts->most_items = g_world.state.open;
}

static const char *judge(itemup_world_counts *counts, uint32_t questions) {
    const char *fault = itemup_plain_compare(&g_world.plain, &g_world.answer);
    bool moves = g_world.answer.word == ITEMUP_SETTLED || g_world.answer.word == ITEMUP_COMES_DOWN;
    count_answer(counts);
    if (fault != NULL) return fault;
    if (g_world.answer.question_count != (moves ? questions : 0)) return "another number of questions";
    if (!leaves_a_way()) return "no way on and no question";
    return forgets_nobody() ? NULL : "somebody stands still for ever";
}

static bool goes_on(void) {
    return g_world.answer.word == ITEMUP_GOES_UP || g_world.answer.word == ITEMUP_COMES_DOWN;
}

static bool level_left(void) {
    return itemup_plain_left(&g_world.plain, g_world.plain.level);
}

static const char *design_once(itemup_world_counts *counts) {
    itemup_plain *plain = &g_world.plain;
    plain->ups = g_world.answer.trouble.ups;
    plain->level = 0;
    while (g_world.answer.trouble.level.seq != plain->level) plain->level++;
    plain->redesigned = true;
    design_again();
    g_world.redesign.trouble = g_world.answer.trouble;
    itemup_redesigned(&g_book, &g_world.redesign, &g_world.answer);
    if (!level_left()) return judge(counts, count_questions());
    count_answer(counts);
    return g_world.answer.word == ITEMUP_WRONG_DESIGN && g_world.answer.count == 0 ? NULL : "a level took itself out";
}

static uint32_t some_open(void) {
    uint32_t seq = some_name();
    while (!g_world.plain.there[seq] || g_world.plain.how[seq] != ITEMBOOK_OPEN) seq--;
    return seq;
}

static itemup_trouble first_trouble(void) {
    itemup_trouble trouble = {.item = {.seq = g_world.plain.item}, .ups = g_world.plain.ups};
    trouble.problem = g_problems[take(sizeof g_problems / sizeof g_problems[0])];
    trouble.proof.kind = ITEMUP_FAILING_EXAMPLE;
    trouble.proof.example = 1;
    return trouble;
}

static void begin(const uint8_t *data, size_t size) {
    memset(&g_world, 0, sizeof g_world);
    g_world.data = data;
    g_world.size = size;
    g_world.redesign.before = &g_world.before.tree;
    g_world.redesign.after = &g_world.after.tree;
    g_world.redesign.places = g_world.places;
    g_world.redesign.agreed = g_world.agreed;
    g_world.redesign.rests = g_world.rests;
    grow_tree();
    close_some();
    place_items();
    begin_design(&g_world.before);
}

const char *itemup_world_run(const uint8_t *data, size_t size, itemup_world_counts *counts) {
    itemup_trouble trouble;
    const char *fault;
    begin(data, size);
    g_world.plain.item = some_open();
    g_world.plain.level = g_world.plain.item;
    g_world.plain.ups = take(4) == 1 ? 1 + take(3) : 0;
    trouble = first_trouble();
    itemup_raised(&g_book, &trouble, &g_world.answer);
    fault = judge(counts, 0);
    for (uint32_t step = 0; fault == NULL && goes_on(); step++) {
        if (step == STEPS) return "it never ends";
        fault = design_once(counts);
    }
    return fault;
}
