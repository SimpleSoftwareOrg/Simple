#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { FORMS_SAID_BYTES = 512 };

static const char forms_list[] = "{'id':'^','component':'Column','children':{'path':'<','componentId':'>'}}";
static const char forms_column[] = "{'id':'^','component':'Column','children':[<]}";
static const char forms_line[] = "{'id':'^','component':'Row','align':'start','children':['^_sign','^_text']},"
                                 "{'id':'^_sign','component':'Icon','name':'warning'},"
                                 "{'id':'^_text','component':'Text','juiVerbatim':true,'juiTone':'<','text':{'@path':'text'}}";
static const char forms_opens[] = "{'id':'^','component':'Button','child':'<',"
                                  "'action':{'event':{'name':'screens.open','context':{'screen':'week'}}}}";
static const char forms_path[] = "{'id':'^','component':'Text','juiVerbatim':true,'text':{'@path':'<'}}";
static const char forms_said[] = "{'id':'^','component':'Text','text':'<'}";

static void forms_note(core_buf_t *text, const screendoc *doc, const screendoc_part *part, uint32_t index) {
    if (!part->spare) return;
    core_buf_put_str(text, part->name);
    if (part->form != index) {
        core_buf_put_char(text, '=');
        core_buf_put_str(text, doc->parts[part->form].name);
    }
    core_buf_put_char(text, ' ');
}

static const char *forms_spare(const char *sources, const char *parts) {
    static char said[FORMS_SAID_BYTES];
    const char *refused = screendoc_kit_reasons(screendoc_kit_small(sources, parts), "today");
    const screendoc *doc = screendoc_kit_read();
    core_buf_t text;
    if (refused[0] != '\0') return refused;
    (void)core_buf_init(&text, said, sizeof said);
    for (uint32_t index = 0; index < doc->part_count; index++) forms_note(&text, doc, &doc->parts[index], index);
    return said;
}

static const char *forms_week(const char *const names[3], const char *first_tone, const char *second_tone) {
    const screendoc_kit_shape parts[] = {
        {forms_list, "root", "/a/rows", "day"},
        {forms_list, "day", "posts", "post"},
        {forms_column, "post", "'ready','wait','trouble'", ""},
        {forms_list, "ready", "ready", "one"},
        {forms_list, "wait", "wait", "two"},
        {forms_list, "trouble", "trouble", "three"},
        {forms_line, names[0], first_tone, ""},
        {forms_line, names[1], second_tone, ""},
        {forms_path, names[2], "text", ""},
    };
    return forms_spare("\"a\":{\"read\":\"desk.week\"}", screendoc_kit_shaped(parts, sizeof parts / sizeof parts[0]));
}

static void t_the_same_form_of_rows_stands_once(ctest_t *test) {
    static const char *const near[] = {"one", "two", "three"};
    static const char *const far[] = {"three", "two", "one"};
    CHECK_EQ_STR(test, forms_week(near, "quiet", "quiet"), "two=one two_sign two_text ");
    CHECK_EQ_STR(test, forms_week(far, "quiet", "quiet"), "three=two three_sign three_text ");
}

static void t_one_other_setting_deep_inside_is_another_form(ctest_t *test) {
    static const char *const near[] = {"one", "two", "three"};
    CHECK_EQ_STR(test, forms_week(near, "quiet", "error"), "");
}

static void t_the_order_of_the_settings_is_no_difference(ctest_t *test) {
    static const screendoc_kit_shape parts[] = {
        {forms_list, "root", "/a/rows", "post"},
        {forms_column, "post", "'steps','turns'", ""},
        {forms_list, "steps", "steps", "one"},
        {forms_list, "turns", "switch", "two"},
        {"{'id':'^','component':'Text','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'words'}}", "one", "", ""},
        {"{'text':{'@path':'words'},'juiVerbatim':true,'juiTone':'quiet','component':'Text','id':'^'}", "two", "", ""},
    };
    CHECK_EQ_STR(test, forms_spare("\"a\":{\"read\":\"desk.status\"}", screendoc_kit_shaped(parts, 6)), "two=one ");
}

static void t_a_list_inside_a_form_counts_with_its_rows(ctest_t *test) {
    static const screendoc_kit_shape parts[] = {
        {forms_column, "root", "'first','second','left'", ""},
        {forms_list, "first", "/a/rows", "day"},
        {forms_list, "second", "/b/rows", "night"},
        {forms_list, "day", "posts", "post"},
        {forms_list, "post", "wait", "one"},
        {forms_line, "one", "quiet", ""},
        {forms_list, "night", "posts", "entry"},
        {forms_list, "entry", "wait", "two"},
        {forms_line, "two", "quiet", ""},
        {forms_said, "left", "x", ""},
    };
    static const char two[] = "\"a\":{\"read\":\"desk.week\"},\"b\":{\"read\":\"desk.week\"}";
    CHECK_EQ_STR(test, forms_spare(two, screendoc_kit_shaped(parts, 10)), "night=day entry two two_sign two_text ");
}

static void t_a_button_is_never_shared(ctest_t *test) {
    static const screendoc_kit_shape parts[] = {
        {forms_column, "root", "'first','second'", ""},
        {forms_list, "first", "/a/rows", "one"},
        {forms_list, "second", "/b/rows", "two"},
        {forms_opens, "one", "one_t", ""},
        {forms_opens, "two", "two_t", ""},
        {forms_said, "one_t", "Open", ""},
        {forms_said, "two_t", "Open", ""},
    };
    static const char two[] = "\"a\":{\"read\":\"desk.status\"},\"b\":{\"read\":\"desk.status\"}";
    CHECK_EQ_STR(test, forms_spare(two, screendoc_kit_shaped(parts, 7)), "");
}

static const char *forms_in_buttons(const char *button, const char *child, const char *column, const char *children) {
    const screendoc_kit_shape parts[] = {
        {forms_list, "root", "/a/rows", "post"},
        {forms_opens, button, child, ""},
        {forms_column, column, children, ""},
        {forms_list, "steps", "steps", "one"},
        {forms_list, "turns", "switch", "two"},
        {forms_path, "one", "words", ""},
        {forms_path, "two", "words", ""},
    };
    return forms_spare("\"a\":{\"read\":\"desk.status\"}", screendoc_kit_shaped(parts, sizeof parts / sizeof parts[0]));
}

static void t_a_form_is_shared_only_within_one_button(ctest_t *test) {
    CHECK_EQ_STR(test, forms_in_buttons("post", "all", "all", "'steps','turns'"), "two=one ");
    CHECK_EQ_STR(test, forms_in_buttons("left", "steps", "post", "'left','turns'"), "");
}

CTEST_SUITE("screendoc_forms", {"the_same_form_of_rows_stands_once", t_the_same_form_of_rows_stands_once},
            {"one_other_setting_deep_inside_is_another_form", t_one_other_setting_deep_inside_is_another_form},
            {"the_order_of_the_settings_is_no_difference", t_the_order_of_the_settings_is_no_difference},
            {"a_list_inside_a_form_counts_with_its_rows", t_a_list_inside_a_form_counts_with_its_rows},
            {"a_button_is_never_shared", t_a_button_is_never_shared},
            {"a_form_is_shared_only_within_one_button", t_a_form_is_shared_only_within_one_button})
