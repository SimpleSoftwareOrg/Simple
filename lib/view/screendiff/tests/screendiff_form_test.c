#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const char form_note[] = "\n- On a phone: The way it is drawn changed: 1 part is changed.";
static const screendiff_kit_whole form_phone = {
    .head = "{'title':'Links','document':[{'id':'root','children':['box','other']},{'id':'box','juiShown':{'@path':'waits'},'children':['go']},"
            "{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}}},{'id':'words','text':'Posts'},"
            "{'id':'other','text':{'@path':'x'}}]",
    .tail = "}"};
static const char form_whole[] = ",'narrow':[{'id':'root','children':['box','other']}]";

static void form_check(ctest_t *test, const char *before, const char *after, const char *told) {
    static char wanted[512];
    core_buf_t out;
    CORE_BUF_START(&out, wanted);
    core_buf_put_str(&out, core_str_from_cstr(told));
    core_buf_put_str(&out, core_str_from_cstr(form_note));
    CHECK_EQ_STR(test, screendiff_kit_member(&form_phone, before, after), core_buf_cstr(&out));
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, screendiff_kit_found.count - 1);
}

static void t_a_button_that_a_phone_leaves_out(ctest_t *test) {
    static const char without[] = ",'narrow':[{'id':'root','children':['other']}]";
    form_check(test, form_whole, without, "\n- On a phone: The button \"Posts\" is gone (it does \"Stop\").");
    form_check(test, "", without, "\n- On a phone: The button \"Posts\" is gone (it does \"Stop\").");
    form_check(test, without, form_whole,
               "\n- On a phone: \"Posts\" is shown only when \"waits\" is yes now.\n- On a phone: The button \"Posts\" stands there now: it does \"Stop\".");
    form_check(test, without, "",
               "\n- On a phone: \"Posts\" is shown only when \"waits\" is yes now.\n- On a phone: The button \"Posts\" stands there now: it does \"Stop\".");
}

static void t_a_condition_that_a_phone_leaves_out(ctest_t *test) {
    static const char bare[] = ",'narrow':[{'id':'root','children':['go','other']}]";
    form_check(test, form_whole, bare, "\n- On a phone: The condition of \"Posts\" is gone: it was shown only when \"waits\" is yes.");
    form_check(test, bare, form_whole, "\n- On a phone: \"Posts\" is shown only when \"waits\" is yes now.");
}

static void t_what_a_phone_puts_under_a_condition(ctest_t *test) {
    static const char inside[] = ",'narrow':[{'id':'root','children':['box']},{'id':'hold','children':['go','other']},{'id':'box','juiShown':{'@path':'waits'},"
                                 "'children':['hold']}]";
    static const char beside[] = ",'narrow':[{'id':'root','children':['box','other']},{'id':'hold','children':['go']},{'id':'box','juiShown':{'@path':'waits'},"
                                 "'children':['hold']}]";
    CHECK(test, core_str_starts_with(core_str_from_cstr(screendiff_kit_member(&form_phone, beside, inside)),
                                     core_str_from_cstr("\n- On a phone: What stands under the condition of a button in \"Links\" changed. (box)")));
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static const screendiff_kit_whole form_held = {
    .head = "{'title':'Links','document':[{'id':'root','children':['box','hold']},{'id':'box','juiShown':{'@path':'waits'},'children':['row']},"
            "{'id':'row','children':['go']},{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}},"
            "'@checks':[{'condition':{'@path':'due'}}]},{'id':'words','children':['stop']},{'id':'stop','text':'Stop'},{'id':'hold','children':['no']},"
            "{'id':'no','text':'No'}]",
    .tail = "]}"};

static void t_a_part_of_the_document_that_holds_other_things_on_a_phone(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&form_held, ",'narrow':[{'id':'hold','children':['no']}",
                                             ",'narrow':[{'id':'hold'},{'id':'row','children':['go','no']}"),
                 "\n- On a phone: What stands under the condition of \"No\" changed.\n- On a phone: The way it is drawn changed: 2 parts are changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_STR(test, screendiff_kit_member(&form_held, ",'pressed':[{'id':'hold','children':['no']}",
                                             ",'pressed':[{'id':'hold','children':['stop']},{'id':'words','children':['no']}"),
                 "\n- While buttons are on: What stands under the condition of \"No\" changed.\n"
                 "- While buttons are on: The button \"Stop\" is called \"No\" now. It still does \"Stop\".\n"
                 "- While buttons are on: The way it is drawn changed: 2 parts are changed.");
}

static void t_a_button_that_comes_says_when_it_can_be_pressed(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&form_held, ",'narrow':[{'id':'box','children':['no']},{'id':'hold'}",
                                             ",'narrow':[{'id':'root','children':['go']}"),
                 "\n- On a phone: The button \"Stop\" stands there now: it does \"Stop\".\n"
                 "- On a phone: The button \"Stop\" can be pressed only when \"due\" is yes now.\n"
                 "- On a phone: The way it is drawn changed: 3 parts are changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
}

static const screendiff_kit_whole form_both = {.head = "{'document':[{'id':'root','children':['one','two']},", .tail = "],'narrow':[{'id':'two','text':'x'}]}"};

static void t_what_changes_everywhere_is_told_once(ctest_t *test) {
    static const char stop[] = "{'id':'one','child':'words','action':{'event':{'name':'post.stop'}}},{'id':'words','text':'Go'},{'id':'two','text':'Two'}";
    static const char yes[] = "{'id':'one','child':'words','action':{'event':{'name':'post.approve'}}},{'id':'words','text':'Go'},{'id':'two','text':'Two'}";
    static const char gone[] = "{'id':'two','text':'Two'}";
    CHECK_EQ_STR(test, screendiff_kit_member(&form_both, stop, yes), "\n- The button \"Go\" does \"Approve\" now, before: does \"Stop\".");
    CHECK_EQ_STR(test, screendiff_kit_member(&form_both, stop, gone),
                 "\n- The button \"Go\" is no longer there (it does \"Stop\").\n- The words \"Go\" are gone.\n- The way it is drawn changed: 1 part is gone.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_a_condition_of_the_document_is_told_once(ctest_t *test) {
    static const screendiff_kit_whole apart = {
        .head = "{'document':[{'id':'root','children':['box','two']},{'id':'two','text':'Two'},{'id':'one','text':'One'},{'id':'box'",
        .tail = "}],'narrow':[{'id':'two','text':'x'}]}"};
    static const screendiff_kit_whole within = {
        .head = "{'document':[{'id':'root','children':['box']},{'id':'one','text':'One'},{'id':'box','children':['one']",
        .tail = "}],'narrow':[{'id':'one','text':'x'}]}"};
    CHECK_EQ_STR(test, screendiff_kit_member(&apart, ",'juiShown':{'@path':'x'},'children':[]", ",'juiShown':{'@path':'x'},'children':['one']"),
                 "\n- What stands under the condition of \"One\" changed.\n- The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_STR(test, screendiff_kit_member(&within, ",'juiShown':{'@path':'x'}", ",'juiShown':{'@path':'y'}"),
                 "\n- \"One\" is shown only when \"y\" is yes now, before only when \"x\" is yes.");
}

CTEST_SUITE("screendiff_form", {"a_button_that_a_phone_leaves_out", t_a_button_that_a_phone_leaves_out},
            {"a_condition_that_a_phone_leaves_out", t_a_condition_that_a_phone_leaves_out},
            {"what_a_phone_puts_under_a_condition", t_what_a_phone_puts_under_a_condition},
            {"a_part_of_the_document_that_holds_other_things_on_a_phone", t_a_part_of_the_document_that_holds_other_things_on_a_phone},
            {"a_button_that_comes_says_when_it_can_be_pressed", t_a_button_that_comes_says_when_it_can_be_pressed},
            {"what_changes_everywhere_is_told_once", t_what_changes_everywhere_is_told_once},
            {"a_condition_of_the_document_is_told_once", t_a_condition_of_the_document_is_told_once})
