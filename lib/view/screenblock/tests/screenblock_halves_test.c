#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/tests/drawn_kit.h"

static const screenblock_setting halves_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "books", .first = "8", .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
    {.key = "rows", .title = "How many", .counting_word = "books", .first = "8", .least = 3, .most = 40, .step = 1, .kind = SCREENBLOCK_NUMBER},
};

static void halves_fill(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, DRAWN_JOINED);
}

static screenblock_fault halves_fault(const drawn_kit *kit) {
    return screenblock_halves_check(&kit->row, &kit->drawn);
}

static void t_both_halves_of_a_block_agree(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
    kit->drawn.number = 2;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_HALVES_DIFFER);
    kit = drawn_kit_begin();
    kit->drawn.name = "lones";
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_HALVES_DIFFER);
    kit = drawn_kit_begin();
    kit->drawn.source_count = 2;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_HALVES_DIFFER);
    CHECK_EQ_U64(test, screenblock_halves_check(&kit->row, NULL), SCREENBLOCK_HALVES_DIFFER);
}

static void t_a_block_has_a_document(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.document = "";
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_DOCUMENT_MISSING);
    kit->drawn.document = NULL;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_DOCUMENT_MISSING);
}

static void t_a_block_has_at_most_three_sound_sources(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->row.reads = 3;
    kit->drawn.source_count = 3;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
    kit->row.reads = 4;
    kit->drawn.source_count = 4;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_WORDS_BROKEN);
    kit = drawn_kit_begin();
    kit->sources[0].name = "Loans";
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOURCES_BROKEN);
    kit = drawn_kit_begin();
    kit->row.reads = 0;
    kit->drawn.source_count = 0;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
}

static void t_only_a_join_takes_values_by_name(ctest_t *test) {
    static const face_argument arguments[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT}};
    static const face_given given[] = {{.argument = "night", .parameter = "night"}};
    drawn_kit *kit = drawn_kit_begin();
    face_look look = *kit->sources[0].look;
    look.arguments = arguments;
    look.argument_count = 1;
    kit->sources[0].look = &look;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
    kit->sources[0].given = given;
    kit->sources[0].given_count = 1;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_JOIN_BROKEN);
    kit->drawn.join = halves_fill;
    kit->drawn.joined = &drawn_kit_joined;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
}

static void t_a_join_and_its_columns_come_together(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.join = halves_fill;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_JOIN_BROKEN);
    kit->drawn.joined = &drawn_kit_joined;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_SOUND);
    kit->drawn.join = NULL;
    CHECK_EQ_U64(test, halves_fault(kit), SCREENBLOCK_JOIN_BROKEN);
}

static void t_says_has_at_most_80_bytes_and_a_title_40(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->row.says = "12345678901234567890123456789012345678901234567890123456789012345678901234567890";
    kit->row.title = "1234567890123456789012345678901234567890";
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_SOUND);
    kit->row.says = "123456789012345678901234567890123456789012345678901234567890123456789012345678901";
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
    kit = drawn_kit_begin();
    kit->row.title = "12345678901234567890123456789012345678901";
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
    kit->row.title = NULL;
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
}

static void t_a_block_has_a_number_a_name_and_a_sound_need(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->row.number = 0;
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
    kit = drawn_kit_begin();
    kit->row.name = "two__lines";
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
    kit = drawn_kit_begin();
    kit->row.need = (screenblock_need){0};
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_WORDS_BROKEN);
    CHECK_EQ_U64(test, screenblock_words_check(NULL), SCREENBLOCK_WORDS_BROKEN);
}

static void t_a_setting_stands_once(ctest_t *test) {
    drawn_kit *kit = drawn_kit_begin();
    kit->row.settings = halves_settings;
    kit->row.setting_count = 1;
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_SOUND);
    kit->row.setting_count = 2;
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_SETTING_BROKEN);
    kit->row.settings = NULL;
    CHECK_EQ_U64(test, screenblock_words_check(&kit->row), SCREENBLOCK_SETTING_BROKEN);
}

CTEST_SUITE("screenblock_halves", {"both_halves_of_a_block_agree", t_both_halves_of_a_block_agree},
            {"a_block_has_a_document", t_a_block_has_a_document},
            {"a_block_has_at_most_three_sound_sources", t_a_block_has_at_most_three_sound_sources},
            {"only_a_join_takes_values_by_name", t_only_a_join_takes_values_by_name},
            {"a_join_and_its_columns_come_together", t_a_join_and_its_columns_come_together},
            {"says_has_at_most_80_bytes_and_a_title_40", t_says_has_at_most_80_bytes_and_a_title_40},
            {"a_block_has_a_number_a_name_and_a_sound_need", t_a_block_has_a_number_a_name_and_a_sound_need},
            {"a_setting_stands_once", t_a_setting_stands_once})
