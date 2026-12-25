#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/face/face_deed.h"

enum { DEED_TEST_ROWS = 3, DEED_TEST_FIELDS = 65 };

typedef struct deed_book {
    face_deed rows[DEED_TEST_ROWS];
    face_field fields[DEED_TEST_FIELDS];
    const face_deed *parts[1];
    size_t counts[1];
    face_deeds deeds;
    face_deed_facts facts;
    face_deed_fault fault;
} deed_book;

static const face_field book_field = {.argument = "reason", .label = "Why", .kind = FACE_WORDS, .byte_limit = 52, .required = FACE_REQUIRED, .part = 1};
static const face_deed book_void = {.action = "cash.void", .verb = "Take back", .ask = "Take back cash entry 12 because it was entered twice.",
                                    .danger = FACE_ASKED_WITH_CARE, .twice = FACE_REFUSED, .finish = FACE_AT_ONCE, .proof_read = "cash.list",
                                    .fixed = {{"entry_id", "id"}}, .proof_arguments = {{"entry_id", "id"}},
                                    .proof_columns = {"direction", "amount", "counterparty", "state"}, .field_count = 1, .served = 1};
static const face_deed book_never = {.action = "cash.erase", .danger = FACE_NOT_OFFERED, .never_reason = "Nothing in the cash book is erased."};
static const face_deed book_unserved = {.action = "cash.add", .verb = "Enter", .ask = "Add 20 euro for ice to the cash book.",
                                        .danger = FACE_ASKED_WITH_CARE, .twice = FACE_BOOKS_TWICE, .finish = FACE_AT_ONCE, .numbered = 1};
static const face_deed_action book_actions[] = {
    {.name = "cash.list"}, {.name = "cash.void", .writes = true}, {.name = "cash.erase", .writes = true}, {.name = "cash.add", .writes = true}};
static const char *const book_kinds[] = {"door", "bar"};
static const face_deed_argument book_arguments[] = {
    {.action = "cash.void", .argument = "entry_id", .required = true},
    {.action = "cash.void", .argument = "reason", .byte_limit = 52, .required = true},
    {.action = "cash.void", .argument = "count", .low = 1, .high = 10},
    {.action = "cash.void", .argument = "kind", .choices = book_kinds, .choice_count = 2},
};
static const char *const book_looks[] = {"cash.list"};
static const char *const book_void_only[] = {"cash.void"};
static const face_deed_exact book_exact[] = {{"cash.void", "entry_id"}};

static face_deed *book_open(deed_book *book) {
    memset(book, 0, sizeof *book);
    book->rows[0] = book_void;
    book->rows[1] = book_never;
    book->rows[2] = book_unserved;
    book->fields[0] = book_field;
    book->counts[0] = DEED_TEST_ROWS;
    book->rows[0].fields = book->fields;
    book->parts[0] = book->rows;
    book->deeds = (face_deeds){.parts = book->parts, .part_counts = book->counts, .part_count = 1};
    book->facts = (face_deed_facts){.actions = book_actions, .action_count = 4, .arguments = book_arguments, .argument_count = 4,
                                    .exact = book_exact, .exact_count = 1, .looks = {book_looks, 1}, .tried = {book_void_only, 1},
                                    .places = {book_void_only, 1}};
    return &book->rows[0];
}

static face_deed_rc book_judged(deed_book *book) {
    book->fault = (face_deed_fault){0};
    face_deed_rc code = face_deeds_check(&book->deeds, &book->facts, &book->fault);
    return code == book->fault.code ? code : FACE_DEED_BAD_ROW;
}

static void t_the_sound_example_passes(ctest_t *test) {
    static deed_book book;
    book_open(&book);
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    CHECK(test, face_deed_named(&book.deeds, "cash.void") == &book.rows[0]);
    CHECK(test, face_deed_named(&book.deeds, "cash.list") == NULL);
}

static void t_every_changing_action_has_exactly_one_row(ctest_t *test) {
    static deed_book book;
    book_open(&book);
    book.counts[0] = 2;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NO_ROW);
    CHECK_EQ_STR(test, book.fault.action, "cash.add");
    book_open(&book);
    book.rows[2] = book_never;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TWO_ROWS);
    book_open(&book)->action = "cash.list";
    book.facts.actions = &book_actions[0];
    book.facts.action_count = 1;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NOT_A_CHANGE);
    book_open(&book);
    book.rows[1].never_reason = "";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NEVER_WITHOUT_REASON);
}

static void t_a_look_may_not_change_anything(ctest_t *test) {
    static const char *const looks[] = {"cash.list", "cash.void"};
    static const char *const unknown[] = {"cash.nothing"};
    static deed_book book;
    book_open(&book);
    book.facts.looks = (face_deed_names){looks, 2};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_LOOK_CHANGES);
    CHECK_EQ_STR(test, book.fault.action, "cash.void");
    book.facts.looks = (face_deed_names){unknown, 1};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_LOOK_CHANGES);
}

static void t_what_a_form_clears_was_shown_before(ctest_t *test) {
    static deed_book book;
    book_open(&book);
    book.fields[0].left_out = FACE_CLEARED;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_OLD_VALUE_UNSEEN);
    book.fields[0].left_out = FACE_WHOLE_LIST;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_OLD_VALUE_UNSEEN);
    book.fields[0].from_column = "note";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
}

static void t_what_books_twice_has_a_number_and_a_question(ctest_t *test) {
    static deed_book book;
    book_open(&book);
    book.rows[2].numbered = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BOOKS_WITHOUT_NUMBER);
    book.rows[2].numbered = 1;
    book.rows[2].danger = FACE_DONE_AT_ONCE;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BOOKS_UNASKED);
}

static void t_the_gravest_actions_warn_and_ask_for_a_word(ctest_t *test) {
    static deed_book book;
    face_deed *deed = book_open(&book);
    deed->danger = FACE_TYPED_FIRST;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NO_WARNING);
    deed->warning = "This cannot be undone.";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TYPED_WRONG);
    deed->typed = "amount";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    deed->danger = FACE_ASKED_WITH_CARE;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TYPED_WRONG);
    deed->raise[0] = (face_raise){.argument = "reason", .danger = FACE_TYPED_FIRST};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    deed->warning = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NO_WARNING);
}

static void book_add_field(deed_book *book, face_field field) {
    book->fields[book->rows[0].field_count] = field;
    book->rows[0].field_count++;
}

static void t_fields_never_take_more_than_the_action(ctest_t *test) {
    static const face_choice choices[] = {{"door", "Door"}, {"bar", "Bar"}, {"yard", "Yard"}};
    static deed_book book;
    book_open(&book);
    book.fields[0].byte_limit = 53;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
    book_open(&book);
    book.fields[0].required = FACE_OPTIONAL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
    book_open(&book);
    book.fields[0].argument = "why";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
    book_open(&book);
    book_add_field(&book, (face_field){.argument = "count", .label = "How many", .kind = FACE_NUMBER, .low = 1, .high = 10, .part = 1});
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[1].high = 11;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
    book_open(&book);
    book_add_field(&book, (face_field){.argument = "kind", .label = "Where", .kind = FACE_CHOICE, .choices = choices, .choice_count = 2, .part = 1});
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[1].choice_count = 3;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
}

static void t_ids_go_along_and_come_from_a_column(ctest_t *test) {
    static deed_book book;
    face_deed *deed = book_open(&book);
    deed->fixed[0].column = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_FIXED_WITHOUT_COLUMN);
    deed->fixed[0] = (face_fixed){0};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_ID_NOT_SENT);
    book.facts.exact_count = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SCHEMA_DIFFERS);
}

static void book_fill_fields(deed_book *book, uint16_t count) {
    static const char *const names[] = {"a01", "a02", "a03", "a04", "a05", "a06", "a07", "a08", "a09", "a10", "a11", "a12", "a13", "a14", "a15"};
    face_deed *deed = book_open(book);
    for (uint16_t index = 0; index < count; index++) {
        book->fields[index] = book_field;
        book->fields[index].argument = names[index];
    }
    deed->field_count = count;
    deed->served = 0;
}

static void t_fourteen_fields_are_the_most_at_one_time(ctest_t *test) {
    static const face_choice choices[] = {{"door", "Door"}, {"bar", "Bar"}};
    static deed_book book;
    book_fill_fields(&book, 14);
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book_fill_fields(&book, 15);
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TOO_MANY_FIELDS);
    book.fields[14].part = 2;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[14].part = 1;
    book.fields[0] = (face_field){.argument = "a01", .label = "Where", .kind = FACE_CHOICE, .choices = choices, .choice_count = 2, .part = 1};
    book.fields[13].when = (face_when){"a01", "door"};
    book.fields[14].when = (face_when){"a01", "bar"};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[14].when.value = "door";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TOO_MANY_FIELDS);
    book.fields[14].when.value = "bar";
    book.fields[0].kind = FACE_CHOICES;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TOO_MANY_FIELDS);
}

static face_deed_rc book_raised(uint8_t danger, face_raise raise) {
    static deed_book book;
    face_deed *deed = book_open(&book);
    deed->danger = danger;
    if (danger == FACE_TYPED_FIRST || raise.danger == FACE_TYPED_FIRST) {
        deed->warning = "This cannot be undone.";
        deed->typed = "amount";
    }
    deed->raise[0] = raise;
    return book_judged(&book);
}

static void t_danger_falls_only_by_switching_off(ctest_t *test) {
    CHECK_EQ_U64(test, book_raised(3, (face_raise){.argument = "reason", .value = "false", .danger = 1}), FACE_DEED_SOUND);
    CHECK_EQ_U64(test, book_raised(2, (face_raise){.argument = "reason", .value = "false", .danger = 1}), FACE_DEED_SOUND);
    CHECK_EQ_U64(test, book_raised(1, (face_raise){.argument = "reason", .danger = 2}), FACE_DEED_SOUND);
    CHECK_EQ_U64(test, book_raised(3, (face_raise){.argument = "reason", .value = "false", .danger = 2}), FACE_DEED_RAISE_WRONG);
    CHECK_EQ_U64(test, book_raised(3, (face_raise){.argument = "reason", .value = "true", .danger = 1}), FACE_DEED_RAISE_WRONG);
    CHECK_EQ_U64(test, book_raised(3, (face_raise){.argument = "reason", .danger = 1}), FACE_DEED_RAISE_WRONG);
    CHECK_EQ_U64(test, book_raised(1, (face_raise){.argument = "reason", .value = "false", .danger = 0}), FACE_DEED_RAISE_WRONG);
    CHECK_EQ_U64(test, book_raised(1, (face_raise){.argument = "amount", .danger = 2}), FACE_DEED_RAISE_WRONG);
}

static void t_words_for_people_hold_no_word_of_ours(ctest_t *test) {
    static const char *const ours[] = {"agent",  "Tool",   "an argument", "MCP",       "Screens", "a panel.",
                                       "widget", "Layout", "dashboards",  "by default", "tool-box"};
    static const char *const fine[] = {"toolmaker", "agency", "Take back", "", "screened", "1,250.00"};
    static deed_book book;
    for (size_t index = 0; index < sizeof ours / sizeof *ours; index++) CHECK(test, !face_deed_word_for_people(ours[index]));
    for (size_t index = 0; index < sizeof fine / sizeof *fine; index++) CHECK(test, face_deed_word_for_people(fine[index]));
    book_open(&book)->verb = "Use the tool";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_WORD_NOT_FOR_PEOPLE);
    book_open(&book);
    book.fields[0].hint = "As on the screen";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_WORD_NOT_FOR_PEOPLE);
    book_open(&book);
    book.rows[1].never_reason = "Only an agent does this.";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_WORD_NOT_FOR_PEOPLE);
}

static void t_money_says_cents_or_euro(ctest_t *test) {
    static deed_book book;
    book_open(&book)->served = 0;
    book.fields[0] = (face_field){.argument = "amount", .label = "Amount", .kind = FACE_MONEY, .high = 100, .part = 1};
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_MONEY_WITHOUT_UNIT);
    book.fields[0].unit = FACE_UNIT_HOURS;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_MONEY_WITHOUT_UNIT);
    book.fields[0].unit = FACE_UNIT_EURO;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
}

static void t_the_way_back_is_served(ctest_t *test) {
    static deed_book book;
    book_open(&book)->undo = "cash.nothing";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_UNDO_NOT_SERVED);
    book.rows[0].undo = "cash.erase";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_UNDO_NOT_SERVED);
    book.rows[0].undo = "cash.add";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_UNDO_NOT_SERVED);
    book.rows[0].served = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
}

static void t_without_a_state_before_a_repeat_must_not_pass(ctest_t *test) {
    static deed_book book;
    face_deed *deed = book_open(&book);
    deed->proof_read = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    deed->twice = FACE_HARMLESS;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NO_STATE_BEFORE);
}

static void t_a_button_was_tried_and_has_a_place(ctest_t *test) {
    static deed_book book;
    book_open(&book);
    book.facts.tried.count = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NOT_TRIED);
    book_open(&book);
    book.facts.places.count = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NO_PLACE);
    book.rows[0].served = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.rows[0].ask = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_NOT_SAID_HOW_TO_ASK);
}

static bool book_text(const void *state, const face_text_ask *ask, core_str_t *text) {
    *text = ask->row_id;
    return state != NULL;
}

static void t_an_old_long_text_can_be_fetched(ctest_t *test) {
    static deed_book book;
    face_deed *deed = book_open(&book);
    deed->served = 0;
    book.fields[0].kind = FACE_TEXT;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[0].from_column = "text";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TEXT_WRONG);
    deed->text_of = book_text;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book.fields[0].from_column = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_TEXT_WRONG);
}

static void t_a_row_stays_inside_its_limits(ctest_t *test) {
    static deed_book book;
    book_open(&book)->verb = "Twenty four letters here";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
    book_open(&book)->verb = "Twenty five letters here.";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
    book_open(&book)->verb = "";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
    book_open(&book)->danger = 5;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
    book_open(&book)->twice = 0;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
    book_open(&book)->finish = 3;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
    book_open(&book);
    book.rows[1].served = 1;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_ROW);
}

static face_deed_rc book_with_field(face_field field) {
    static deed_book book;
    book_open(&book)->served = 0;
    book.fields[0] = field;
    return book_judged(&book);
}

static void t_a_field_stays_inside_its_limits(ctest_t *test) {
    static const face_choice many[17] = {{"a", "A"}, {"b", "B"}, {"c", "C"}, {"d", "D"}, {"e", "E"}, {"f", "F"}, {"g", "G"}, {"h", "H"}, {"i", "I"},
                                         {"j", "J"}, {"k", "K"}, {"l", "L"}, {"m", "M"}, {"n", "N"}, {"o", "O"}, {"p", "P"}, {"q", "Q"}};
    face_field field = book_field;
    field.hint = "Eighty letters are the most that a hint may have, and this one has just so many.";
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_SOUND);
    field.hint = "Eighty letters are the most that a hint may have, and this one has just one more.";
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    field = book_field;
    field.kind = 15;
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    field = book_field;
    field.part = 3;
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    field = book_field;
    field.byte_limit = 0;
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    field = book_field;
    field.when.argument = "nothing";
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    field = (face_field){.argument = "kind", .label = "Where", .kind = FACE_CHOICE, .choices = many, .choice_count = 16, .part = 1};
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_SOUND);
    field.choice_count = 17;
    CHECK_EQ_U64(test, book_with_field(field), FACE_DEED_BAD_FIELD);
    CHECK_EQ_U64(test, book_with_field((face_field){.argument = "person", .label = "Who", .kind = FACE_PICK, .part = 1}), FACE_DEED_BAD_FIELD);
}

static void t_an_argument_stands_in_one_field_and_sixty_four_are_the_most(ctest_t *test) {
    static deed_book book;
    book_open(&book)->served = 0;
    book_add_field(&book, book_field);
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_FIELD);
    book_open(&book)->field_count = 65;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_FIELD);
    book_open(&book)->fields = NULL;
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_BAD_FIELD);
}

static void t_a_refusal_is_kept_only_with_a_reason(ctest_t *test) {
    static deed_book book;
    face_deed *row = book_open(&book);
    CHECK(test, row->refusal_open_reason == NULL);
    row->refusal_open_reason = "";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_OPEN_WITHOUT_REASON);
    CHECK_EQ_U64(test, book.fault.code, 26);
    row->refusal_open_reason = "It names only the number of the entry.";
    CHECK_EQ_U64(test, book_judged(&book), FACE_DEED_SOUND);
}

CTEST_SUITE("face_deed", {"the_sound_example_passes", t_the_sound_example_passes},
            {"every_changing_action_has_exactly_one_row", t_every_changing_action_has_exactly_one_row},
            {"a_look_may_not_change_anything", t_a_look_may_not_change_anything},
            {"what_a_form_clears_was_shown_before", t_what_a_form_clears_was_shown_before},
            {"what_books_twice_has_a_number_and_a_question", t_what_books_twice_has_a_number_and_a_question},
            {"the_gravest_actions_warn_and_ask_for_a_word", t_the_gravest_actions_warn_and_ask_for_a_word},
            {"fields_never_take_more_than_the_action", t_fields_never_take_more_than_the_action},
            {"ids_go_along_and_come_from_a_column", t_ids_go_along_and_come_from_a_column},
            {"fourteen_fields_are_the_most_at_one_time", t_fourteen_fields_are_the_most_at_one_time},
            {"danger_falls_only_by_switching_off", t_danger_falls_only_by_switching_off},
            {"words_for_people_hold_no_word_of_ours", t_words_for_people_hold_no_word_of_ours},
            {"money_says_cents_or_euro", t_money_says_cents_or_euro},
            {"the_way_back_is_served", t_the_way_back_is_served},
            {"without_a_state_before_a_repeat_must_not_pass", t_without_a_state_before_a_repeat_must_not_pass},
            {"a_button_was_tried_and_has_a_place", t_a_button_was_tried_and_has_a_place},
            {"an_old_long_text_can_be_fetched", t_an_old_long_text_can_be_fetched},
            {"a_row_stays_inside_its_limits", t_a_row_stays_inside_its_limits},
            {"a_field_stays_inside_its_limits", t_a_field_stays_inside_its_limits},
            {"an_argument_stands_in_one_field_and_sixty_four_are_the_most", t_an_argument_stands_in_one_field_and_sixty_four_are_the_most},
            {"a_refusal_is_kept_only_with_a_reason", t_a_refusal_is_kept_only_with_a_reason})
