#include "lib/ds/itemup/tests/itemup_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/itemup/itemup.h"

enum { ROWS = ITEMUP_KIT_PARTS + 1, EVENT = 5, NEW_EVENT = 6, FRESH = 1000 };

typedef struct itemup_kit_design {
    designfit_part parts[ITEMUP_KIT_PARTS];
    designfit_line lines[4 * ITEMUP_KIT_PARTS];
    designfit_tree tree;
} itemup_kit_design;

typedef struct itemup_kit_store {
    itembook_state state;
    itembook_row rows[ROWS];
    itemup_kit_design before;
    itemup_kit_design after;
    itemup_place places[ROWS];
    itemup_agreed agreed[ITEMUP_AGREED_MOST];
    itemup_rest rests[ROWS];
    itemup_redesign given;
    itemup_answer answer;
    uint32_t items;
} itemup_kit_store;

static itemup_kit_store g_kit;
static const itembook g_book = {.state = &g_kit.state, .rows = g_kit.rows, .capacity = ROWS};

static void require(bool holds) {
    if (!holds) abort();
}

static void begin_design(itemup_kit_design *design) {
    design->tree.parts = design->parts;
    design->tree.lines = design->lines;
}

void itemup_kit_begin(void) {
    memset(&g_kit, 0, sizeof g_kit);
    begin_design(&g_kit.before);
    begin_design(&g_kit.after);
    g_kit.given.before = &g_kit.before.tree;
    g_kit.given.after = &g_kit.after.tree;
    g_kit.given.places = g_kit.places;
    g_kit.given.agreed = g_kit.agreed;
    g_kit.given.rests = g_kit.rests;
}

static uint32_t part_of(uint32_t seq) {
    uint32_t place = 0;
    while (place < g_kit.before.tree.part_count && g_kit.before.parts[place].name != ITEMUP_KIT_NAME + seq) place++;
    return place;
}

static void add_line(itemup_kit_design *design, uint32_t seq, uint32_t other, designfit_way way) {
    designfit_line line = {.part = part_of(seq), .event = NEW_EVENT, .partner = DESIGNFIT_NONE, .way = way};
    if (other != 0) line.partner = part_of(other);
    if (way == DESIGNFIT_RECORDED) line.event = design == &g_kit.after ? NEW_EVENT : EVENT;
    design->lines[design->tree.line_count] = line;
    design->tree.line_count++;
}

static void add_part(itemup_kit_design *design, uint32_t seq, uint32_t parent) {
    designfit_part part = {.name = ITEMUP_KIT_NAME + seq, .parent = parent == 0 ? DESIGNFIT_NONE : part_of(parent)};
    design->parts[design->tree.part_count] = part;
    design->tree.part_count++;
}

void itemup_kit_open_for(uint32_t seq, uint32_t parent, uint32_t part) {
    static itembook_item item = {.kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER};
    item.key.seq = seq;
    item.parent.seq = parent;
    require(itembook_opened(&g_book, &item).rc == ITEMBOOK_APPLIED);
    g_kit.places[g_kit.given.place_count] = (itemup_place){.item = item.key, .name = ITEMUP_KIT_NAME + part};
    g_kit.given.place_count++;
    g_kit.items = seq;
}

void itemup_kit_open(uint32_t seq, uint32_t parent) {
    itemup_kit_open_for(seq, parent, seq);
    add_part(&g_kit.after, seq, parent);
    add_part(&g_kit.before, seq, parent);
}

void itemup_kit_twelve(void) {
    itemup_kit_begin();
    itemup_kit_open(1, 0);
    for (uint32_t seq = 2; seq <= 4; seq++) itemup_kit_open(seq, 1);
    for (uint32_t seq = 5; seq <= 12; seq++) itemup_kit_open(seq, seq < 8 ? 2 : seq < 11 ? 3 : 4);
}

void itemup_kit_close(uint32_t seq, itembook_how how) {
    itembook_close close = {.item = {.seq = seq}, .how = how, .time_ms = 1};
    require(itembook_closed(&g_book, &close) == ITEMBOOK_APPLIED);
}

void itemup_kit_other_event(uint32_t seq) {
    add_line(&g_kit.before, seq, 0, DESIGNFIT_RECORDED);
    add_line(&g_kit.after, seq, 0, DESIGNFIT_RECORDED);
}

void itemup_kit_new_link(uint32_t seq, uint32_t other) {
    add_line(&g_kit.after, seq, other, DESIGNFIT_OUT);
    add_line(&g_kit.after, other, seq, DESIGNFIT_IN);
}

void itemup_kit_leaves(uint32_t seq) {
    g_kit.after.parts[part_of(seq)].name = FRESH + seq;
}

uint32_t itemup_kit_agree(itemup_agreed_kind kind, uint32_t person, bool changes) {
    itemup_agreed *agreed = &g_kit.agreed[g_kit.given.agreed_count];
    *agreed = (itemup_agreed){.kind = kind, .number = 1, .person = person};
    agreed->after[ITEMUP_HASH_BYTES - 1] = changes ? 1 : 0;
    g_kit.given.agreed_count++;
    return g_kit.given.agreed_count - 1u;
}

void itemup_kit_rests(uint32_t agreed, uint32_t seq) {
    g_kit.rests[g_kit.given.rest_count] = (itemup_rest){.agreed = agreed, .name = ITEMUP_KIT_NAME + seq};
    g_kit.given.rest_count++;
}

itemup_redesign *itemup_kit_given(void) {
    return &g_kit.given;
}

const itembook *itemup_kit_book(void) {
    return &g_book;
}

itemup_trouble itemup_kit_trouble(uint32_t seq) {
    itemup_trouble trouble = {.item = {.seq = seq}, .problem = ITEMUP_TOO_SLOW};
    trouble.proof.kind = ITEMUP_MEASUREMENT;
    memset(trouble.proof.paper, 9, sizeof trouble.proof.paper);
    return trouble;
}

const itemup_answer *itemup_kit_raise(const itemup_trouble *trouble) {
    memset(&g_kit.answer, 0xff, sizeof g_kit.answer);
    itemup_raised(&g_book, trouble, &g_kit.answer);
    return &g_kit.answer;
}

const itemup_answer *itemup_kit_redesign(const itemup_trouble *trouble) {
    memset(&g_kit.answer, 0xff, sizeof g_kit.answer);
    g_kit.given.trouble = *trouble;
    itemup_redesigned(&g_book, &g_kit.given, &g_kit.answer);
    return &g_kit.answer;
}

bool itemup_kit_is(const itembook_key *key, uint32_t seq) {
    return key->seq == seq && key->cluster == 0 && key->epoch == 0;
}

static bool says(const char *wanted, bool waits) {
    static const char letters[] = ".PDGCRX";
    char told[ROWS + 1];
    memset(told, 0, sizeof told);
    memset(told, '.', g_kit.items);
    for (uint32_t index = 0; index < g_kit.answer.count; index++) {
        const itemup_change *change = &g_kit.answer.changes[index];
        if (change->item.seq == 0 || change->item.seq > g_kit.items) return false;
        if (told[change->item.seq - 1u] != '.') return false;
        if (!waits) told[change->item.seq - 1u] = letters[change->act];
        if (waits && change->waits_for_person) told[change->item.seq - 1u] = 'W';
    }
    return strcmp(told, wanted) == 0;
}

bool itemup_kit_acts(const char *wanted) {
    return says(wanted, false);
}

bool itemup_kit_waits(const char *wanted) {
    return says(wanted, true);
}
