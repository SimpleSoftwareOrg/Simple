#include <stdlib.h>
#include <string.h>

#include "lib/view/may/tests/may_kit.h"

#include "lib/mod/call/catalog/call_catalog.h"

enum { KIT_NEEDS_CAP = 16 };

static const may_area kit_rows[KIT_AREAS] = {
    {.number = 1, .name = "plants", .says = "What grows", .no_see = "no see plants", .no_change = "no change plants"},
    {.number = 2, .name = "tools", .says = "What digs", .no_see = "no see tools", .no_change = "no change tools"},
    {.number = 3, .name = "water", .says = "What flows", .no_see = "no see water", .no_change = "no change water"},
};

const may_areas *may_kit_areas(uint32_t armed) {
    static may_area rows[KIT_AREAS];
    static may_areas areas;
    for (uint32_t index = 0; index < KIT_AREAS; index++) {
        rows[index] = kit_rows[index];
        rows[index].armed = ((armed >> index) & 1u) != 0 ? 1 : 0;
    }
    areas = (may_areas){.rows = rows, .count = KIT_AREAS};
    return &areas;
}

const may_areas *may_kit_wide(void) {
    static may_area rows[KIT_WIDE];
    static may_areas areas;
    uint16_t number = 0;
    for (uint32_t index = 0; index < KIT_WIDE; index++) {
        number++;
        rows[index] = (may_area){.number = number, .armed = 1, .name = "wide", .says = "s", .no_see = "n", .no_change = "c"};
    }
    areas = (may_areas){.rows = rows, .count = KIT_WIDE};
    return &areas;
}

const may_needs *may_kit_needs(const may_need *rows, size_t count, uint32_t armed) {
    static may_need saved_rows[KIT_NEEDS_CAP];
    static const may_need *parts[1];
    static size_t counts[1];
    static may_needs needs;
    if (rows != NULL) {
        if (count > KIT_NEEDS_CAP) abort();
        if (count > 0u) memcpy(saved_rows, rows, count * sizeof *saved_rows);
        parts[0] = saved_rows;
    } else {
        parts[0] = NULL;
    }
    counts[0] = count;
    needs = (may_needs){.parts = parts, .part_counts = counts, .part_count = 1, .areas = may_kit_areas(armed)};
    return &needs;
}

may_person *may_kit_person(uint8_t flags) {
    static may_person people[KIT_PEOPLE];
    static uint32_t made;
    may_person *person = &people[made % KIT_PEOPLE];
    made++;
    *person = (may_person){.person = 4, .flags = flags};
    return person;
}

void may_kit_give(may_person *person, uint16_t area, uint8_t level, int64_t until_s) {
    if (person->count >= MAY_RIGHTS_MAX) return;
    person->rights[person->count] = (may_right){.area = area, .level = level, .until_s = until_s};
    person->count++;
}

may_person *may_kit_holder(uint16_t area, uint8_t level, int64_t until_s) {
    may_person *person = may_kit_person(MAY_IS_ACTIVE);
    may_kit_give(person, area, level, until_s);
    return person;
}

may_asking may_kit_asks(const may_person *person, uint8_t door) {
    return (may_asking){.person = person, .now_s = KIT_NOW, .caller = CALL_CALLER_PERSON, .door = door};
}
