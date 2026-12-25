#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/tests/drawn_kit.h"

enum { SHOWS_ID = 1, SHOWS_TITLE = 2, SHOWS_FEE = 4, SHOWS_READER = 8 };

static screenblock_need need_found;

static screenblock_fault need_derived(const drawn_kit *kit, uint64_t first, uint64_t second) {
    need_found = (screenblock_need){0};
    return screenblock_need_derive(&kit->drawn, drawn_kit_document(first, second), &kit->rights, &need_found);
}

static bool need_has(uint16_t area, uint8_t level) {
    for (uint32_t index = 0; index < need_found.term_count; index++) {
        if (need_found.terms[index].area == area) return need_found.terms[index].level == level;
    }
    return false;
}

static void t_the_classes_of_the_shown_columns_make_the_need(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_ID | SHOWS_TITLE, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_BASIC);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE | SHOWS_FEE, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_MONEY, 1));
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE | SHOWS_READER, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 2 && need_has(DRAWN_MONEY, 1) && need_has(DRAWN_READERS, 1));
}

static void t_a_column_sent_for_a_link_counts_as_shown(ctest_t *test) {
    static const char *const also[] = {"reader"};
    drawn_kit *kit = drawn_kit_begin();
    kit->sources[0].also = also;
    kit->sources[0].also_count = 1;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_READERS, 1));
}

static void t_the_needs_of_all_reads_come_together(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.source_count = 2;
    kit->reads[0].need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_CHANGE);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, SHOWS_TITLE), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 2 && need_has(DRAWN_SHELVES, 2) && need_has(DRAWN_MONEY, 1));
}

static void t_a_need_that_is_not_the_derived_one_stops_the_build(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    screendoc *doc = drawn_kit_document(SHOWS_FEE, 0);
    CHECK_EQ_U64(test, screenblock_need_check(&kit->row, &kit->drawn, doc, &kit->rights), SCREENBLOCK_SOUND);
    kit->row.need = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    CHECK_EQ_U64(test, screenblock_need_check(&kit->row, &kit->drawn, doc, &kit->rights), SCREENBLOCK_NEED_DIFFERS);
    kit->row.need = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_CHANGE);
    CHECK_EQ_U64(test, screenblock_need_check(&kit->row, &kit->drawn, doc, &kit->rights), SCREENBLOCK_NEED_DIFFERS);
    kit->row.need = drawn_kit_area(DRAWN_READERS, SCREENBLOCK_SEE);
    CHECK_EQ_U64(test, screenblock_need_check(&kit->row, &kit->drawn, doc, &kit->rights), SCREENBLOCK_NEED_DIFFERS);
}

static void t_an_owner_covers_every_other_need(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].need = (screenblock_need){.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL};
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE | SHOWS_READER, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_OWNER);
    CHECK_EQ_U64(test, need_found.term_count, 0);
    kit = drawn_kit_begin();
    kit->classes[ROWS_CLASS_MONEY - 1] = (screenblock_need){.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL};
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE | SHOWS_READER, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_OWNER);
}

static void t_own_stands_above_basic_and_below_an_area(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].need = (screenblock_need){.kind = SCREENBLOCK_OWN, .rule = SCREENBLOCK_ALL};
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_OWN);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_AREA);
}

static void t_either_of_two_areas_is_kept_or_covered_or_refused(ctest_t *test) {
    const screenblock_term money = {.area = DRAWN_MONEY, .level = SCREENBLOCK_SEE};
    const screenblock_term keys = {.area = DRAWN_KEYS, .level = SCREENBLOCK_SEE};
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].need = drawn_kit_two(SCREENBLOCK_ANY, money, keys);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.rule == SCREENBLOCK_ANY && need_found.term_count == 2);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.rule == SCREENBLOCK_ALL && need_found.term_count == 1 && need_has(DRAWN_MONEY, 1));
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_READER, 0), SCREENBLOCK_NEED_UNSAYABLE);
}

static void t_a_need_has_at_most_three_areas(ctest_t *test) {
    const screenblock_term shelves = {.area = DRAWN_SHELVES, .level = SCREENBLOCK_SEE};
    const screenblock_term keys = {.area = DRAWN_KEYS, .level = SCREENBLOCK_SEE};
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].need = drawn_kit_two(SCREENBLOCK_ALL, shelves, keys);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, 0), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.term_count, 3);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE | SHOWS_READER, 0), SCREENBLOCK_NEED_UNSAYABLE);
}

static void t_a_read_or_a_class_without_a_need_stops_the_build(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].read = "library.other";
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_NEED_MISSING);
    kit = drawn_kit_begin();
    kit->classes[ROWS_CLASS_STAFF - 1] = (screenblock_need){0};
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_NEED_MISSING);
    kit = drawn_kit_begin();
    kit->rights.class_count = 8;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_NEED_MISSING);
}

static void t_a_document_with_other_sources_stops_the_build(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_DOCUMENT_DIFFERS);
    kit->sources[0].name = "lones";
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, 0), SCREENBLOCK_DOCUMENT_DIFFERS);
}

static void joined_fill(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, DRAWN_JOINED);
}

static void t_a_joined_list_needs_what_every_column_of_its_sources_needs(ctest_t *test) {
    const screendoc_read read = {.name = "joined", .table = &drawn_kit_joined};
    drawn_kit *kit = drawn_kit_begin();
    screendoc *doc = drawn_kit_document(SHOWS_TITLE, 0);
    kit->drawn.join = joined_fill;
    kit->drawn.joined = &drawn_kit_joined;
    CHECK_EQ_U64(test, screenblock_need_derive(&kit->drawn, doc, &kit->rights, &need_found), SCREENBLOCK_DOCUMENT_DIFFERS);
    doc->sources[0].read = &read;
    CHECK_EQ_U64(test, screenblock_need_derive(&kit->drawn, doc, &kit->rights, &need_found), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 2 && need_has(DRAWN_MONEY, 1) && need_has(DRAWN_READERS, 1));
}

static void t_a_joined_list_needs_what_its_own_columns_need(ctest_t *test) {
    static const rows_field columns[] = {
        {.name = "shelf", .shape = DRAWN_JOINED, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_ACCOUNT, .label = "Shelf"}};
    static const rows_table joined = {.columns = columns, .shape = DRAWN_JOINED, .column_count = 1};
    const screendoc_read read = {.name = "joined", .table = &joined};
    drawn_kit *kit = drawn_kit_begin();
    screendoc *doc = drawn_kit_document(1, 0);
    doc->sources[0].read = &read;
    kit->drawn.join = joined_fill;
    kit->drawn.joined = &joined;
    kit->classes[ROWS_CLASS_ACCOUNT - 1] = drawn_kit_area(DRAWN_KEYS, SCREENBLOCK_SEE);
    CHECK_EQ_U64(test, screenblock_need_derive(&kit->drawn, doc, &kit->rights, &need_found), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 3 && need_has(DRAWN_KEYS, 1));
}

static void t_either_of_two_areas_is_not_covered_by_a_lower_level(ctest_t *test) {
    const screenblock_term money = {.area = DRAWN_MONEY, .level = SCREENBLOCK_CHANGE};
    const screenblock_term keys = {.area = DRAWN_KEYS, .level = SCREENBLOCK_SEE};
    drawn_kit *kit = drawn_kit_begin();
    kit->reads[0].need = drawn_kit_two(SCREENBLOCK_ANY, money, keys);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, 0), SCREENBLOCK_NEED_UNSAYABLE);
    kit->classes[ROWS_CLASS_MONEY - 1] = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_CHANGE);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_FEE, 0), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_MONEY, 2));
}

static void t_two_levels_of_one_area_become_the_higher_one(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.source_count = 2;
    kit->reads[0].need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_SEE);
    kit->reads[1].need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_CHANGE);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_SHELVES, 2));
    kit->reads[0].need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_CHANGE);
    kit->reads[1].need = drawn_kit_area(DRAWN_SHELVES, SCREENBLOCK_SEE);
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_SHELVES, 2));
}

static void t_a_value_handed_to_a_later_read_counts_as_shown(ctest_t *test) {
    static const face_from from[] = {{.argument = "reader", .source = "loans", .column = "reader"}};
    static const face_from unknown[] = {{.argument = "reader", .source = "loans", .column = "nobody"}};
    static const face_from own[] = {{.argument = "reader", .source = "returns", .column = "reader"}};
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.source_count = 2;
    kit->reads[1].need = kit->reads[0].need;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_SOUND);
    CHECK_EQ_U64(test, need_found.kind, SCREENBLOCK_BASIC);
    kit->sources[1].from = from;
    kit->sources[1].from_count = 1;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_SOUND);
    CHECK(test, need_found.term_count == 1 && need_has(DRAWN_READERS, 1));
    kit->sources[1].from = unknown;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_DOCUMENT_DIFFERS);
    kit->sources[1].from = own;
    CHECK_EQ_U64(test, need_derived(kit, SHOWS_TITLE, SHOWS_TITLE), SCREENBLOCK_DOCUMENT_DIFFERS);
}

static void t_a_need_is_sound_with_terms_exactly_for_areas(ctest_t *test) {
    screenblock_need need = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_SEE);
    CHECK(test, screenblock_need_sound(&need));
    need.terms[0].level = 3;
    CHECK(test, !screenblock_need_sound(&need));
    need = drawn_kit_area(0, SCREENBLOCK_SEE);
    CHECK(test, !screenblock_need_sound(&need));
    need = drawn_kit_two(SCREENBLOCK_ALL, (screenblock_term){.area = 1, .level = 1}, (screenblock_term){.area = 1, .level = 2});
    CHECK(test, !screenblock_need_sound(&need));
    need = drawn_kit_area(DRAWN_MONEY, SCREENBLOCK_SEE);
    need.kind = SCREENBLOCK_BASIC;
    CHECK(test, !screenblock_need_sound(&need));
    need = (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL};
    CHECK(test, !screenblock_need_sound(&need));
    need = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = 3};
    CHECK(test, !screenblock_need_sound(&need));
    CHECK(test, !screenblock_need_sound(NULL));
}

CTEST_SUITE("screenblock_need",
            {"the_classes_of_the_shown_columns_make_the_need", t_the_classes_of_the_shown_columns_make_the_need},
            {"a_column_sent_for_a_link_counts_as_shown", t_a_column_sent_for_a_link_counts_as_shown},
            {"the_needs_of_all_reads_come_together", t_the_needs_of_all_reads_come_together},
            {"a_need_that_is_not_the_derived_one_stops_the_build", t_a_need_that_is_not_the_derived_one_stops_the_build},
            {"an_owner_covers_every_other_need", t_an_owner_covers_every_other_need},
            {"own_stands_above_basic_and_below_an_area", t_own_stands_above_basic_and_below_an_area},
            {"either_of_two_areas_is_kept_or_covered_or_refused", t_either_of_two_areas_is_kept_or_covered_or_refused},
            {"a_need_has_at_most_three_areas", t_a_need_has_at_most_three_areas},
            {"a_read_or_a_class_without_a_need_stops_the_build", t_a_read_or_a_class_without_a_need_stops_the_build},
            {"a_document_with_other_sources_stops_the_build", t_a_document_with_other_sources_stops_the_build},
            {"a_joined_list_needs_what_every_column_of_its_sources_needs", t_a_joined_list_needs_what_every_column_of_its_sources_needs},
            {"a_need_is_sound_with_terms_exactly_for_areas", t_a_need_is_sound_with_terms_exactly_for_areas},
            {"a_joined_list_needs_what_its_own_columns_need", t_a_joined_list_needs_what_its_own_columns_need},
            {"either_of_two_areas_is_not_covered_by_a_lower_level", t_either_of_two_areas_is_not_covered_by_a_lower_level},
            {"two_levels_of_one_area_become_the_higher_one", t_two_levels_of_one_area_become_the_higher_one},
            {"a_value_handed_to_a_later_read_counts_as_shown", t_a_value_handed_to_a_later_read_counts_as_shown})
