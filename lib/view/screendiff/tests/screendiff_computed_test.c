#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole computed_choice = {
    .head = "{'document':[{'id':'paid_t','component':'Text','text':{'@call':'juiChoose','args':{", .tail = "}}}]}"};

static void computed_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, 0);
    }
}

static void t_every_branch_that_changed_is_told(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"'if':{'@path':'x'},'then':'Paid','else':'Open'", "'if':{'@path':'x'},'then':'Sent','else':'Lost'",
         "\n- Words made from the data changed: \"Paid\" becomes \"Sent\".\n- Words made from the data changed: \"Open\" becomes \"Lost\"."},
        {"'then':'Paid','else':'Open','if':{'@path':'x'}", "'then':'Paid.','else':'Open','if':{'@path':'y'}",
         "\n- Words made from the data changed: \"Paid\" becomes \"Paid.\".\n"
         "- Words from the data changed: they come from \"y\" now, before from \"x\"."},
        {"'then':'Paid','else':{'@call':'juiChoose','args':{'then':'Open','else':'Lost'}}",
         "'then':'Paid','else':{'@call':'juiChoose','args':{'then':'Due','else':'Gone'}}",
         "\n- Words made from the data changed: \"Open\" becomes \"Due\".\n- Words made from the data changed: \"Lost\" becomes \"Gone\"."}};
    computed_check(test, &computed_choice, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_has_no_words_is_counted(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"'then':'${a}','else':1", "'then':'${b}','else':2", "\n- Words made from the data changed at 2 places: a text. (paid_t)"},
        {"'then':'Paid','more':1", "'then':'Sent'", "\n- Words made from the data changed: \"Paid\" becomes \"Sent\".\n- Words made from the data "
                                                    "changed: a text. (paid_t)"},
        {"'values':[1,2,3]", "'values':[1]", "\n- Words made from the data changed at 2 places: a text. (paid_t)"}};
    computed_check(test, &computed_choice, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_text_is_found_by_its_block(ctest_t *test) {
    static const screendiff_kit_whole titled = {
        .head = "{'title':'Earlier nights','document':[{'id':'paid_t','component':'Text','text':{'@call':'juiChoose','args':{", .tail = "}}}]}"};
    static const screendiff_kit_case cases[] = {
        {"'then':'${a}'", "'then':'${b}'", "\n- Words made from the data changed: a text in \"Earlier nights\". (paid_t)"}};
    computed_check(test, &titled, cases, sizeof cases / sizeof cases[0]);
    CHECK(test, core_str_eq(screendiff_words(&screendiff_kit_found, 0),
                            core_str_from_cstr("Words made from the data changed: a text in \"Earlier nights\".")));
}

CTEST_SUITE("screendiff_computed", {"every_branch_that_changed_is_told", t_every_branch_that_changed_is_told},
            {"what_has_no_words_is_counted", t_what_has_no_words_is_counted},
            {"a_text_is_found_by_its_block", t_a_text_is_found_by_its_block})
