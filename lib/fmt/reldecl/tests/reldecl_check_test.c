#include "ctest/ctest.h"
#include "lib/fmt/reldecl/tests/reldecl_kit.h"

#define FEE "change fee.charged fee "
#define TEXT(words) {(words), sizeof(words) - 1u}

static const reldecl_name name_rows[] = {
    {.kind = TEXT("fee.charged"), .field = TEXT("fee")},
    {.kind = TEXT("fee.charged"), .field = TEXT("country")},
    {.kind = TEXT("fee.charged"), .field = TEXT("text"), .text = true},
    {.kind = TEXT("fee.waived")},
    {.kind = TEXT("order.sent"), .field = TEXT("price"), .input = true},
    {.kind = TEXT("order.sent"), .field = TEXT("note"), .text = true, .input = true},
    {.kind = TEXT("order.sent"), .field = TEXT("text"), .input = true},
    {.kind = TEXT("order.kept"), .field = TEXT("weight")},
};
static const reldecl_names names = {name_rows, sizeof name_rows / sizeof name_rows[0]};

static reldecl decl;
static reldecl_refusal why;
static reldecl_kit_text given;

static void fits(ctest_t *test, const char *rows, const reldecl_names *list) {
    bool right = reldecl_read(reldecl_kit_rows(&given, rows), &decl, &why) && reldecl_check(&decl, list, &why);
    CHECK_EQ_STR(test, right && reldecl_kit_is(&why, RELDECL_OK, 0, "") ? "" : rows, "");
}

static void refuses(ctest_t *test, const char *rows, reldecl_reason reason, const char *word) {
    bool right = reldecl_read(reldecl_kit_rows(&given, rows), &decl, &why) && !reldecl_check(&decl, &names, &why);
    CHECK_EQ_STR(test, right && reldecl_kit_is(&why, reason, 2, word) ? "" : rows, "");
}

static void refuses_example(ctest_t *test, const char *old, const char *new, const reldecl_refusal *wanted) {
    CHECK(test, reldecl_read(reldecl_kit_swapped(&given, RELDECL_EXAMPLE, old, new), &decl, &why));
    CHECK(test, !reldecl_check(&decl, &names, &why));
    CHECK(test, why.reason == wanted->reason && why.line == wanted->line && core_str_eq(why.word, wanted->word));
}

static void t_the_example_fits_its_catalog(ctest_t *test) {
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_FULL), &decl, &why));
    CHECK(test, reldecl_check(&decl, &names, &why));
    CHECK(test, reldecl_kit_is(&why, RELDECL_OK, 0, "") && why.word.ptr == NULL);
}

static void t_an_unknown_field_is_refused_with_its_line(ctest_t *test) {
    static const reldecl_refusal first = {RELDECL_UNKNOWN_FIELD, 2, TEXT("tip")};
    static const reldecl_refusal second = {RELDECL_UNKNOWN_FIELD, 3, TEXT("words")};
    refuses_example(test, "fee where", "tip where", &first);
    refuses_example(test, "text any", "words any", &second);
    refuses(test, FEE "from +1% to +2% of tip", RELDECL_UNKNOWN_FIELD, "tip");
    refuses(test, "change fee.waived price from +1 to +2", RELDECL_UNKNOWN_FIELD, "price");
}

static void t_an_unknown_kind_is_refused_with_its_line(ctest_t *test) {
    static const reldecl_refusal fourth = {RELDECL_UNKNOWN_KIND, 4, TEXT("fee.refund")};
    static const reldecl_refusal fifth = {RELDECL_UNKNOWN_KIND, 5, TEXT("fee.refund")};
    refuses_example(test, "new fee.waived", "new fee.refund", &fourth);
    refuses_example(test, "unread fee.waived", "unread fee.refund", &fifth);
    refuses(test, "change fee.refund fee any", RELDECL_UNKNOWN_KIND, "fee.refund");
}

static void t_any_is_for_texts_only(ctest_t *test) {
    refuses(test, FEE "any", RELDECL_NOT_A_TEXT, "fee");
    refuses(test, "change fee.charged text from +1 to +2", RELDECL_NOT_A_NUMBER, "text");
    refuses(test, "change fee.charged text from +1% to +2% of fee", RELDECL_NOT_A_NUMBER, "text");
}

static void t_a_condition_looks_into_the_input_too(ctest_t *test) {
    fits(test, FEE "where price=-3 from +1 to +2", &names);
    refuses(test, FEE "where weight=1 from +1 to +2", RELDECL_UNKNOWN_FIELD, "weight");
    refuses(test, FEE "where note=1 from +1 to +2", RELDECL_NOT_A_NUMBER, "note");
    refuses(test, FEE "where text=1 from +1 to +2", RELDECL_NOT_A_NUMBER, "text");
    refuses(test, FEE "where country=1 where price=2 where weight=3 from +1 to +2", RELDECL_UNKNOWN_FIELD, "weight");
    refuses(test, "change fee.charged text where weight=1 any", RELDECL_UNKNOWN_FIELD, "weight");
}

static void t_one_input_with_a_number_is_enough(ctest_t *test) {
    static const reldecl_name rows[] = {
        {.kind = TEXT("b.in"), .field = TEXT("size"), .input = true},
        {.kind = TEXT("a.one"), .field = TEXT("x")},
        {.kind = TEXT("b.in"), .field = TEXT("size"), .text = true, .input = true},
        {.kind = TEXT("c.in"), .field = TEXT("size"), .input = true},
    };
    static const reldecl_names text_first = {rows + 1, 3};
    static const reldecl_names number_first = {rows, 3};
    static const reldecl_names text_only = {rows + 1, 2};
    fits(test, "change a.one x where size=1 from +1 to +2", &text_first);
    fits(test, "change a.one x from +1% to +2% of size", &text_first);
    fits(test, "change a.one x where size=1 from +1 to +2", &number_first);
    fits(test, "change a.one x from +1% to +2% of size", &number_first);
    CHECK(test, !reldecl_check(&decl, &text_only, &why) && reldecl_kit_is(&why, RELDECL_NOT_A_NUMBER, 2, "size"));
}

static void t_an_empty_list_knows_no_kind(ctest_t *test) {
    static const reldecl_names nothing = {NULL, 0};
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, &why));
    CHECK(test, !reldecl_check(&decl, &nothing, &why) && reldecl_kit_is(&why, RELDECL_UNKNOWN_KIND, 2, "fee.charged"));
    fits(test, "time 4x\nplace a\nfigure b count worse up alarm 1", &nothing);
}

static void t_a_check_without_its_parts_is_refused(ctest_t *test) {
    static const reldecl_names broken = {NULL, 1};
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, &why));
    CHECK(test, !reldecl_check(&decl, &names, NULL));
    CHECK(test, !reldecl_check(NULL, &names, &why) && reldecl_kit_is(&why, RELDECL_BAD_ARGUMENT, 0, ""));
    CHECK(test, !reldecl_check(&decl, NULL, &why) && reldecl_kit_is(&why, RELDECL_BAD_ARGUMENT, 0, ""));
    CHECK(test, !reldecl_check(&decl, &broken, &why) && reldecl_kit_is(&why, RELDECL_BAD_ARGUMENT, 0, ""));
}

CTEST_SUITE("reldecl_check",
            {"the_example_fits_its_catalog", t_the_example_fits_its_catalog},
            {"an_unknown_field_is_refused_with_its_line", t_an_unknown_field_is_refused_with_its_line},
            {"an_unknown_kind_is_refused_with_its_line", t_an_unknown_kind_is_refused_with_its_line},
            {"any_is_for_texts_only", t_any_is_for_texts_only},
            {"a_condition_looks_into_the_input_too", t_a_condition_looks_into_the_input_too},
            {"one_input_with_a_number_is_enough", t_one_input_with_a_number_is_enough},
            {"an_empty_list_knows_no_kind", t_an_empty_list_knows_no_kind},
            {"a_check_without_its_parts_is_refused", t_a_check_without_its_parts_is_refused})
