#include <stdlib.h>
#include <string.h>

#include "lib/ds/designpath/tests/designpath_kit.h"

enum { FUZZ_ROW = 4, FUZZ_KINDS = 8, FUZZ_EVENTS = 64, FUZZ_ASKED = 5 };

static designpath_kit g_kit;
static designpath_answer g_first;
static designpath_room g_room;
static designpath_gaps g_gaps;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t part_of(uint8_t byte) {
    uint32_t place = byte % (g_kit.tree.part_count + 1u);
    return place == g_kit.tree.part_count ? DESIGNFIT_NONE : place;
}

static void add_row(const uint8_t *row) {
    uint32_t part = row[1] % g_kit.tree.part_count;
    uint32_t kind = row[0] % FUZZ_KINDS;
    uint32_t event = row[2] % FUZZ_EVENTS;
    if (kind > DESIGNFIT_RECORDED + 2 && g_kit.tree.give_count < DESIGNFIT_LINES) {
        designpath_kit_give(&g_kit, part, event, row[3] % FUZZ_EVENTS);
    } else if (kind == DESIGNFIT_RECORDED + 1 && g_kit.tree.line_count + 2u <= DESIGNFIT_LINES) {
        designpath_kit_link(&g_kit, part, event, row[3] % g_kit.tree.part_count);
    } else if (kind == DESIGNFIT_RECORDED + 2 && g_kit.design.field_count < DESIGNPATH_KIT_FIELDS) {
        designpath_kit_field(&g_kit, event, row[3]);
    } else if (kind <= DESIGNFIT_RECORDED && g_kit.tree.line_count < DESIGNFIT_LINES) {
        designpath_kit_line(&g_kit, (designfit_line){.part = part, .event = event, .partner = part_of(row[3]), .way = (designfit_way)kind});
    }
}

static size_t make_design(const uint8_t *data, size_t size) {
    uint32_t parts = 1u + data[0] % DESIGNFIT_PARTS;
    size_t used = 1;
    designpath_kit_door(&g_kit);
    if (data[0] >= 200) return used;
    designpath_kit_clear(&g_kit);
    for (uint32_t part = 0; part < parts; part++) {
        uint32_t byte = used < size ? data[used] : 0u;
        designpath_kit_part_below(&g_kit, byte % 3u == 0u ? byte / 3u % parts : DESIGNFIT_NONE);
        g_kit.parts[part].outside = byte > 240;
        used += used < size ? 1u : 0u;
    }
    return used;
}

static void look_at(const designpath_answer *answer) {
    require(answer->verdict != DESIGNPATH_NO_VERDICT && answer->steps <= DESIGNPATH_STEPS);
    require((answer->verdict == DESIGNPATH_UNKNOWN) == (answer->unknown.count > 0));
    require(answer->verdict != DESIGNPATH_POSSIBLE || (answer->missing == 0 && answer->last != DESIGNFIT_NONE));
    require(answer->verdict >= DESIGNPATH_STUCK || (answer->expected_count == 0 && !answer->has_ring));
    for (uint32_t place = 0; place < answer->expected_count; place++) {
        require(answer->verdict == DESIGNPATH_STUCK || answer->expected[place].way.count > 0);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint32_t rules[] = {1, 2};
    simrng_t random;
    if (size < FUZZ_ASKED + 1) return 0;
    uint32_t field = data[4];
    designpath_event events[] = {{DESIGNPATH_GIVEN, data[0] % FUZZ_EVENTS, NULL, 0},
                                 {DESIGNPATH_WHEN, data[1] % FUZZ_EVENTS, NULL, 0},
                                 {DESIGNPATH_THEN, data[2] % FUZZ_EVENTS, &field, 1},
                                 {DESIGNPATH_NEVER, data[3] % FUZZ_EVENTS, NULL, 0}};
    designpath_example example = {.rule = 1, .events = &events[data[4] % 2u], .event_count = 4u - data[4] % 2u};
    designpath_set set = {.examples = &example, .rules = rules, .example_count = 1, .rule_count = 2};
    size_t used = FUZZ_ASKED + make_design(data + FUZZ_ASKED, size - FUZZ_ASKED);
    for (; used + FUZZ_ROW <= size; used += FUZZ_ROW) add_row(data + used);
    g_first = *designpath_kit_follow(&g_kit, example.events, example.event_count);
    look_at(&g_first);
    simrng_seed(&random, size);
    designpath_kit_shuffle(&g_kit, &random);
    require(memcmp(&g_first, designpath_kit_follow(&g_kit, example.events, example.event_count), sizeof g_first) == 0);
    require(designpath_find_gaps(&g_kit.design, &set, &g_room, &g_gaps));
    require(g_gaps.rules.count == 1 && (g_gaps.left_out == 0) == (g_first.verdict >= DESIGNPATH_STUCK));
    return 0;
}
