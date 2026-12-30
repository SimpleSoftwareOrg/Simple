#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole called_buttons = {
    .head = "{'document':[{'id':'a','text':'Doors'},{'id':'b','text':'Keys'},{'id':'c','text':{'@path':'x'}},"
            "{'id':'one','component':'Button','action':{'event':{'name':'post.stop'}}",
    .tail = "]}"};
static const screendiff_kit_whole called_words = {
    .head = "{'document':[{'id':'one','component':'Button','child':'row','action':{'event':{'name':'post.stop'}}},"
            "{'id':'row','children':['a','b']},{'id':'a','text':'Stop'},{'id':'b'",
    .tail = "}]}"};

static void called_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, screendiff_kit_found.count);
    }
}

static void t_a_button_with_other_words(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'child':'a'}", ",'child':'b'}", "\n- The button \"Doors\" is called \"Keys\" now. It still does \"Stop\"."},
        {",'child':'a'}", ",'child':'c'}", "\n- The button \"Doors\" carries other words now. It still does \"Stop\"."},
        {",'child':'c'}", ",'child':'a'}", "\n- The button \"Doors\" carries other words now. It still does \"Stop\"."},
        {",'@accessibility':{'label':'Out'}}", ",'@accessibility':{'label':'Way out'}}",
         "\n- The button \"Out\" is called \"Way out\" now. It still does \"Stop\"."}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *told = screendiff_kit_member(&called_buttons, cases[index].before, cases[index].after);
        CHECK(test, core_str_starts_with(core_str_from_cstr(told), core_str_from_cstr(cases[index].told)));
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
        CHECK_EQ_U64(test, screendiff_kit_found.count, 2);
    }
}

static void t_two_buttons_change_their_words(ctest_t *test) {
    static const screendiff_kit_whole two = {
        .head = "{'document':[{'id':'one','child':'a','action':{'event':{'name':'post.stop'}}},{'id':'two','child':'b',"
                "'action':{'event':{'name':'post.approve'}}},",
        .tail = "]}"};
    CHECK_EQ_STR(test, screendiff_kit_member(&two, "{'id':'a','text':'Stop'},{'id':'b','text':'Yes'}", "{'id':'a','text':'Yes'},{'id':'b','text':'Stop'}"),
                 "\n- The button \"Stop\" is called \"Yes\" now. It still does \"Stop\".\n"
                 "- The button \"Yes\" is called \"Stop\" now. It still does \"Approve\".");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
}

static void t_words_and_deed_change_together(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'one','child':'a','action':{'event':{'name':'post.stop'}}},{'id':'a','text':'Stop'}]}",
                                           "{'document':[{'id':'one','child':'a','action':{'event':{'name':'post.approve'}}},{'id':'a','text':'Yes'}]}"),
                 "\n- The button \"Stop\" is called \"Yes\" now.\n- The button \"Yes\" does \"Approve\" now, before: does \"Stop\".");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
}

static void t_the_other_words_in_a_button_weigh_too(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'text':'It can come back.'", ",'text':'It is gone for good.'", "\n- The words \"It can come back.\" become \"It is gone for good.\"."},
        {",'text':{'@call':'f','args':{'then':'It waits'}}", ",'text':{'@call':'f','args':{'then':'It is sent'}}",
         "\n- Words made from the data changed: \"waits\" becomes \"is sent\"."},
        {",'text':{'@path':'before'}", ",'text':{'@path':'until'}",
         "\n- Words from the data changed: they come from \"until\" now, before from \"before\"."}};
    called_check(test, &called_words, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'one','children':['a'],'action':{'event':{'name':'_back'}}},{'id':'a','text':'Go'}]}",
                                           "{'document':[{'id':'one','children':['a','b'],'action':{'event':{'name':'_back'}}},{'id':'a','text':'Go'},"
                                           "{'id':'b','text':'for good'}]}"),
                 "\n- The words \"for good\" are new.\n- The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_the_words_of_a_button_on_a_phone(ctest_t *test) {
    static const screendiff_kit_whole phone = {
        .head = "{'document':[{'id':'root','children':['one']},{'id':'one','child':'a','action':{'event':{'name':'_back'}}},{'id':'a','text':'Go back'}],"
                "'narrow':[{'id':'root','children':['one']}",
        .tail = "]}"};
    CHECK_EQ_STR(test, screendiff_kit_member(&phone, "", ",{'id':'a','text':'Away'}"),
                 "\n- On a phone: The button \"Go back\" is called \"Away\" now. It still goes back.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'one','child':'a','action':{'event':{'name':'_back'}}},{'id':'a','text':'Go'}],"
                                                  "'narrow':[{'id':'z'}]}",
                                           "{'document':[{'id':'one','child':'a','action':{'event':{'name':'_back'}}},{'id':'a','text':'Way'}],"
                                           "'narrow':[{'id':'z'}]}"),
                 "\n- The button \"Go\" is called \"Way\" now. It still goes back.");
}

static void t_a_circle_of_parts_ends(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'one','child':'one','action':{'event':{'name':'_back'}}}]}",
                                           "{'document':[{'id':'one','children':{'componentId':'one'},'action':{'event':{'name':'_again'}}}]}"),
                 "\n- A button reads the page again now, before: goes back. (one)\n- The way it is drawn changed: 1 part is changed.");
}

CTEST_SUITE("screendiff_called", {"a_button_with_other_words", t_a_button_with_other_words},
            {"two_buttons_change_their_words", t_two_buttons_change_their_words}, {"words_and_deed_change_together", t_words_and_deed_change_together},
            {"the_other_words_in_a_button_weigh_too", t_the_other_words_in_a_button_weigh_too},
            {"the_words_of_a_button_on_a_phone", t_the_words_of_a_button_on_a_phone}, {"a_circle_of_parts_ends", t_a_circle_of_parts_ends})
