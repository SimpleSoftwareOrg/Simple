#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/face/face.h"

static const rows_field source_columns[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Night"},
    {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Title"},
};
static const rows_table source_thing = {.columns = source_columns, .shape = 1, .column_count = 2};
static const rows_table source_idless = {.columns = source_columns + 1, .shape = 1, .column_count = 1};
static const face_argument source_arguments[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT},
                                                 {.name = "words", .kind = FACE_ARGUMENT_WORDS, .byte_limit = 9}};
static const face_look source_nights = {.read = "library.nights", .thing = &source_thing, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_look source_loans = {.read = "library.loans", .thing = &source_thing, .way = FACE_COLLECT, .class = FACE_QUIET,
                                       .arguments = source_arguments, .argument_count = 2};
static const face_look source_plain = {.read = "library.words", .thing = &source_idless, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_look source_never = {.read = "library.debts", .class = FACE_NEVER, .reason = "Ask Claude."};
static const face_look source_text = {.read = "library.rules", .way = FACE_COLLECT, .class = FACE_QUIET, .text_safe = true};

static const char *source_where;

static face_fault source_fault(face_from from) {
    const face_source sources[] = {{.name = "nights", .look = &source_nights}, {.name = "loans", .look = &source_loans, .from = &from, .from_count = 1},
                                   {.name = "later", .look = &source_nights}};
    source_where = NULL;
    return face_sources_check(sources, 3, &source_where);
}

static void t_an_argument_may_come_from_the_first_row_of_an_earlier_source(ctest_t *test) {
    CHECK_EQ_U64(test, source_fault((face_from){"night", "nights", "id"}), FACE_SOUND);
    CHECK(test, source_where == NULL);
}

static void t_a_source_that_names_a_later_one_or_itself_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, source_fault((face_from){"night", "later", "id"}), FACE_SOURCE_LATER);
    CHECK_EQ_STR(test, source_where, "loans");
    CHECK_EQ_U64(test, source_fault((face_from){"night", "loans", "id"}), FACE_SOURCE_LATER);
}

static void t_a_source_an_argument_or_a_column_that_is_not_there_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, source_fault((face_from){"night", "days", "id"}), FACE_SOURCE_UNKNOWN);
    CHECK_EQ_U64(test, source_fault((face_from){"day", "nights", "id"}), FACE_ARGUMENT_STRANGE);
    CHECK_EQ_U64(test, source_fault((face_from){"night", "nights", "number"}), FACE_SOURCE_COLUMN);
    CHECK_EQ_U64(test, source_fault((face_from){NULL, NULL, NULL}), FACE_SOURCE_UNKNOWN);
}

static void t_an_argument_has_one_source(ctest_t *test) {
    static const face_from both[] = {{"night", "nights", "id"}, {"night", "nights", "title"}};
    face_source sources[] = {{.name = "nights", .look = &source_nights}, {.name = "loans", .look = &source_loans, .from = both, .from_count = 2}};
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOURCE_BROKEN);
    sources[1].from_count = 1;
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOUND);
    sources[1].from = NULL;
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOURCE_BROKEN);
}

static void t_one_row_only_needs_an_id(ctest_t *test) {
    face_source source = {.name = "night", .look = &source_nights, .only = true};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOUND);
    source.look = &source_plain;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_ONLY);
    source.only = false;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOUND);
}

static void t_a_column_sent_beside_the_document_is_one_of_the_thing(ctest_t *test) {
    static const rows_list lists[] = {{.name = "guests", .shape = 2, .parent = 1}};
    static const rows_field columns[] = {
        {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = 1, .label = "Night"},
        {.name = "name", .shape = 2, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 5, .label = "Guest"}};
    static const rows_table thing = {.columns = columns, .lists = lists, .shape = 1, .column_count = 2, .list_count = 1};
    static const face_look look = {.read = "library.nights", .thing = &thing, .way = FACE_COLLECT, .class = FACE_QUIET};
    static const char *const good[] = {"id", "guests/name"};
    static const char *const bad[] = {"name", "guests/id", "guests", "guest/name", ""};
    face_source source = {.name = "nights", .look = &look, .also = good, .also_count = 2};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOUND);
    CHECK(test, face_column_named(&thing, core_str_from_cstr("guests/name")) == &columns[1]);
    CHECK(test, face_column_named(NULL, core_str_from_cstr("id")) == NULL);
    source.also_count = 1;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        source.also = &bad[index];
        CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_COLUMN);
    }
    source.also = NULL;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
}

static void t_an_argument_may_come_from_a_value_by_name(ctest_t *test) {
    face_given given[] = {{.argument = "night", .parameter = "days"}, {.argument = "night", .parameter = "night"}};
    face_source source = {.name = "one", .look = &source_loans, .given = given, .given_count = 1};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOUND);
    source.given_count = 2;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    source.given_count = 1;
    given[0].argument = "nothing";
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_ARGUMENT_STRANGE);
    given[0] = (face_given){.argument = "night", .parameter = "Days"};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    given[0] = (face_given){.argument = "night", .fixed = "7"};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOUND);
    given[0].parameter = "night";
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    given[0] = (face_given){.argument = "night", .fixed = ""};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    source.given = NULL;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
}

static void t_an_argument_comes_from_a_row_or_a_value_not_both(ctest_t *test) {
    static const face_from from[] = {{"night", "nights", "id"}};
    face_given given[] = {{.argument = "night", .parameter = "night"}};
    face_source sources[] = {{.name = "nights", .look = &source_nights},
                             {.name = "loans", .look = &source_loans, .from = from, .from_count = 1, .given = given, .given_count = 1}};
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOURCE_BROKEN);
    given[0].argument = "words";
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOUND);
}

static void t_a_source_is_a_look_with_rows(ctest_t *test) {
    face_source source = {.name = "debts", .look = &source_never};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    source.look = &source_text;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    source.look = NULL;
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
    source = (face_source){.name = "Debts", .look = &source_nights};
    CHECK_EQ_U64(test, face_sources_check(&source, 1, &source_where), FACE_SOURCE_BROKEN);
}

static void t_a_block_has_at_most_four_sources_of_different_names(ctest_t *test) {
    face_source sources[5] = {{.name = "one", .look = &source_nights}, {.name = "two", .look = &source_nights},
                              {.name = "three", .look = &source_nights}, {.name = "four", .look = &source_nights},
                              {.name = "five", .look = &source_nights}};
    CHECK_EQ_U64(test, face_sources_check(NULL, 0, &source_where), FACE_SOUND);
    CHECK_EQ_U64(test, face_sources_check(sources, 4, &source_where), FACE_SOUND);
    CHECK_EQ_U64(test, face_sources_check(sources, 5, &source_where), FACE_SOURCE_BROKEN);
    CHECK_EQ_U64(test, face_sources_check(NULL, 1, &source_where), FACE_SOURCE_BROKEN);
    sources[2].name = "one";
    CHECK_EQ_U64(test, face_sources_check(sources, 3, &source_where), FACE_SOURCE_BROKEN);
}

static void t_an_extra_source_is_not_the_first_and_nothing_asks_by_it(ctest_t *test) {
    const face_from from = {"night", "nights", "id"};
    face_source sources[] = {{.name = "nights", .look = &source_nights},
                             {.name = "loans", .look = &source_loans, .from = &from, .from_count = 1, .extra = true}};
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOUND);
    sources[1].extra = false;
    sources[0].extra = true;
    CHECK_EQ_U64(test, face_sources_check(sources, 2, &source_where), FACE_SOURCE_BROKEN);
    CHECK_EQ_STR(test, source_where, "nights");
}

static void t_a_value_of_an_extra_source_is_refused(ctest_t *test) {
    const face_from from = {"night", "more", "id"};
    face_source sources[] = {{.name = "nights", .look = &source_nights}, {.name = "more", .look = &source_nights},
                             {.name = "loans", .look = &source_loans, .from = &from, .from_count = 1}};
    CHECK_EQ_U64(test, face_sources_check(sources, 3, &source_where), FACE_SOUND);
    sources[1].extra = true;
    CHECK_EQ_U64(test, face_sources_check(sources, 3, &source_where), FACE_SOURCE_BROKEN);
    CHECK_EQ_STR(test, source_where, "loans");
}

CTEST_SUITE("face_source",
            {"an_argument_may_come_from_the_first_row_of_an_earlier_source", t_an_argument_may_come_from_the_first_row_of_an_earlier_source},
            {"a_source_that_names_a_later_one_or_itself_is_refused", t_a_source_that_names_a_later_one_or_itself_is_refused},
            {"a_source_an_argument_or_a_column_that_is_not_there_is_refused",
             t_a_source_an_argument_or_a_column_that_is_not_there_is_refused},
            {"an_argument_has_one_source", t_an_argument_has_one_source},
            {"one_row_only_needs_an_id", t_one_row_only_needs_an_id},
            {"a_column_sent_beside_the_document_is_one_of_the_thing", t_a_column_sent_beside_the_document_is_one_of_the_thing},
            {"an_argument_may_come_from_a_value_by_name", t_an_argument_may_come_from_a_value_by_name},
            {"an_argument_comes_from_a_row_or_a_value_not_both", t_an_argument_comes_from_a_row_or_a_value_not_both},
            {"a_source_is_a_look_with_rows", t_a_source_is_a_look_with_rows},
            {"a_block_has_at_most_four_sources_of_different_names", t_a_block_has_at_most_four_sources_of_different_names},
            {"an_extra_source_is_not_the_first_and_nothing_asks_by_it", t_an_extra_source_is_not_the_first_and_nothing_asks_by_it},
            {"a_value_of_an_extra_source_is_refused", t_a_value_of_an_extra_source_is_refused})
