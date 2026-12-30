#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole when_shown = {.head = "{'document':[{'id':'box','component':'Column','children':['words']",
                                                .tail = "},{'id':'words','component':'Text','text':'Go'}]}"};
static const screendiff_kit_whole when_parts = {.head = "{'document':[{'id':'words','component':'Text','text':'Go'}", .tail = "]}"};
static const screendiff_kit_whole when_button = {
    .head = "{'document':[{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}}",
    .tail = "},{'id':'words','component':'Text','text':'Go'}]}"};

static void when_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, screendiff_kit_found.count);
    }
}

static void t_one_comparison_is_told_in_words(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'juiShown':{'@call':'required','args':{'value':{'@path':'till_tip'}}}", "\n- \"Go\" is shown only when \"till tip\" is known now."},
        {"", ",'juiShown':{'@call':'juiKnown','args':{'value':{'@path':'x'}}}", "\n- \"Go\" is shown only when \"x\" is known now."},
        {"", ",'juiShown':{'@call':'juiGreater','args':{'a':{'@path':'posts'},'b':50}}", "\n- \"Go\" is shown only when \"posts\" is more than 50 now."},
        {"", ",'juiShown':{'@call':'juiLess','args':{'a':{'@path':'posts'},'b':-1.5}}", "\n- \"Go\" is shown only when \"posts\" is less than -1.5 now."},
        {"", ",'juiShown':{'@call':'juiAtMost','args':{'a':{'@path':'posts'},'b':3}}", "\n- \"Go\" is shown only when \"posts\" is at most 3 now."},
        {"", ",'juiShown':{'@call':'juiAtLeast','args':{'a':{'@path':'posts'},'b':3}}", "\n- \"Go\" is shown only when \"posts\" is at least 3 now."},
        {"", ",'juiShown':{'@call':'juiEqual','args':{'a':{'@path':'state'},'b':'not_sent'}}", "\n- \"Go\" is shown only when \"state\" is \"not "
            "sent\" now."},
        {"", ",'juiShown':{'@call':'juiEqual','args':{'a':{'@path':'leads'},'b':false}}", "\n- \"Go\" is shown only when \"leads\" is no now."}};
    when_check(test, &when_shown, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_opposite_is_told_in_words(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'juiShown':{'@call':'not','args':{'value':{'@path':'x'}}}", "\n- \"Go\" is shown only when \"x\" is no now."},
        {"", ",'juiShown':{'@call':'not','args':{'value':{'@call':'required','args':{'value':{'@path':'x'}}}}}",
         "\n- \"Go\" is shown only when \"x\" is not known now."},
        {"", ",'juiShown':{'@call':'juiEqual','args':{'a':{'@call':'juiEqual','args':{'a':{'@path':'x'},'b':'gone'}},'b':false}}",
         "\n- \"Go\" is shown only when \"x\" is not \"gone\" now."},
        {"", ",'juiShown':{'@call':'not','args':{'value':{'@call':'not','args':{'value':{'@path':'x'}}}}}", "\n- \"Go\" is shown only when \"x\" is "
            "yes now."}};
    when_check(test, &when_shown, cases, sizeof cases / sizeof cases[0]);
}

static void t_more_than_one_comparison_is_only_said_to_be_there(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'juiShown':{'@call':'or','args':{'values':[{'@path':'x'},{'@path':'y'}]}}", "\n- \"Go\" is shown only under a condition now."},
        {"", ",'juiShown':{'@call':'juiLess','args':{'a':{'@path':'x'},'b':{'@path':'y'}}}", "\n- \"Go\" is shown only under a condition now."},
        {",'juiShown':{'@path':'x'}", ",'juiShown':{'@call':'or','args':{'values':[{'@path':'x'},{'@path':'y'}]}}",
         "\n- \"Go\" is shown under another condition now."},
        {",'juiShown':{'@call':'or','args':{'values':[{'@path':'x'},{'@path':'y'}]}}", "", "\n- The condition of \"Go\" is gone."},
        {"", ",'juiShown':{'@path':'a_name_that_is_so_long_that_nobody_would_want_to_read_it_in_one_sentence'}",
         "\n- \"Go\" is shown only under a condition now."}};
    when_check(test, &when_shown, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_is_never_shown(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'juiShown':false", "\n- \"Go\" is never shown now."},
        {",'juiShown':{'@path':'x'}", ",'juiShown':false", "\n- \"Go\" is never shown now, before only when \"x\" is yes."},
        {",'juiShown':false", "", "\n- \"Go\" is no longer hidden."},
        {",'juiShown':false", ",'juiShown':{'@path':'x'}", "\n- \"Go\" is shown only when \"x\" is yes now, before never."},
        {",'juiShown':true", "", "\nNothing differs."}};
    when_check(test, &when_shown, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_condition_comes_and_goes_with_its_part(ctest_t *test) {
    static const char bare[] = ",{'id':'top','children':['words']}";
    static const char under[] = ",{'id':'top','children':['box']},{'id':'box','component':'Column','juiShown':{'@path':'x'},'children':['words']}";
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, bare, under),
                 "\n- \"Go\" is shown only when \"x\" is yes now.\n- The way it is drawn changed: 1 part is new, 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, under, bare),
                 "\n- The condition of \"Go\" is gone: it was shown only when \"x\" is yes.\n"
                 "- The way it is drawn changed: 1 part is gone, 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_what_stands_under_a_condition(ctest_t *test) {
    static const char one[] = ",{'id':'open','text':'Open'},{'id':'row','children':['words']},{'id':'box','juiShown':{'@path':'x'},'children':['row']}";
    static const char two[] = ",{'id':'open','text':'Open'},{'id':'row','children':['words','open']},{'id':'box','juiShown':{'@path':'x'},"
                              "'children':['row']}";
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, one, two),
                 "\n- What stands under the condition of \"Go\" changed.\n- The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, two, one),
                 "\n- What stands under the condition of \"Go\" changed.\n- The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_when_a_button_can_never_be_pressed(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'@checks':[{'condition':false}]", "\n- The button \"Go\" can never be pressed now."},
        {",'@checks':[{'condition':{'@path':'x'}}]", ",'@checks':[{'condition':false}]",
         "\n- The button \"Go\" can never be pressed now, before only when \"x\" is yes."},
        {",'@checks':[{'condition':false}]", "", "\n- The button \"Go\" could never be pressed. That is gone."},
        {",'@checks':[{'condition':false}]", ",'@checks':[{'condition':{'@path':'x'}}]",
         "\n- The button \"Go\" can be pressed only when \"x\" is yes now, before never."},
        {"", ",'@checks':[{'condition':{'@path':'x'},'also':1}]", "\n- The button \"Go\" can be pressed only when \"x\" is yes now."},
        {",'@checks':[{'condition':{'@path':'x'}}]", ",'@checks':[{'condition':{'@path':'x'},'also':1}]", "\n- When the button \"Go\" can be pressed "
            "changed."}};
    when_check(test, &when_button, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_new_button_says_its_condition(ctest_t *test) {
    static const char button[] = ",{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}},"
                                 "'@checks':[{'condition':{'@path':'waits'},'message':'Not yet.'}]}";
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, "", button),
                 "\n- The button \"Go\" is new: it does \"Stop\".\n- The button \"Go\" can be pressed only when \"waits\" is yes now.\n"
                 "- The way it is drawn changed: 1 part is new.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    CHECK_EQ_STR(test, screendiff_kit_member(&when_parts, button, ""),
                 "\n- The button \"Go\" is no longer there (it does \"Stop\").\n"
                 "- The condition of the button \"Go\" is gone: it could be pressed only when \"waits\" is yes.\n"
                 "- The way it is drawn changed: 1 part is gone.");
}

static const screendiff_kit_whole when_nameless = {
    .head = "{'title':'Earlier nights','document':[{'id':'d','component':'Column','children':['e']",
    .tail = "},{'id':'e','component':'Text','text':{'@path':'due'}}]}"};

static void t_a_part_without_words_is_found_by_its_kind_and_its_block(ctest_t *test) {
    static const char over[] = ",'juiShown':{'@call':'juiGreater','args':{'a':{'@path':'due'},'b':0}}";
    static const char more[] = ",'juiShown':{'@call':'juiGreater','args':{'a':{'@path':'due'},'b':50}}";
    static const char whole[] = "A text in \"Earlier nights\" is shown only when \"due\" is more than 50 now, before only when \"due\" is more than 0.";
    CHECK_EQ_STR(test, screendiff_kit_member(&when_nameless, over, more),
                 "\n- A text in \"Earlier nights\" is shown only when \"due\" is more than 50 now, before only when \"due\" is more than 0. (d)");
    CHECK(test, core_str_eq(screendiff_words(&screendiff_kit_found, 0), core_str_from_cstr(whole)));
    CHECK_EQ_STR(test, screendiff_kit_member(&when_nameless, more, ""),
                 "\n- The condition of a text in \"Earlier nights\" is gone: it was shown only when \"due\" is more than 50. (d)");
}

static void t_what_kind_of_part_has_no_words(ctest_t *test) {
    static const screendiff_kit_whole sign = {
        .head = "{'title':'Links','document':[{'id':'d','component':'Row','children':['e']", .tail = "},{'id':'e','component':'Icon'}]}"};
    static const screendiff_kit_whole bare = {.head = "{'title':'Links','document':[{'id':'d','component':'Column'", .tail = "}]}"};
    static const screendiff_kit_whole button = {
        .head = "{'title':'Links','document':[{'id':'d','component':'Button','child':'e','action':{'event':{'name':'post.stop'}}",
        .tail = "},{'id':'e','component':'Icon'}]}"};
    static const screendiff_kit_whole phone = {.head = "{'title':'Links','document':[],'narrow':[{'id':'d','component':'Column'", .tail = "}]}"};
    static const char when[] = ",'juiShown':{'@path':'x'}";
    CHECK_EQ_STR(test, screendiff_kit_member(&sign, "", when), "\n- A sign in \"Links\" is shown only when \"x\" is yes now. (d)");
    CHECK_EQ_STR(test, screendiff_kit_member(&bare, "", when), "\n- A part in \"Links\" is shown only when \"x\" is yes now. (d)");
    CHECK_EQ_STR(test, screendiff_kit_member(&phone, "", when), "\n- On a phone: A part in \"Links\" is shown only when \"x\" is yes now. (d)");
    CHECK_EQ_STR(test, screendiff_kit_member(&button, "", ",'@checks':[{'condition':{'@path':'x'}}]"),
                 "\n- A button in \"Links\" can be pressed only when \"x\" is yes now. (d)");
    CHECK_EQ_STR(test, screendiff_kit_member(&button, "", ",'@checks':[{'message':'No'}]"),
                 "\n- When a button in \"Links\" can be pressed changed. (d)");
}

CTEST_SUITE("screendiff_when", {"one_comparison_is_told_in_words", t_one_comparison_is_told_in_words},
            {"the_opposite_is_told_in_words", t_the_opposite_is_told_in_words},
            {"more_than_one_comparison_is_only_said_to_be_there", t_more_than_one_comparison_is_only_said_to_be_there},
            {"what_is_never_shown", t_what_is_never_shown}, {"a_condition_comes_and_goes_with_its_part", t_a_condition_comes_and_goes_with_its_part},
            {"what_stands_under_a_condition", t_what_stands_under_a_condition},
            {"when_a_button_can_never_be_pressed", t_when_a_button_can_never_be_pressed},
            {"a_new_button_says_its_condition", t_a_new_button_says_its_condition},
            {"a_part_without_words_is_found_by_its_kind_and_its_block", t_a_part_without_words_is_found_by_its_kind_and_its_block},
            {"what_kind_of_part_has_no_words", t_what_kind_of_part_has_no_words})
