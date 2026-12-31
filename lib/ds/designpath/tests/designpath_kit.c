#include "lib/ds/designpath/tests/designpath_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

static designpath_room g_room;
static designpath_answer g_answer;

uint32_t designpath_kit_name(uint32_t part) {
    return DESIGNPATH_KIT_NAMES - part;
}

void designpath_kit_clear(designpath_kit *kit) {
    memset(kit, 0, sizeof *kit);
    kit->tree = (designfit_tree){.parts = kit->parts, .lines = kit->lines, .gives = kit->gives};
    kit->design = (designpath_design){.tree = &kit->tree, .fields = kit->fields};
}

void designpath_kit_part_below(designpath_kit *kit, uint32_t parent) {
    kit->parts[kit->tree.part_count] = (designfit_part){.name = designpath_kit_name(kit->tree.part_count), .parent = parent};
    kit->tree.part_count++;
}

void designpath_kit_line(designpath_kit *kit, designfit_line line) {
    kit->lines[kit->tree.line_count] = line;
    kit->tree.line_count++;
}

void designpath_kit_link(designpath_kit *kit, uint32_t from, uint32_t event, uint32_t receiver) {
    designpath_kit_line(kit, (designfit_line){.part = from, .event = event, .partner = receiver, .way = DESIGNFIT_OUT});
    designpath_kit_line(kit, (designfit_line){.part = receiver, .event = event, .partner = from, .way = DESIGNFIT_IN});
}

void designpath_kit_give(designpath_kit *kit, uint32_t part, uint32_t on_event, uint32_t event) {
    kit->gives[kit->tree.give_count] = (designfit_give){.part = part, .on = on_event, .event = event};
    kit->tree.give_count++;
}

void designpath_kit_field(designpath_kit *kit, uint32_t event, uint32_t field) {
    kit->fields[kit->design.field_count] = (designpath_field){event, field};
    kit->design.field_count++;
}

void designpath_kit_drop(designpath_kit *kit, uint32_t part, uint32_t event, designfit_way way) {
    for (uint32_t place = kit->tree.line_count; place > 0; place--) {
        designfit_line *line = &kit->lines[place - 1u];
        if (line->part != part || line->event != event || line->way != way) continue;
        kit->tree.line_count--;
        *line = kit->lines[kit->tree.line_count];
    }
}

static void door_lines(designpath_kit *kit) {
    designpath_kit_line(kit, (designfit_line){.part = DOOR_CLUB, .event = EVENT_SCAN, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_IN});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_DOOR, .event = EVENT_SCAN, .partner = DOOR_CLUB, .way = DESIGNFIT_IN});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_SCAN, .partner = DOOR_DOOR, .way = DESIGNFIT_IN});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_LET_IN, .partner = DOOR_DOOR, .way = DESIGNFIT_OUT});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_LOCK, .event = EVENT_OPEN, .partner = DOOR_DOOR, .way = DESIGNFIT_OUT});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_DOOR, .event = EVENT_OPEN, .partner = DOOR_CLUB, .way = DESIGNFIT_OUT});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_CLUB, .event = EVENT_OPEN, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_OUT});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_ENTRY, .event = EVENT_REFUSED, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    designpath_kit_line(kit, (designfit_line){.part = DOOR_LIST, .event = EVENT_COUNTED, .partner = DESIGNFIT_NONE, .way = DESIGNFIT_RECORDED});
    designpath_kit_link(kit, DOOR_DOOR, EVENT_LET_IN, DOOR_LIST);
    designpath_kit_link(kit, DOOR_ENTRY, EVENT_ASKED, DOOR_BOOK);
    designpath_kit_link(kit, DOOR_BOOK, EVENT_ANSWERED, DOOR_ENTRY);
    designpath_kit_link(kit, DOOR_ENTRY, EVENT_UNLOCK, DOOR_LOCK);
}

void designpath_kit_door(designpath_kit *kit) {
    designpath_kit_clear(kit);
    designpath_kit_part_below(kit, DESIGNFIT_NONE);
    designpath_kit_part_below(kit, DOOR_CLUB);
    designpath_kit_part_below(kit, DOOR_CLUB);
    designpath_kit_part_below(kit, DOOR_DOOR);
    designpath_kit_part_below(kit, DOOR_DOOR);
    designpath_kit_part_below(kit, DOOR_DOOR);
    door_lines(kit);
    designpath_kit_give(kit, DOOR_ENTRY, EVENT_SCAN, EVENT_ASKED);
    designpath_kit_give(kit, DOOR_BOOK, EVENT_ASKED, EVENT_ANSWERED);
    designpath_kit_give(kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_LET_IN);
    designpath_kit_give(kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_REFUSED);
    designpath_kit_give(kit, DOOR_ENTRY, EVENT_ANSWERED, EVENT_UNLOCK);
    designpath_kit_give(kit, DOOR_LOCK, EVENT_UNLOCK, EVENT_OPEN);
    designpath_kit_give(kit, DOOR_LIST, EVENT_LET_IN, EVENT_COUNTED);
}

static uint32_t swapped(uint32_t place, uint32_t one, uint32_t two) {
    if (place == one) return two;
    return place == two ? one : place;
}

static void swap_parts(designpath_kit *kit, uint32_t one, uint32_t two) {
    designfit_part part = kit->parts[one];
    kit->parts[one] = kit->parts[two];
    kit->parts[two] = part;
    for (uint32_t place = 0; place < kit->tree.part_count; place++) kit->parts[place].parent = swapped(kit->parts[place].parent, one, two);
    for (uint32_t place = 0; place < kit->tree.line_count; place++) {
        kit->lines[place].part = swapped(kit->lines[place].part, one, two);
        kit->lines[place].partner = swapped(kit->lines[place].partner, one, two);
    }
    for (uint32_t place = 0; place < kit->tree.give_count; place++) kit->gives[place].part = swapped(kit->gives[place].part, one, two);
}

static uint32_t draw(simrng_t *random, uint32_t below) {
    return testfit_u32(simrng_below(random, below));
}

void designpath_kit_shuffle(designpath_kit *kit, simrng_t *random) {
    for (uint32_t left = kit->tree.part_count; left > 1; left--) swap_parts(kit, draw(random, left), left - 1u);
    for (uint32_t left = kit->tree.line_count; left > 1; left--) {
        uint32_t other = draw(random, left);
        designfit_line line = kit->lines[other];
        kit->lines[other] = kit->lines[left - 1u];
        kit->lines[left - 1u] = line;
    }
    for (uint32_t left = kit->tree.give_count; left > 1; left--) {
        uint32_t other = draw(random, left);
        designfit_give give = kit->gives[other];
        kit->gives[other] = kit->gives[left - 1u];
        kit->gives[left - 1u] = give;
    }
}

const designpath_answer *designpath_kit_follow(const designpath_kit *kit, const designpath_event *events, uint32_t count) {
    designpath_example example = {.rule = 1, .events = events, .event_count = count};
    memset(&g_room, UINT8_MAX, sizeof g_room);
    memset(&g_answer, UINT8_MAX, sizeof g_answer);
    if (!designpath_follow(&kit->design, &example, &g_room, &g_answer)) g_answer.verdict = DESIGNPATH_NO_VERDICT;
    return &g_answer;
}

const designpath_answer *designpath_kit_ask(const designpath_kit *kit, uint32_t now, designpath_role role, uint32_t event) {
    designpath_event events[2] = {{.role = DESIGNPATH_WHEN, .event = now}, {.role = role, .event = event}};
    return designpath_kit_follow(kit, events, 2);
}

bool designpath_kit_is_at(const designpath_places *places, uint32_t place, designpath_place wanted) {
    const designpath_place *named = &places->named[place];
    return place < places->count && named->module == wanted.module && named->event == wanted.event && named->partner == wanted.partner;
}
