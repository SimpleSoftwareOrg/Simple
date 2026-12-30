#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { STAYS_TEXT_BYTES = 1024, STAYS_BUTTONS = 24 };

typedef struct stays_case {
    const char *before;
    const char *after;
    const char *form;
    const char *form_after;
} stays_case;

static const char stays_go[] = "{'id':'root','children':['box','other']},{'id':'box','juiShown':{'@path':'waits'},'children':['go']},"
                               "{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}}},{'id':'words','text':'Posts'},"
                               "{'id':'other','text':{'@path':'x'}}";

static const char *stays_text(char *room, const char *document, const char *form, const char *written) {
    core_buf_t out;
    if (!core_buf_init(&out, room, STAYS_TEXT_BYTES)) return "";
    core_buf_put_str(&out, core_str_from_cstr("{'title':'Links','document':["));
    core_buf_put_str(&out, core_str_from_cstr(document));
    core_buf_put_str(&out, core_str_from_cstr("],'"));
    core_buf_put_str(&out, core_str_from_cstr(form));
    core_buf_put_str(&out, core_str_from_cstr("':["));
    core_buf_put_str(&out, core_str_from_cstr(written));
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    return core_buf_cstr(&out);
}

static const char *stays_told(const stays_case *one, const char *form) {
    static char rooms[2][STAYS_TEXT_BYTES];
    const char *before = stays_text(rooms[0], one->before, form, one->form);
    return screendiff_kit_told(false, before, stays_text(rooms[1], one->after, form, one->form_after == NULL ? one->form : one->form_after));
}

static void t_a_button_that_goes_stays_on_a_phone(ctest_t *test) {
    const stays_case gone = {.before = stays_go, .after = "{'id':'root','children':['other']},{'id':'other','text':{'@path':'x'}}", .form = stays_go};
    CHECK_EQ_STR(test, stays_told(&gone, "narrow"),
                 "\n- The condition of \"Posts\" is gone: it was shown only when \"waits\" is yes."
                 "\n- The button \"Posts\" is no longer there (it does \"Stop\")."
                 "\n- On a phone: The condition of \"Posts\" stays as it was: it is shown only when \"waits\" is yes."
                 "\n- On a phone: The button \"Posts\" stays as it was (it does \"Stop\")."
                 "\n- The words \"Posts\" are gone."
                 "\n- The way it is drawn changed: 2 parts are gone, 1 part is changed.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 4);
    CHECK_EQ_STR(test, stays_told(&gone, "pressed"),
                 "\n- The condition of \"Posts\" is gone: it was shown only when \"waits\" is yes."
                 "\n- The button \"Posts\" is no longer there (it does \"Stop\")."
                 "\n- While buttons are on: The condition of \"Posts\" stays as it was: it is shown only when \"waits\" is yes."
                 "\n- While buttons are on: The button \"Posts\" stays as it was (it does \"Stop\")."
                 "\n- The words \"Posts\" are gone."
                 "\n- The way it is drawn changed: 2 parts are gone, 1 part is changed.");
}

static const char stays_box[] = "{'id':'box','juiShown':{'@path':'waits'},'children':['go']}";

static void t_a_condition_stays_on_a_phone(ctest_t *test) {
    static const char bare[] = "{'id':'root','children':['box','other']},{'id':'box','children':['go']},"
                               "{'id':'go','component':'Button','child':'words','action':{'event':{'name':'post.stop'}}},{'id':'words','text':'Posts'},"
                               "{'id':'other','text':{'@path':'x'}}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = stays_go, .after = bare, .form = stays_box}, "narrow"),
                 "\n- The condition of \"Posts\" is gone: it was shown only when \"waits\" is yes."
                 "\n- On a phone: The condition of \"Posts\" stays as it was: it is shown only when \"waits\" is yes.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = bare, .after = stays_go, .form = "{'id':'box','children':['go']}"}, "narrow"),
                 "\n- \"Posts\" is shown only when \"waits\" is yes now."
                 "\n- On a phone: \"Posts\" stays as it was, without a condition.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = stays_go, .after = bare, .form = "{'id':'box','juiShown':false,'children':['go']}"}, "narrow"),
                 "\n- The condition of \"Posts\" is gone: it was shown only when \"waits\" is yes."
                 "\n- On a phone: \"Posts\" stays as it was: it is never shown.");
}

static const char stays_keys[] = "{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go','context':{'to':'link:keys'}}}}";
static const char stays_stop[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t',"
                                 "'action':{'event':{'name':'post.stop'}}},{'id':'t','text':'Stop'}";

static void t_what_a_button_does_stays_on_a_phone(ctest_t *test) {
    static const char keys[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                               "'context':{'to':'link:keys'}}}},{'id':'t','text':'Open'}";
    static const char staff[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                                "'context':{'to':'link:staff'}}}},{'id':'t','text':'Open'}";
    static const char shown[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                                "'context':{'to':'link:keys'}}}},{'id':'t','text':'Show'}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = staff, .form = stays_keys}, "narrow"),
                 "\n- The button \"Open\" leads to the page \"staff\" outside now, before: leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Open\" stays as it was (it leads to the page \"keys\" outside).");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = shown, .form = "{'id':'t','text':'Open'}"}, "narrow"),
                 "\n- The button \"Open\" is called \"Show\" now. It still leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Open\" stays as it was (it leads to the page \"keys\" outside).");
    static const char both[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                               "'context':{'to':'link:staff'}}}},{'id':'t','text':'Show'}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = both, .form = stays_keys}, "narrow"),
                 "\n- The button \"Open\" is called \"Show\" now."
                 "\n- The button \"Show\" leads to the page \"staff\" outside now, before: leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Show\" still leads to the page \"keys\" outside.");
}

static void t_the_words_inside_a_button_stay_on_a_phone(ctest_t *test) {
    static const char row[] = "{'id':'root','children':['go','more']},{'id':'go','component':'Button','child':'row','action':{'event':{'name':'_go',"
                              "'context':{'to':'link:keys'}}}},{'id':'row','children':['t']},"
                              "{'id':'t','text':'Delete'},{'id':'more','text':'for good'}";
    static const char inside[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'row','action':{'event':{'name':'_go',"
                                 "'context':{'to':'link:keys'}}}},{'id':'row','children':['t','more']},"
                                 "{'id':'t','text':'Delete'},{'id':'more','text':'for good'}";
    static const char form[] = "{'id':'root','children':['go','more']},{'id':'row','children':['t']}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = row, .after = inside, .form = form}, "narrow"),
                 "\n- The words \"for good\" stand in the button \"Delete\" now."
                 "\n- On a phone: The button \"Delete\" stays as it was (it leads to the page \"keys\" outside)."
                 "\n- The way it is drawn changed: 2 parts are changed.");
}

static void t_when_a_button_can_be_pressed_stays_on_a_phone(ctest_t *test) {
    static const char due[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'post.stop'}},"
                              "'@checks':[{'condition':{'@path':'due'}}]},{'id':'t','text':'Stop'}";
    static const char always[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t',"
                                 "'action':{'event':{'name':'post.stop'}}},{'id':'t','text':'Stop'}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = due, .after = always, .form = due}, "narrow"),
                 "\n- The condition of the button \"Stop\" is gone: it could be pressed only when \"due\" is yes."
                 "\n- On a phone: The condition of the button \"Stop\" stays as it was: it can be pressed only when \"due\" is yes.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = always, .after = due, .form = always}, "narrow"),
                 "\n- The button \"Stop\" can be pressed only when \"due\" is yes now."
                 "\n- On a phone: The button \"Stop\" stays as it was: it can always be pressed.");
}

static void t_what_stands_under_a_condition_stays_or_is_told_once(ctest_t *test) {
    static const char one[] = "{'id':'root','children':['box','b']},{'id':'box','juiShown':{'@path':'x'},'children':['a']},{'id':'a','text':'A'},"
                              "{'id':'b','text':'B'}";
    static const char both[] = "{'id':'root','children':['box']},{'id':'box','juiShown':{'@path':'x'},'children':['a','b']},{'id':'a','text':'A'},"
                               "{'id':'b','text':'B'}";
    static const char form[] = "{'id':'root','children':['box','b']},{'id':'box','juiShown':{'@path':'x'},'children':['a']}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = one, .after = both, .form = form}, "narrow"),
                 "\n- What stands under the condition of \"A\" changed."
                 "\n- On a phone: What stands under the condition of \"A\" stays as it was."
                 "\n- The way it is drawn changed: 2 parts are changed.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = one, .after = both, .form = "{'id':'a','text':'A'}"}, "narrow"),
                 "\n- What stands under the condition of \"A\" changed."
                 "\n- The way it is drawn changed: 2 parts are changed.");
}

static void t_what_changes_on_a_phone_too_does_not_stay(ctest_t *test) {
    static const char keys[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                               "'context':{'to':'link:keys'}}}},{'id':'t','text':'Open'}";
    static const char staff[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                                "'context':{'to':'link:staff'}}}},{'id':'t','text':'Open'}";
    static const char due[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'post.stop'}},"
                              "'@checks':[{'condition':{'@path':'due'}}]},{'id':'t','text':'Stop'}";
    static const char open[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'post.stop'}},"
                               "'@checks':[{'condition':{'@path':'open'}}]},{'id':'t','text':'Stop'}";
    static const char back[] = "{'id':'root','children':['go']},{'id':'go','component':'Button','child':'t','action':{'event':{'name':'_go',"
                               "'context':{'to':'link:keys'}}}}";
    static const char away[] = "{'id':'root','children':['t']}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = staff, .form = away, .form_after = back}, "narrow"),
                 "\n- The button \"Open\" leads to the page \"staff\" outside now, before: leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Open\" stands there now: it leads to the page \"keys\" outside."
                 "\n- On a phone: The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = due, .after = stays_stop, .form = due, .form_after = open}, "narrow"),
                 "\n- The condition of the button \"Stop\" is gone: it could be pressed only when \"due\" is yes."
                 "\n- On a phone: The button \"Stop\" can be pressed only when \"open\" is yes now, before only when \"due\" is yes.");
}

static void t_two_buttons_without_words_are_told_apart(ctest_t *test) {
    static const char before[] = "{'id':'root','children':['one','two']},{'id':'one','component':'Button','child':'a',"
                                 "'action':{'event':{'name':'post.stop'}}},"
                                 "{'id':'two','component':'Button','child':'a','action':{'event':{'name':'post.stop'}}},"
                                 "{'id':'a','text':{'@path':'a'}},{'id':'b','text':{'@path':'b'}}";
    static const char after[] = "{'id':'root','children':['one','two']},{'id':'one','component':'Button','child':'b',"
                                "'action':{'event':{'name':'post.stop'}}},"
                                "{'id':'two','component':'Button','child':'a','action':{'event':{'name':'post.stop'}}},"
                                "{'id':'a','text':{'@path':'a'}},{'id':'b','text':{'@path':'b'}}";
    static const char form[] = "{'id':'two','component':'Button','child':'a','action':{'event':{'name':'post.stop'}}}";
    static const char form_after[] = "{'id':'two','component':'Button','child':'b','action':{'event':{'name':'post.stop'}}}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = before, .after = after, .form = form, .form_after = form_after}, "narrow"),
                 "\n- A button in \"Links\" carries other words now. It still does \"Stop\". (one)"
                 "\n- On a phone: A button in \"Links\" carries other words now. It still does \"Stop\". (two)"
                 "\n- The way it is drawn changed: 1 part is changed."
                 "\n- On a phone: The way it is drawn changed: 1 part is changed.");
}

static void stays_name(core_buf_t *out, const char *begin, uint32_t index) {
    core_buf_put_str(out, core_str_from_cstr(begin));
    core_buf_put_str(out, core_str_from_cstr("'go"));
    core_buf_put_char(out, (char)('a' + index));
    core_buf_put_char(out, '\'');
}

static const char *stays_many(char *room, const char *child) {
    core_buf_t out;
    if (!core_buf_init(&out, room, STAYS_TEXT_BYTES * STAYS_BUTTONS)) return "";
    core_buf_put_str(&out, core_str_from_cstr("{'title':'Links','narrow':[{'id':'z','text':'Z'}],'document':[{'id':'root','children':['z'"));
    for (uint32_t index = 0; index < STAYS_BUTTONS; index++) stays_name(&out, ",", index);
    core_buf_put_str(&out, core_str_from_cstr("]},{'id':'z','text':'Y'},{'id':'a','text':{'@path':'a'}},{'id':'b','text':{'@path':'b'}}"));
    for (uint32_t index = 0; index < STAYS_BUTTONS; index++) {
        stays_name(&out, ",{'id':", index);
        core_buf_put_str(&out, core_str_from_cstr(",'component':'Button','action':{'event':{'name':'post.stop'}},'child':'"));
        core_buf_put_str(&out, core_str_from_cstr(child));
        core_buf_put_str(&out, core_str_from_cstr("'}"));
    }
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    return core_buf_cstr(&out);
}

static void t_what_does_not_fit_is_counted_once(ctest_t *test) {
    static char rooms[2][STAYS_TEXT_BYTES * STAYS_BUTTONS];
    (void)screendiff_kit_told(false, stays_many(rooms[0], "a"), stays_many(rooms[1], "b"));
    CHECK_EQ_U64(test, screendiff_kit_found.count, STAYS_BUTTONS + 1);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, STAYS_BUTTONS);
}

CTEST_SUITE("screendiff_stays", {"a_button_that_goes_stays_on_a_phone", t_a_button_that_goes_stays_on_a_phone},
            {"a_condition_stays_on_a_phone", t_a_condition_stays_on_a_phone},
            {"what_a_button_does_stays_on_a_phone", t_what_a_button_does_stays_on_a_phone},
            {"the_words_inside_a_button_stay_on_a_phone", t_the_words_inside_a_button_stay_on_a_phone},
            {"when_a_button_can_be_pressed_stays_on_a_phone", t_when_a_button_can_be_pressed_stays_on_a_phone},
            {"what_stands_under_a_condition_stays_or_is_told_once", t_what_stands_under_a_condition_stays_or_is_told_once},
            {"what_changes_on_a_phone_too_does_not_stay", t_what_changes_on_a_phone_too_does_not_stay},
            {"two_buttons_without_words_are_told_apart", t_two_buttons_without_words_are_told_apart},
            {"what_does_not_fit_is_counted_once", t_what_does_not_fit_is_counted_once})
