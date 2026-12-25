#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/face/face.h"

static const rows_field look_columns[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Shelf"},
    {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Title"},
};
static const rows_field look_bare_columns[] = {{.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY}};
static const rows_table look_thing = {.columns = look_columns, .shape = 1, .column_count = 2};
static const rows_table look_bare = {.columns = look_bare_columns, .shape = 1, .column_count = 1};
static const uint16_t look_follow[] = {801};
static const uint16_t look_drop[] = {802};
static const uint16_t look_no_kind[] = {0};
static const char *const look_choices[] = {"open", "all"};
static const char *const look_twice[] = {"open", "open"};
static const char *const look_many[17] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q"};

static face_look look_collect(void) {
    return (face_look){.read = "library.shelves", .thing = &look_thing, .way = FACE_COLLECT, .class = FACE_QUIET};
}

static face_look look_chain(void) {
    return (face_look){.read = "library.shelves", .thing = &look_thing, .way = FACE_CHAIN, .class = FACE_QUIET, .first_module = "library_ask",
                       .follow = look_follow, .follow_count = 1, .drop = look_drop, .drop_count = 1};
}

static face_look look_never(void) {
    return (face_look){.read = "library.debts", .class = FACE_NEVER, .reason = "Names of readers are not on pages. Ask Claude."};
}

static void t_the_three_forms_of_a_look_are_sound(ctest_t *test) {
    face_look look = look_collect();
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    look = look_chain();
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    look.start = FACE_REQUEST;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    look = look_never();
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    CHECK_EQ_U64(test, face_look_check(NULL), FACE_LOOK_BROKEN);
}

static void t_a_look_names_a_family_and_a_read(ctest_t *test) {
    static const char *const bad[] = {NULL, "", "library", ".shelves", "library."};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        face_look look = look_collect();
        look.read = bad[index];
        CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    }
}

static void t_a_trace_class_is_one_of_four(ctest_t *test) {
    CHECK_EQ_U64(test, FACE_QUIET, 1);
    CHECK_EQ_U64(test, FACE_NOTED, 2);
    CHECK_EQ_U64(test, FACE_STORED, 3);
    CHECK_EQ_U64(test, FACE_NEVER, 4);
    for (uint8_t class = 0; class < 7; class++) {
        face_look look = look_collect();
        look.class = class;
        CHECK_EQ_U64(test, face_look_check(&look) == FACE_SOUND, class >= 1 && class <= 3);
    }
}

static void t_never_needs_a_reason_and_nothing_else(ctest_t *test) {
    static const char long_reason[] =
        "This reason has one byte more than a line under a read may have. That line is read on a small phone, so it stays short...";
    face_look look = look_never();
    look.reason = NULL;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_REASON);
    look.reason = long_reason;
    CHECK_EQ_U64(test, sizeof long_reason - 1, 121);
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_REASON);
    look.reason = long_reason + 1;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    look = look_never();
    look.thing = &look_thing;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_never();
    look.text_safe = true;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_collect();
    look.reason = "Why not";
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_REASON);
}

static void t_a_look_without_a_thing_is_text_only(ctest_t *test) {
    face_look look = look_collect();
    look.thing = NULL;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_THING);
    look.text_safe = true;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
}

static void t_every_column_of_a_thing_tells_label_rank_and_class(ctest_t *test) {
    face_look look = look_collect();
    look.thing = &look_bare;
    CHECK(test, rows_table_sound(&look_bare));
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_THING);
}

static void t_a_collect_has_nothing_of_a_chain(ctest_t *test) {
    face_look look = look_collect();
    look.first_module = "library_ask";
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_collect();
    look.start = FACE_REQUEST;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_collect();
    look.way = 3;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
}

static void t_a_chain_has_a_first_module_and_kinds_to_follow_or_drop(ctest_t *test) {
    face_look look = look_chain();
    look.first_module = NULL;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_chain();
    look.start = 2;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_chain();
    look.drop = look_follow;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_chain();
    look.follow = look_no_kind;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
    look = look_chain();
    look.drop = NULL;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_LOOK_BROKEN);
}

static bool look_takes(face_argument argument) {
    face_look look = look_collect();
    look.arguments = &argument;
    look.argument_count = 1;
    return face_look_check(&look) == FACE_SOUND;
}

static void t_each_kind_of_argument_has_its_own_limits(ctest_t *test) {
    CHECK(test, look_takes((face_argument){.name = "rows", .kind = FACE_ARGUMENT_NUMBER, .least = 1, .most = 40}));
    CHECK(test, !look_takes((face_argument){.name = "rows", .kind = FACE_ARGUMENT_NUMBER, .least = 2, .most = 1}));
    CHECK(test, look_takes((face_argument){.name = "night", .kind = FACE_ARGUMENT_NIGHT}));
    CHECK(test, !look_takes((face_argument){.name = "night", .kind = FACE_ARGUMENT_NIGHT, .most = 1}));
    CHECK(test, look_takes((face_argument){.name = "words", .kind = FACE_ARGUMENT_WORDS, .byte_limit = 1}));
    CHECK(test, !look_takes((face_argument){.name = "words", .kind = FACE_ARGUMENT_WORDS}));
    CHECK(test, !look_takes((face_argument){.name = "place", .kind = FACE_ARGUMENT_PLACE, .byte_limit = 1}));
}

static void t_an_argument_has_a_name_and_a_kind_up_to_seven(ctest_t *test) {
    CHECK(test, look_takes((face_argument){.name = "place", .kind = 7}));
    CHECK(test, !look_takes((face_argument){.name = "place", .kind = 8}));
    CHECK(test, !look_takes((face_argument){.name = "Place", .kind = 7}));
    CHECK(test, look_takes((face_argument){.name = "a_name_of_exactly_thirty_2_bytes", .kind = 7}));
    CHECK(test, !look_takes((face_argument){.name = "a_name_of_exactly_thirty_3_bytes_", .kind = 7}));
}

static void t_a_choice_has_one_to_16_values(ctest_t *test) {
    CHECK(test, look_takes((face_argument){.name = "show", .kind = FACE_ARGUMENT_CHOICE, .choices = look_choices, .choice_count = 2}));
    CHECK(test, look_takes((face_argument){.name = "show", .kind = FACE_ARGUMENT_CHOICE, .choices = look_many, .choice_count = 16}));
    CHECK(test, !look_takes((face_argument){.name = "show", .kind = FACE_ARGUMENT_CHOICE, .choices = look_many, .choice_count = 17}));
    CHECK(test, !look_takes((face_argument){.name = "show", .kind = FACE_ARGUMENT_CHOICE}));
    CHECK(test, !look_takes((face_argument){.name = "show", .kind = FACE_ARGUMENT_CHOICE, .choices = look_twice, .choice_count = 2}));
    CHECK(test, !look_takes((face_argument){.name = "night", .kind = FACE_ARGUMENT_NIGHT, .choices = look_choices, .choice_count = 2}));
}

static void t_an_argument_stands_once(ctest_t *test) {
    static const face_argument twice[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT}, {.name = "night", .kind = FACE_ARGUMENT_PLACE}};
    face_look look = look_collect();
    look.arguments = twice;
    look.argument_count = 1;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_SOUND);
    look.argument_count = 2;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_ARGUMENT_BROKEN);
    look.arguments = NULL;
    CHECK_EQ_U64(test, face_look_check(&look), FACE_ARGUMENT_BROKEN);
}

CTEST_SUITE("face_look", {"the_three_forms_of_a_look_are_sound", t_the_three_forms_of_a_look_are_sound},
            {"a_look_names_a_family_and_a_read", t_a_look_names_a_family_and_a_read},
            {"a_trace_class_is_one_of_four", t_a_trace_class_is_one_of_four},
            {"never_needs_a_reason_and_nothing_else", t_never_needs_a_reason_and_nothing_else},
            {"a_look_without_a_thing_is_text_only", t_a_look_without_a_thing_is_text_only},
            {"every_column_of_a_thing_tells_label_rank_and_class", t_every_column_of_a_thing_tells_label_rank_and_class},
            {"a_collect_has_nothing_of_a_chain", t_a_collect_has_nothing_of_a_chain},
            {"a_chain_has_a_first_module_and_kinds_to_follow_or_drop", t_a_chain_has_a_first_module_and_kinds_to_follow_or_drop},
            {"each_kind_of_argument_has_its_own_limits", t_each_kind_of_argument_has_its_own_limits},
            {"an_argument_has_a_name_and_a_kind_up_to_seven", t_an_argument_has_a_name_and_a_kind_up_to_seven},
            {"a_choice_has_one_to_16_values", t_a_choice_has_one_to_16_values},
            {"an_argument_stands_once", t_an_argument_stands_once})
