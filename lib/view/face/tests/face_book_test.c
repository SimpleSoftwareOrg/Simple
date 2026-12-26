#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/face/face.h"

enum { BOOK_ARENA_BYTES = 65536, BOOK_LOOKS = 2, BOOK_ACTIONS = 3 };

static const char book_loans[] =
    "{\"type\":\"object\",\"properties\":{\"day\":{\"type\":\"string\"},\"state\":{\"type\":\"string\",\"enum\":[\"open\",\"all\"]},"
    "\"late\":{\"type\":\"boolean\"},\"words\":{\"type\":\"string\",\"maxLength\":40},"
    "\"rows\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":100}},\"required\":[\"day\"]}";
static const char book_plain[] = "{\"type\":\"object\"}";
static const char *const book_states[] = {"open", "all"};
static const char *const book_other_states[] = {"open", "none"};
static const char *const book_one_state[] = {"open"};
static const char *const book_switch[] = {"true", "false"};
static const char *const book_deeds[] = {"library.lend", "library.shelves"};
static const char *const book_strange_deed[] = {"library.burn"};
static const rows_field book_columns[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Loan"}};
static const rows_table book_thing = {.columns = book_columns, .shape = 1, .column_count = 1};

static _Alignas(16) unsigned char book_place[BOOK_ARENA_BYTES];
static const char *book_where;
static face_argument book_arguments[5];
static face_look book_looks[BOOK_LOOKS + 1];
static face_action book_actions[BOOK_ACTIONS];

static face_book book_begin(void) {
    book_arguments[0] = (face_argument){.name = "day", .kind = FACE_ARGUMENT_NIGHT, .required = true};
    book_arguments[1] = (face_argument){.name = "state", .kind = FACE_ARGUMENT_CHOICE, .choices = book_states, .choice_count = 2};
    book_arguments[2] = (face_argument){.name = "late", .kind = FACE_ARGUMENT_CHOICE, .choices = book_switch, .choice_count = 2};
    book_arguments[3] = (face_argument){.name = "words", .kind = FACE_ARGUMENT_WORDS, .byte_limit = 40};
    book_arguments[4] = (face_argument){.name = "rows", .kind = FACE_ARGUMENT_NUMBER, .least = 1, .most = 100};
    book_looks[0] = (face_look){.read = "library.loans", .thing = &book_thing, .way = FACE_COLLECT, .class = FACE_QUIET,
                                .arguments = book_arguments, .argument_count = 5};
    book_looks[1] = (face_look){.read = "library.shelves", .class = FACE_NEVER, .reason = "Not on a page yet. Ask Claude."};
    book_looks[2] = book_looks[1];
    book_actions[0] = (face_action){.name = "library.loans", .schema = book_loans, .read_only = true};
    book_actions[1] = (face_action){.name = "library.shelves", .schema = book_plain, .read_only = true};
    book_actions[2] = (face_action){.name = "library.lend", .schema = book_plain};
    return (face_book){.looks = book_looks, .deeds = book_deeds, .actions = book_actions, .look_count = BOOK_LOOKS, .deed_count = 1,
                       .action_count = BOOK_ACTIONS};
}

static face_fault book_fault(const face_book *book) {
    core_arena_t arena;
    book_where = "nowhere";
    if (!core_arena_init(&arena, book_place, sizeof book_place)) return FACE_LOOK_BROKEN;
    return face_book_check(book, &arena, &book_where);
}

static void t_every_action_with_one_row_is_sound(ctest_t *test) {
    face_book book = book_begin();
    CHECK_EQ_U64(test, book_fault(&book), FACE_SOUND);
    CHECK(test, book_where == NULL);
    CHECK(test, face_look_of(&book, core_str_from_cstr("library.shelves")) == &book_looks[1]);
    CHECK(test, face_look_of(&book, core_str_from_cstr("library.lend")) == NULL);
    CHECK(test, face_look_of(NULL, core_str_from_cstr("library.lend")) == NULL);
}

static void t_a_forgotten_action_stops_the_build(ctest_t *test) {
    face_book book = book_begin();
    book.look_count = 1;
    CHECK_EQ_U64(test, book_fault(&book), FACE_ACTION_FORGOTTEN);
    CHECK_EQ_STR(test, book_where, "library.shelves");
    book = book_begin();
    book.deed_count = 0;
    CHECK_EQ_U64(test, book_fault(&book), FACE_ACTION_FORGOTTEN);
    CHECK_EQ_STR(test, book_where, "library.lend");
}

static void t_an_action_with_two_rows_stops_the_build(ctest_t *test) {
    face_book book = book_begin();
    book.look_count = 3;
    CHECK_EQ_U64(test, book_fault(&book), FACE_ACTION_TWICE);
    CHECK_EQ_STR(test, book_where, "library.shelves");
}

static void t_a_look_never_names_an_action_that_changes(ctest_t *test) {
    face_book book = book_begin();
    book_actions[0].read_only = false;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_CHANGES);
    CHECK_EQ_STR(test, book_where, "library.loans");
    book = book_begin();
    book_actions[1].read_only = false;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_CHANGES);
    CHECK_EQ_STR(test, book_where, "library.shelves");
}

static void t_a_row_for_no_action_stops_the_build(ctest_t *test) {
    face_book book = book_begin();
    book_looks[0].read = "library.lones";
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_UNKNOWN);
    book = book_begin();
    book.deeds = book_strange_deed;
    CHECK_EQ_U64(test, book_fault(&book), FACE_DEED_UNKNOWN);
    CHECK_EQ_STR(test, book_where, "library.burn");
    book = book_begin();
    book.deed_count = 2;
    CHECK_EQ_U64(test, book_fault(&book), FACE_DEED_LOOKS);
}

static void t_never_without_a_reason_stops_the_build(ctest_t *test) {
    face_book book = book_begin();
    book_looks[1].reason = NULL;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_REASON);
    CHECK_EQ_STR(test, book_where, "library.shelves");
}

static void t_an_argument_the_action_does_not_take_is_strange(ctest_t *test) {
    face_book book = book_begin();
    book_arguments[3].name = "wordz";
    CHECK_EQ_U64(test, book_fault(&book), FACE_ARGUMENT_STRANGE);
}

static void t_an_argument_the_action_insists_on_may_not_be_missing(ctest_t *test) {
    face_book book = book_begin();
    book_looks[0].arguments = book_arguments + 1;
    book_looks[0].argument_count = 4;
    CHECK_EQ_U64(test, book_fault(&book), FACE_ARGUMENT_MISSING);
}

static face_fault book_differs(uint32_t place, face_argument argument) {
    face_book book = book_begin();
    book_arguments[place] = argument;
    return book_fault(&book);
}

static void t_required_choices_and_limits_agree_with_the_schema(ctest_t *test) {
    const face_argument state = {.name = "state", .kind = FACE_ARGUMENT_CHOICE, .choices = book_other_states, .choice_count = 2};
    const face_argument one = {.name = "state", .kind = FACE_ARGUMENT_CHOICE, .choices = book_one_state, .choice_count = 1};
    const face_argument late = {.name = "late", .kind = FACE_ARGUMENT_CHOICE, .choices = book_states, .choice_count = 2};
    CHECK_EQ_U64(test, book_differs(0, (face_argument){.name = "day", .kind = FACE_ARGUMENT_NIGHT}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(4, (face_argument){.name = "rows", .most = 100, .least = 1, .required = true}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(1, state), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(1, one), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(1, (face_argument){.name = "state", .kind = FACE_ARGUMENT_NIGHT}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(2, late), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(3, (face_argument){.name = "words", .kind = FACE_ARGUMENT_WORDS, .byte_limit = 41}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(3, (face_argument){.name = "words", .kind = FACE_ARGUMENT_WORDS, .byte_limit = 39}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(4, (face_argument){.name = "rows", .least = 1, .most = 101}), FACE_ARGUMENT_DIFFERS);
    CHECK_EQ_U64(test, book_differs(4, (face_argument){.name = "rows", .least = 0, .most = 100}), FACE_ARGUMENT_DIFFERS);
}

static void t_a_schema_that_is_no_object_is_told(ctest_t *test) {
    static const char *const bad[] = {NULL, "", "[]", "{\"type\":"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        face_book book = book_begin();
        book_actions[0].schema = bad[index];
        CHECK_EQ_U64(test, book_fault(&book), FACE_SCHEMA_BROKEN);
    }
}

static void t_a_book_without_its_lists_is_not_sound(ctest_t *test) {
    face_book book = book_begin();
    book.looks = NULL;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_BROKEN);
    book = book_begin();
    book.deeds = NULL;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_BROKEN);
    book = book_begin();
    book.action_count = 0;
    CHECK_EQ_U64(test, book_fault(&book), FACE_LOOK_BROKEN);
    CHECK_EQ_U64(test, book_fault(NULL), FACE_LOOK_BROKEN);
}

CTEST_SUITE("face_book", {"every_action_with_one_row_is_sound", t_every_action_with_one_row_is_sound},
            {"a_forgotten_action_stops_the_build", t_a_forgotten_action_stops_the_build},
            {"an_action_with_two_rows_stops_the_build", t_an_action_with_two_rows_stops_the_build},
            {"a_look_never_names_an_action_that_changes", t_a_look_never_names_an_action_that_changes},
            {"a_row_for_no_action_stops_the_build", t_a_row_for_no_action_stops_the_build},
            {"never_without_a_reason_stops_the_build", t_never_without_a_reason_stops_the_build},
            {"an_argument_the_action_does_not_take_is_strange", t_an_argument_the_action_does_not_take_is_strange},
            {"an_argument_the_action_insists_on_may_not_be_missing", t_an_argument_the_action_insists_on_may_not_be_missing},
            {"required_choices_and_limits_agree_with_the_schema", t_required_choices_and_limits_agree_with_the_schema},
            {"a_schema_that_is_no_object_is_told", t_a_schema_that_is_no_object_is_told},
            {"a_book_without_its_lists_is_not_sound", t_a_book_without_its_lists_is_not_sound})
