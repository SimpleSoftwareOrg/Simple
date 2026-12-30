#include "lib/ds/designfit/tests/designfit_kit.h"

#include <stddef.h>
#include <string.h>

enum { KIT_LAYOUT = 1000 };

void kit_add_part(kit_tree *tree, uint32_t parent, bool last, bool outside) {
    tree->parts[tree->part_count] = (designfit_part){.name = 100u - tree->part_count, .parent = parent, .last = last, .outside = outside};
    tree->part_count++;
}

void kit_add_line(kit_tree *tree, kit_row row) {
    tree->lines[tree->line_count] =
        (designfit_line){.layout = KIT_LAYOUT + row.event, .part = row.part, .event = row.event, .partner = row.partner, .way = row.way};
    tree->line_count++;
}

void kit_add_give(kit_tree *tree, uint32_t part, uint32_t on, uint32_t event) {
    tree->gives[tree->give_count] = (designfit_give){.part = part, .on = on, .event = event};
    tree->give_count++;
}

static void add_parts(kit_tree *tree) {
    kit_add_part(tree, DESIGNFIT_NONE, false, false);
    kit_add_part(tree, KIT_CLUB, false, false);
    kit_add_part(tree, KIT_CLUB, true, false);
    kit_add_part(tree, KIT_DOOR, true, false);
    kit_add_part(tree, KIT_DOOR, true, false);
    kit_add_part(tree, KIT_DOOR, true, true);
}

static void add_upper_lines(kit_tree *tree) {
    kit_add_line(tree, (kit_row){KIT_CLUB, KIT_SCAN, DESIGNFIT_IN, DESIGNFIT_NONE});
    kit_add_line(tree, (kit_row){KIT_CLUB, KIT_OPEN, DESIGNFIT_OUT, DESIGNFIT_NONE});
    kit_add_line(tree, (kit_row){KIT_DOOR, KIT_SCAN, DESIGNFIT_IN, KIT_CLUB});
    kit_add_line(tree, (kit_row){KIT_DOOR, KIT_LET_IN, DESIGNFIT_OUT, KIT_LIST});
    kit_add_line(tree, (kit_row){KIT_DOOR, KIT_REFUSED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    kit_add_line(tree, (kit_row){KIT_DOOR, KIT_OPEN, DESIGNFIT_OUT, KIT_CLUB});
    kit_add_line(tree, (kit_row){KIT_LIST, KIT_LET_IN, DESIGNFIT_IN, KIT_DOOR});
    kit_add_line(tree, (kit_row){KIT_LIST, KIT_COUNTED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
}

static void add_lower_lines(kit_tree *tree) {
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_SCAN, DESIGNFIT_IN, KIT_DOOR});
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_ASKED, DESIGNFIT_OUT, KIT_BOOK});
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_ANSWERED, DESIGNFIT_IN, KIT_BOOK});
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_LET_IN, DESIGNFIT_OUT, KIT_DOOR});
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_REFUSED, DESIGNFIT_RECORDED, DESIGNFIT_NONE});
    kit_add_line(tree, (kit_row){KIT_ENTRY, KIT_UNLOCK, DESIGNFIT_OUT, KIT_LOCK});
    kit_add_line(tree, (kit_row){KIT_BOOK, KIT_ASKED, DESIGNFIT_IN, KIT_ENTRY});
    kit_add_line(tree, (kit_row){KIT_BOOK, KIT_ANSWERED, DESIGNFIT_OUT, KIT_ENTRY});
    kit_add_line(tree, (kit_row){KIT_LOCK, KIT_UNLOCK, DESIGNFIT_IN, KIT_ENTRY});
    kit_add_line(tree, (kit_row){KIT_LOCK, KIT_OPEN, DESIGNFIT_OUT, KIT_DOOR});
}

void kit_sound(kit_tree *tree) {
    memset(tree, 0, sizeof *tree);
    add_parts(tree);
    add_upper_lines(tree);
    add_lower_lines(tree);
    kit_add_give(tree, KIT_ENTRY, KIT_SCAN, KIT_ASKED);
    kit_add_give(tree, KIT_BOOK, KIT_ASKED, KIT_ANSWERED);
    kit_add_give(tree, KIT_ENTRY, KIT_ANSWERED, KIT_LET_IN);
    kit_add_give(tree, KIT_ENTRY, KIT_ANSWERED, KIT_REFUSED);
    kit_add_give(tree, KIT_ENTRY, KIT_ANSWERED, KIT_UNLOCK);
    kit_add_give(tree, KIT_LOCK, KIT_UNLOCK, KIT_OPEN);
    kit_add_give(tree, KIT_LIST, KIT_LET_IN, KIT_COUNTED);
}

designfit_line *kit_line(kit_tree *tree, uint32_t part, uint32_t event, uint32_t partner) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        designfit_line *line = &tree->lines[place];
        if (line->part == part && line->event == event && line->partner == partner) return line;
    }
    return NULL;
}

void kit_drop_line(kit_tree *tree, uint32_t part, uint32_t event, uint32_t partner) {
    designfit_line *line = kit_line(tree, part, event, partner);
    if (line == NULL) return;
    tree->line_count--;
    *line = tree->lines[tree->line_count];
}

void kit_shuffle(kit_tree *tree, simrng_t *random) {
    for (uint32_t left = tree->line_count; left > 1; left--) {
        uint64_t other = simrng_below(random, left);
        designfit_line line = tree->lines[other];
        tree->lines[other] = tree->lines[left - 1u];
        tree->lines[left - 1u] = line;
    }
    for (uint32_t left = tree->give_count; left > 1; left--) {
        uint64_t other = simrng_below(random, left);
        designfit_give give = tree->gives[other];
        tree->gives[other] = tree->gives[left - 1u];
        tree->gives[left - 1u] = give;
    }
}

designfit_tree designfit_kit_view(const kit_tree *tree) {
    return (designfit_tree){.parts = tree->parts, .lines = tree->lines, .gives = tree->gives, .part_count = tree->part_count,
                            .line_count = tree->line_count, .give_count = tree->give_count};
}
