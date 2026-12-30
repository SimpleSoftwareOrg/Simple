#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole deed_event = {.head = "{'document':[{'id':'go','component':'Button','child':'words','action':{'event':",
                                                .tail = "}},{'id':'words','component':'Text','text':'Go'}]}"};
static const screendiff_kit_whole deed_context = {
    .head = "{'document':[{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.approve','context':",
    .tail = "}}},{'id':'words','component':'Text','text':'Go'}]}"};
static const screendiff_kit_whole deed_checks = {
    .head = "{'document':[{'id':'go','component':'Button','child':'words'", .tail = "},{'id':'words','component':'Text','text':'Go'}]}"};

static void deed_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, screendiff_kit_found.count);
    }
}

static void t_what_a_press_does(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'name':'post.approve'}", "{'name':'post.stop'}", "\n- The button \"Go\" does \"Stop\" now, before: does \"Approve\"."},
        {"{'name':'post.approve'}", "{'name':'some.deed'}", "\n- The button \"Go\" does \"some.deed\" now, before: does \"Approve\"."},
        {"{'name':'_go','context':{'to':{'@path':'to_night'}}}", "{'name':'_go','context':{'to':'link:our_site'}}",
         "\n- The button \"Go\" leads to the page \"our site\" outside now, before: leads to the night."},
        {"{'name':'_go','context':{'to':{'@path':'to'}}}", "{'name':'_go','context':{'to':{'@path':'x'}}}",
         "\n- The button \"Go\" leads where \"x\" says now, before: leads where its row says."},
        {"{'name':'_back'}", "{'name':'_again'}", "\n- The button \"Go\" reads the page again now, before: goes back."},
        {"{'name':'_next'}", "{'name':'_first'}", "\n- The button \"Go\" goes back to the first now, before: shows more."},
        {"{'name':'_press'}", "{'name':'post.stop'}", "\n- The button \"Go\" does \"Stop\" now, before: does what its row says."},
        {"{'name':'_back','thing':1}", "{'name':'_back','thing':2}", "\n- What the button \"Go\" does changed."}};
    deed_check(test, &deed_event, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_press_sends_along(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'how_many':1}", "{'how_many':2}", "\n- The button \"Go\" sends how many 2 now, before 1."},
        {"{'id':{'@path':'id'}}", "{'id':{'@path':'other_id'}}",
         "\n- The button \"Go\" sends id from \"other id\" of its row now, before from \"id\" of its row."},
        {"{}", "{'how_many':2}", "\n- The button \"Go\" sends how many 2 now, before not at all."},
        {"{'how_many':2}", "{}", "\n- The button \"Go\" no longer sends how many, before 2."}};
    deed_check(test, &deed_context, cases, sizeof cases / sizeof cases[0]);
}

static void t_when_a_button_can_be_pressed(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'@checks':[{'condition':{'@path':'x'},'message':'Not yet.'}]", "\n- The button \"Go\" can be pressed only when \"x\" is yes now."},
        {",'@checks':[{'condition':{'@path':'x'},'message':'Not yet.'}]", ",'@checks':[{'condition':{'@path':'y'},'message':'Not yet.'}]",
         "\n- The button \"Go\" can be pressed only when \"y\" is yes now, before only when \"x\" is yes."},
        {",'@checks':[{'condition':{'@path':'x'},'message':'Not yet.'}]", "",
         "\n- The condition of the button \"Go\" is gone: it could be pressed only when \"x\" is yes."},
        {",'@checks':[{'condition':{'@path':'x'},'message':'Not yet.'}]", ",'@checks':[{'condition':{'@path':'x'},'message':'Read first.'}]",
         "\n- Where the button \"Go\" cannot be pressed it says \"Read first.\", before \"Not yet.\"."},
        {",'@checks':[{'condition':{'@path':'x'}}]", ",'@checks':[{'condition':{'@path':'x'}},{'condition':{'@path':'y'}}]",
         "\n- The button \"Go\" can be pressed under another condition now."},
        {"", ",'juiShown':{'@path':'x'}", "\n- \"Go\" is shown only when \"x\" is yes now."}};
    deed_check(test, &deed_checks, cases, sizeof cases / sizeof cases[0]);
}

static void t_buttons_that_come_and_go(ctest_t *test) {
    static const char without[] = "{'document':[{'id':'words','component':'Text','text':'Go'}]}";
    static const char with[] = "{'document':[{'id':'words','component':'Text','text':'Go'},{'id':'go','component':'Button','child':'words',"
                               "'action':{'event':{'name':'post.approve'}}}]}";
    CHECK_EQ_STR(test, screendiff_kit_told(false, without, with),
                 "\n- The button \"Go\" is new: it does \"Approve\".\n- The way it is drawn changed: 1 part is new.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_STR(test, screendiff_kit_told(false, with, without),
                 "\n- The button \"Go\" is no longer there (it does \"Approve\").\n- The way it is drawn changed: 1 part is gone.");
}

static void t_a_button_is_named_by_its_words(ctest_t *test) {
    static const screendiff_kit_whole named = {.head = "{'document':[{'id':'go_on','component':'Button','action':{'event':{'name':'_back'}}", .tail = "]}"};
    static const char gone[] = "{'document':[{'id':'words','component':'Text','text':'Go'},{'id':'row'}]}";
    CHECK_EQ_STR(test, screendiff_kit_member(&named, ",'@accessibility':{'label':'Way out'}}",
                                             ",'@accessibility':{'label':'Way out'},'juiShown':{'@path':'x'}}"),
                 "\n- \"Way out\" is shown only when \"x\" is yes now.");
    CHECK_EQ_STR(test, screendiff_kit_member(&named, "}", ",'juiShown':{'@path':'x'}}"), "\n- \"go on\" is shown only when \"x\" is yes now.");
    CHECK(test, screendiff_kit_told(false, gone, "{'document':[{'id':'go_on','component':'Button','child':'row','action':{'event':{'name':'_back'}}},"
                                                 "{'id':'row','children':['words','open']},{'id':'words','text':{'@path':'x'}},"
                                                 "{'id':'open','text':'Open'}]}") != NULL);
    CHECK(test, core_str_eq(screendiff_words(&screendiff_kit_found, 0), core_str_from_cstr("The button \"go on\" is new: it goes back.")));
}

static void t_a_phone_can_have_its_own_button(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'go','child':'words','action':{'event':{'name':'_back'}}},{'id':'words','text':'Go'}]}",
                                           "{'document':[{'id':'go','child':'words','action':{'event':{'name':'_back'}}},{'id':'words','text':'Go'}],"
                                           "'narrow':[{'id':'go','child':'words','action':{'event':{'name':'_again'}}}]}"),
                 "\n- On a phone: The button \"Go\" reads the page again now, before: goes back.");
}

CTEST_SUITE("screendiff_deed", {"what_a_press_does", t_what_a_press_does}, {"what_a_press_sends_along", t_what_a_press_sends_along},
            {"when_a_button_can_be_pressed", t_when_a_button_can_be_pressed}, {"buttons_that_come_and_go", t_buttons_that_come_and_go},
            {"a_button_is_named_by_its_words", t_a_button_is_named_by_its_words},
            {"a_phone_can_have_its_own_button", t_a_phone_can_have_its_own_button})
