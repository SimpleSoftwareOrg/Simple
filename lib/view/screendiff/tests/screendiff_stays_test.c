#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { STAYS_TEXT_BYTES = 1024 };

typedef struct stays_case {
    const char *before;
    const char *after;
    const char *form;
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
    return screendiff_kit_told(false, before, stays_text(rooms[1], one->after, form, one->form));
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

#define STAYS_ROOT "{'id':'root','children':['go']},"
#define STAYS_BUTTON(words, page) "{'id':'go','component':'Button','child':'" words "','action':{'event':{'name':'_go','context':{'to':'link:" page "'}}}}"
#define STAYS_WORDS(id, words) "{'id':'" id "','text':'" words "'}"

static void t_what_a_button_does_stays_on_a_phone(ctest_t *test) {
    static const char keys[] = STAYS_ROOT STAYS_BUTTON("t", "keys") "," STAYS_WORDS("t", "Open");
    static const char staff[] = STAYS_ROOT STAYS_BUTTON("t", "staff") "," STAYS_WORDS("t", "Open");
    static const char shown[] = STAYS_ROOT STAYS_BUTTON("t", "keys") "," STAYS_WORDS("t", "Show");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = staff, .form = STAYS_BUTTON("t", "keys")}, "narrow"),
                 "\n- The button \"Open\" leads to the page \"staff\" outside now, before: leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Open\" stays as it was (it leads to the page \"keys\" outside).");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = shown, .form = STAYS_WORDS("t", "Open")}, "narrow"),
                 "\n- The button \"Open\" is called \"Show\" now. It still leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Open\" stays as it was (it leads to the page \"keys\" outside).");
    static const char both[] = STAYS_ROOT STAYS_BUTTON("t", "staff") "," STAYS_WORDS("t", "Show");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = keys, .after = both, .form = STAYS_BUTTON("t", "keys")}, "narrow"),
                 "\n- The button \"Open\" is called \"Show\" now."
                 "\n- The button \"Show\" leads to the page \"staff\" outside now, before: leads to the page \"keys\" outside."
                 "\n- On a phone: The button \"Show\" still leads to the page \"keys\" outside.");
}

static void t_the_words_inside_a_button_stay_on_a_phone(ctest_t *test) {
    static const char row[] = "{'id':'root','children':['go','more']}," STAYS_BUTTON("row", "keys") ",{'id':'row','children':['t']},"
                              STAYS_WORDS("t", "Delete") "," STAYS_WORDS("more", "for good");
    static const char inside[] = "{'id':'root','children':['go']}," STAYS_BUTTON("row", "keys") ",{'id':'row','children':['t','more']},"
                                 STAYS_WORDS("t", "Delete") "," STAYS_WORDS("more", "for good");
    static const char form[] = "{'id':'root','children':['go','more']},{'id':'row','children':['t']}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = row, .after = inside, .form = form}, "narrow"),
                 "\n- The words \"for good\" stand in the button \"Delete\" now."
                 "\n- On a phone: The button \"Delete\" stays as it was (it leads to the page \"keys\" outside)."
                 "\n- The way it is drawn changed: 2 parts are changed.");
}

#define STAYS_CHECKED(checks) \
    STAYS_ROOT "{'id':'go','component':'Button','child':'t','action':{'event':{'name':'post.stop'}}" checks "}," STAYS_WORDS("t", "Stop")

static void t_when_a_button_can_be_pressed_stays_on_a_phone(ctest_t *test) {
    static const char due[] = STAYS_CHECKED(",'@checks':[{'condition':{'@path':'due'}}]");
    static const char always[] = STAYS_CHECKED("");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = due, .after = always, .form = due}, "narrow"),
                 "\n- The condition of the button \"Stop\" is gone: it could be pressed only when \"due\" is yes."
                 "\n- On a phone: The condition of the button \"Stop\" stays as it was: it can be pressed only when \"due\" is yes.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = always, .after = due, .form = always}, "narrow"),
                 "\n- The button \"Stop\" can be pressed only when \"due\" is yes now."
                 "\n- On a phone: The button \"Stop\" stays as it was: it can always be pressed.");
}

#define STAYS_LETTERS STAYS_WORDS("a", "A") "," STAYS_WORDS("b", "B")

static void t_what_stands_under_a_condition_stays_or_is_told_once(ctest_t *test) {
    static const char one[] = "{'id':'root','children':['box','b']},{'id':'box','juiShown':{'@path':'x'},'children':['a']}," STAYS_LETTERS;
    static const char both[] = "{'id':'root','children':['box']},{'id':'box','juiShown':{'@path':'x'},'children':['a','b']}," STAYS_LETTERS;
    static const char form[] = "{'id':'root','children':['box','b']},{'id':'box','juiShown':{'@path':'x'},'children':['a']}";
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = one, .after = both, .form = form}, "narrow"),
                 "\n- What stands under the condition of \"A\" changed."
                 "\n- On a phone: What stands under the condition of \"A\" stays as it was."
                 "\n- The way it is drawn changed: 2 parts are changed.");
    CHECK_EQ_STR(test, stays_told(&(stays_case){.before = one, .after = both, .form = STAYS_WORDS("a", "A")}, "narrow"),
                 "\n- What stands under the condition of \"A\" changed."
                 "\n- The way it is drawn changed: 2 parts are changed.");
}

CTEST_SUITE("screendiff_stays", {"a_button_that_goes_stays_on_a_phone", t_a_button_that_goes_stays_on_a_phone},
            {"a_condition_stays_on_a_phone", t_a_condition_stays_on_a_phone},
            {"what_a_button_does_stays_on_a_phone", t_what_a_button_does_stays_on_a_phone},
            {"the_words_inside_a_button_stay_on_a_phone", t_the_words_inside_a_button_stay_on_a_phone},
            {"when_a_button_can_be_pressed_stays_on_a_phone", t_when_a_button_can_be_pressed_stays_on_a_phone},
            {"what_stands_under_a_condition_stays_or_is_told_once", t_what_stands_under_a_condition_stays_or_is_told_once})
