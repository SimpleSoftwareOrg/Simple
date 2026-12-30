#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/worknote/tests/worknote_kit.h"

#define HEX15 "0123456789abcde"
#define HEX60 HEX15 HEX15 HEX15 HEX15
#define HEX63 HEX60 "012"
#define HEX64 HEX60 "0123"
#define HEX65 HEX60 "01234"
#define TWO "{\"what\":\"a\",\"why\":\"b\""
#define BIG_A16 "AAAAAAAAAAAAAAAA"

typedef struct refused_row {
    const char *file;
    worknote_field field;
} refused_row;

static worknote_reader reader;
static worknote note;
static worknote empty_note;
static kit_text file;

static bool good(core_str_t text) {
    worknote_refusal refusal = worknote_read(&reader, text, &note);
    return refusal.fault == WORKNOTE_GOOD && refusal.field == WORKNOTE_WHOLE;
}

static bool refused(core_str_t text, worknote_fault fault, worknote_field field) {
    worknote_refusal refusal = worknote_read(&reader, text, &note);
    return refusal.fault == fault && refusal.field == field;
}

static bool refused_text(const char *text, worknote_fault fault, worknote_field field) {
    return refused(core_str_from_cstr(text), fault, field);
}

static bool good_with(const char *old, const char *put) {
    return good(worknote_kit_changed(&file, old, put));
}

static bool refused_with(const char *old, const char *put, worknote_fault fault, worknote_field field) {
    return refused(worknote_kit_changed(&file, old, put), fault, field);
}

static core_str_t what_of(const char *sign) {
    kit_frame form = {"{\"why\":\"b\",\"what\":\"a", sign, "b\"}"};
    return worknote_kit_framed(&file, &form, 1);
}

static void t_a_whole_note_is_read(ctest_t *test) {
    CHECK_EQ_U64(test, worknote_kit_note().len, 424);
    CHECK(test, good(worknote_kit_note()));
    CHECK_EQ_U64(test, note.what.length, 42);
    CHECK_EQ_U64(test, note.why.length, 72);
    CHECK(test, note.why.bytes[31] == '\n');
    CHECK_EQ_U64(test, note.rejected_count, 2);
    CHECK_EQ_U64(test, note.rejected[0].length, 43);
    CHECK_EQ_U64(test, note.rejected[1].length, 50);
    CHECK_EQ_U64(test, note.claim_count, 1);
    CHECK_EQ_U64(test, note.claims[0].says.length, 27);
    CHECK_EQ_U64(test, note.claims[0].quote.length, 41);
    CHECK_EQ_U64(test, note.claims[0].source.length, 36);
    CHECK_EQ_U64(test, note.claims[0].place, 120);
    CHECK_EQ_STR(test, note.claims[0].quote.bytes, "the last number is read once at the start");
}

static void t_names_come_in_any_order(ctest_t *test) {
    CHECK(test, good(core_str_from_cstr("{\"claims\":[],\"rejected\":[],\"why\":\"b\",\"what\":\"a\"}")));
    CHECK(test, note.what.bytes[0] == 'a' && note.why.bytes[0] == 'b');
    CHECK(test, note.rejected_count == 0 && note.claim_count == 0);
    CHECK(test, good(core_str_from_cstr(TWO "}")));
    CHECK(test, note.rejected_count == 0 && note.claim_count == 0);
}

static void t_an_unknown_name_is_skipped(ctest_t *test) {
    static const kit_frame form = {"{\"extra\":{\"what\":[1,{}]},\"what\":\"a\",\"why\":\"b\",\"more\":\"", "x", "\"}"};
    CHECK(test, good(worknote_kit_framed(&file, &form, 1001)));
    CHECK_EQ_STR(test, note.what.bytes, "a");
    CHECK(test, good_with("\"place\": 120", "\"place\": 120, \"sure\": [true]"));
    CHECK_EQ_U64(test, note.claims[0].place, 120);
}

static void t_a_note_without_why_is_refused(ctest_t *test) {
    CHECK(test, refused_text("{\"what\":\"a\"}", WORKNOTE_MISSING, WORKNOTE_WHY));
    CHECK(test, refused_text("{\"why\":\"b\"}", WORKNOTE_MISSING, WORKNOTE_WHAT));
    CHECK(test, refused_text("{}", WORKNOTE_MISSING, WORKNOTE_WHAT));
    CHECK(test, refused_text("{\"what\":\"a\",\"why\":\"\"}", WORKNOTE_MISSING, WORKNOTE_WHY));
    CHECK(test, refused_text("{\"what\":\"a\",\"why\":\" \\n \"}", WORKNOTE_MISSING, WORKNOTE_WHY));
    CHECK_EQ_STR(test, worknote_field_name(WORKNOTE_WHY), "why");
}

static void t_a_wrong_kind_names_its_field(ctest_t *test) {
    static const refused_row rows[] = {{"{\"what\":\"a\",\"why\":7}", WORKNOTE_WHY},
                                       {"{\"what\":\"a\",\"why\":[\"b\"]}", WORKNOTE_WHY},
                                       {TWO ",\"rejected\":\"c\"}", WORKNOTE_REJECTED},
                                       {TWO ",\"rejected\":[1]}", WORKNOTE_REJECTED},
                                       {TWO ",\"claims\":{}}", WORKNOTE_CLAIMS},
                                       {TWO ",\"claims\":[\"c\"]}", WORKNOTE_CLAIMS},
                                       {"[]", WORKNOTE_WHOLE},
                                       {"\"a\"", WORKNOTE_WHOLE}};
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        CHECK(test, refused_text(rows[row].file, WORKNOTE_WRONG_KIND, rows[row].field));
    }
    CHECK(test, refused_with("120", "\"7\"", WORKNOTE_WRONG_KIND, WORKNOTE_PLACE));
}

static void t_a_name_twice_is_refused(ctest_t *test) {
    CHECK(test, refused_text("{\"what\":\"a\",\"what\":\"b\",\"why\":\"c\"}", WORKNOTE_TWICE, WORKNOTE_WHAT));
    CHECK(test, refused_text("{\"what\":\"a\",\"wh\\u0061t\":\"b\",\"why\":\"c\"}", WORKNOTE_TWICE, WORKNOTE_WHAT));
    CHECK(test, refused_with("\"place\": 120", "\"says\": \"x\"", WORKNOTE_TWICE, WORKNOTE_SAYS));
    CHECK(test, refused_with("120}]}", "120}],\"claims\":[]}", WORKNOTE_TWICE, WORKNOTE_CLAIMS));
}

static void t_a_claim_needs_three_texts(ctest_t *test) {
    CHECK(test, refused_with("\"says\": \"An item can be taken twice.\", ", "", WORKNOTE_MISSING, WORKNOTE_SAYS));
    CHECK(test, refused_with("\"quote\": \"the last number is read once at the start\", ", "", WORKNOTE_MISSING, WORKNOTE_QUOTE));
    CHECK(test, refused_with("\"source\": \"lib/queue/README.md@0123456789abcdef\", ", "", WORKNOTE_MISSING, WORKNOTE_SOURCE));
    CHECK(test, good_with(", \"place\": 120", ""));
    CHECK(test, note.claim_count == 1 && note.claims[0].place == 0);
}

static void t_a_place_is_a_whole_number(ctest_t *test) {
    static const char *const others[] = {"4294967296", "-1", "1.5", "1e2"};
    CHECK(test, good_with("120", "4294967295"));
    CHECK_EQ_U64(test, note.claims[0].place, 4294967295u);
    for (size_t row = 0; row < sizeof others / sizeof others[0]; row++) {
        CHECK(test, refused_with("120", others[row], WORKNOTE_BAD_PLACE, WORKNOTE_PLACE));
    }
    CHECK(test, refused_with("120", "007", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
}

static void t_a_broken_file_is_refused(ctest_t *test) {
    CHECK(test, refused_text("", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
    CHECK(test, refused_with("120}]}", "120}]", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
    CHECK(test, refused_with("120}]}", "120}]}x", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
    CHECK(test, refused_text(TWO ",\"x\":\"\xFF\"}", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
    CHECK(test, refused_with("\"place\": 120", "\"sure\": [[true]]", WORKNOTE_TOO_DEEP, WORKNOTE_WHOLE));
}

static void t_signs_that_show_nothing_are_refused(ctest_t *test) {
    static const char *const signs[] = {"\\t", "\\r", "\\u0000", "\x7F", "\xE2\x80\xAE", "\xE2\x80\x8B", "\xEF\xBB\xBF"};
    for (size_t row = 0; row < sizeof signs / sizeof signs[0]; row++) {
        CHECK(test, refused(what_of(signs[row]), WORKNOTE_BAD_SIGN, WORKNOTE_WHAT));
    }
}

static void t_other_signs_are_allowed(ctest_t *test) {
    static const char *const signs[] = {"\\n", "\xC3\xA9", "\xD0\xB6", "\xE2\x9C\x94\xEF\xB8\x8F"};
    for (size_t row = 0; row < sizeof signs / sizeof signs[0]; row++) CHECK(test, good(what_of(signs[row])));
    CHECK(test, refused(what_of("\xEF\xB8\x8F"), WORKNOTE_BAD_SIGN, WORKNOTE_WHAT));
}

static void t_the_two_forms_of_a_source(ctest_t *test) {
    static const char *const sources[] = {HEX64, "a@1234567", "a/b.c@1234567", "a@b@1234567", "a@" HEX64};
    for (size_t row = 0; row < sizeof sources / sizeof sources[0]; row++) {
        CHECK(test, good_with("lib/queue/README.md@0123456789abcdef", sources[row]));
        CHECK_EQ_STR(test, note.claims[0].source.bytes, sources[row]);
    }
}

static void t_other_sources_are_refused(ctest_t *test) {
    static const char *const sources[] = {HEX63,
                                          HEX65,
                                          BIG_A16 BIG_A16 BIG_A16 BIG_A16,
                                          "a@123456",
                                          "a@" HEX65,
                                          "@1234567",
                                          "a//b@1234567",
                                          "/a@1234567",
                                          "a/@1234567",
                                          "../a@1234567",
                                          "a/./b@1234567",
                                          "a b@1234567",
                                          "a@123456g",
                                          "a@1234567 ",
                                          "\xC3\xA9@1234567"};
    for (size_t row = 0; row < sizeof sources / sizeof sources[0]; row++) {
        CHECK(test, refused_with("lib/queue/README.md@0123456789abcdef", sources[row], WORKNOTE_BAD_SOURCE, WORKNOTE_SOURCE));
    }
}

static void t_a_refused_note_is_empty(ctest_t *test) {
    CHECK(test, good(worknote_kit_note()));
    CHECK(test, memcmp(&note, &empty_note, sizeof note) != 0);
    CHECK(test, refused_with("120}]}", "120}]}x", WORKNOTE_NOT_JSON, WORKNOTE_WHOLE));
    CHECK(test, memcmp(&note, &empty_note, sizeof note) == 0);
}

static void t_the_sizes_are_known(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(worknote), 6588);
    CHECK_EQ_U64(test, sizeof(worknote_reader), 1256);
    CHECK_EQ_STR(test, worknote_field_name(WORKNOTE_WHOLE), "note");
    CHECK_EQ_STR(test, worknote_field_name(WORKNOTE_FIELDS), "note");
}

CTEST_SUITE("worknote_read", {"a_whole_note_is_read", t_a_whole_note_is_read},
            {"names_come_in_any_order", t_names_come_in_any_order},
            {"an_unknown_name_is_skipped", t_an_unknown_name_is_skipped},
            {"a_note_without_why_is_refused", t_a_note_without_why_is_refused},
            {"a_wrong_kind_names_its_field", t_a_wrong_kind_names_its_field},
            {"a_name_twice_is_refused", t_a_name_twice_is_refused},
            {"a_claim_needs_three_texts", t_a_claim_needs_three_texts},
            {"a_place_is_a_whole_number", t_a_place_is_a_whole_number},
            {"a_broken_file_is_refused", t_a_broken_file_is_refused},
            {"signs_that_show_nothing_are_refused", t_signs_that_show_nothing_are_refused},
            {"other_signs_are_allowed", t_other_signs_are_allowed},
            {"the_two_forms_of_a_source", t_the_two_forms_of_a_source},
            {"other_sources_are_refused", t_other_sources_are_refused},
            {"a_refused_note_is_empty", t_a_refused_note_is_empty},
            {"the_sizes_are_known", t_the_sizes_are_known})
