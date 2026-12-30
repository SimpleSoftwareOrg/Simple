#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole block_whole = {.head = "{'name':'links'", .tail = "}"};
static const screendiff_kit_whole block_source = {.head = "{'name':'links','sources':[{'name':'nights'", .tail = "}]}"};
static const screendiff_kit_whole block_parts = {.head = "{'name':'links','document':[{'id':'go_words','component':'Text','text':'Go'}"
                                                         ",{'id':'line','component':'Text','text':{'@path':'x'}}",
                                                 .tail = "]}"};

static void block_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
    }
}

static void t_what_a_block_says_about_itself(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'title':'A'", ",'title':'B'", "\n- The block is called \"B\", before \"A\"."},
        {",'says':'A'", ",'says':'B'", "\n- Its description is \"B\", before \"A\"."},
        {",'icon':'event'", ",'icon':'star'", "\n- It has another sign."},
        {",'icon':'event'", "", "\n- It has no sign now."},
        {",'leads':['night','nights']", ",'leads':['night to come','nights to come']",
         "\n- Its big line says \"night to come, nights to come\", before \"night, nights\"."},
        {",'need':['basic']", ",'need':['owner']", "\n- This block is now for the owners only, before for everybody on the team."},
        {",'pages':['nights']", ",'pages':['tonight']", "\n- What only Claude reads about it changed: pages."},
        {",'weight':[1,2]", ",'weight':[1,3]", "\n- What only Claude reads about it changed: weight."},
        {",'novel':1", ",'novel':2", "\n- Something changed that has no words here yet: novel."}};
    block_check(test, &block_whole, cases, sizeof cases / sizeof cases[0]);
}

static void t_how_a_block_stands_on_its_page(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"", ",'self_titled':true", "\n- It writes its heading itself now."}, {",'self_titled':true", "", "\n- It gets its heading from the page now."},
        {"", ",'quiet':true", "\n- It is left out when it is empty now."}, {",'quiet':true", ",'quiet':false", "\n- It stays when it is empty now."},
        {"", ",'counts':true", "\n- It shows how many there are now."}, {",'counts':true", "", "\n- It no longer shows how many there are."},
        {"", ",'card':true", "\n- It has a frame around it now."}, {",'card':true", "", "\n- It has no frame around it now."},
        {"", ",'beside':true", "\n- On a wide screen it stands beside another block now."},
        {",'beside':true", "", "\n- On a wide screen it no longer stands beside another block."},
        {"", ",'aside':true", "\n- On a wide screen it stands in the narrow column now."},
        {",'aside':true", "", "\n- On a wide screen it no longer stands in the narrow column."},
        {"", ",'broad':true", "\n- It makes its page broader now."}, {",'broad':true", "", "\n- It no longer makes its page broader."}};
    block_check(test, &block_whole, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_page_may_set(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'settings':[]", ",'settings':[{'key':'days','title':'Days'}]", "\n- A page may set \"Days\" for it now."},
        {",'settings':[{'key':'some_days'}]", ",'settings':[]", "\n- A page may no longer set \"some days\" for it."},
        {",'settings':[{'key':'days','title':'Days','first':'14'}]", ",'settings':[{'key':'days','title':'Days','first':'31'}]",
         "\n- \"Days\" is 31 when a page says nothing, before 14."},
        {",'settings':[{'key':'days','title':'Days','most':14}]", ",'settings':[{'key':'days','title':'Days','most':31}]",
         "\n- What a page may set for \"Days\" changed: most."},
        {",'settings':[{'key':'a'},{'key':'b'}]", ",'settings':[{'key':'b'},{'key':'a'}]", "\n- What a page may set for it stands in another order now."}};
    block_check(test, &block_whole, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_block_reads(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'read':'nights.past','words':{'name':'Earlier nights'}", ",'read':'nights.list','words':{'name':'Earlier nights'}",
         "\n- \"Earlier nights\" comes from nights.list now, before from nights.past."},
        {",'arguments':{'limit':3}", ",'arguments':{'limit':10}", "\n- \"nights\" shows up to 10, before 3."},
        {"", ",'arguments':{'limit':10}", "\n- \"nights\" shows up to 10 now, before it had no limit of its own."},
        {",'arguments':{'limit':3}", "", "\n- \"nights\" has no limit of its own now, before up to 3."},
        {"", ",'arguments':{'past':1}", "\n- \"nights\" is read with past 1, before without it."},
        {",'arguments':{'past':1}", "", "\n- \"nights\" is read without past now, before 1."},
        {",'rows':3", ",'rows':5", "\n- Of \"nights\" at most 5 are shown, before 3."}, {"", ",'rows':5", "\n- Of \"nights\" at most 5 are shown now."},
        {",'rows':5", "", "\n- Of \"nights\" all are shown now, before at most 5."}, {",'also':['id']", "", "\n- How \"nights\" is read changed: also."}};
    block_check(test, &block_source, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_the_words_around_a_read(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'words':{'calm':'None.'}", ",'words':{'calm':'All quiet.'}", "\n- When there is nothing, \"nights\" says \"All quiet.\", before \"None.\"."},
        {"", ",'words':{'calm':'All quiet.'}", "\n- When there is nothing, \"nights\" says \"All quiet.\", before nothing."},
        {",'words':{'calm':'None.'}", "", "\n- When there is nothing, \"nights\" says nothing now, before \"None.\"."},
        {",'words':{'calm':[{'text':'a'}]}", ",'words':{'calm':[{'text':'b'}]}", "\n- The sentences of \"nights\" changed: calm."},
        {",'words':{'one':'evening'}", ",'words':{'one':'night'}", "\n- The words for \"one\" of \"nights\" are \"night\", before \"evening\"."}};
    block_check(test, &block_source, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_words_of_joined_lists_are_not_how_they_are_joined(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'join':{'words':{'calm':'None.'}}", ",'join':{'words':{'calm':'All quiet.'}}",
         "\n- When there is nothing, it says \"All quiet.\", before \"None.\"."},
        {",'join':{'words':{}}", ",'join':{'words':{'calm':'All quiet.'}}", "\n- When there is nothing, it says \"All quiet.\", before nothing."},
        {",'join':{'words':{'calm':'None.'}}", ",'join':{'words':{}}", "\n- When there is nothing, it says nothing now, before \"None.\"."},
        {",'join':{'words':{'name':'A','area':'B'}}", ",'join':{'words':{'name':'C','area':'D'}}",
         "\n- Its lists together are called \"C\", before \"A\".\n- Where its lists come from is called \"D\", before \"B\"."},
        {",'join':{'words':{'one':'B'}}", ",'join':{'words':{'one':'D'}}", "\n- The words of its lists together changed: one."}};
    block_check(test, &block_whole, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 0);
}

static void t_how_lists_are_joined_weighs(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'join':{'read':'a'}", ",'join':{'read':'b'}", "\n- How its lists are put together changed."},
        {",'join':{'read':'a','rows':1}", ",'join':{'read':'a'}", "\n- How its lists are put together changed."},
        {"", ",'join':{'read':'a'}", "\n- How its lists are put together changed."}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        block_check(test, &block_whole, &cases[index], 1);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    }
}

static void t_reads_that_come_and_go(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'sources':[]", ",'sources':[{'name':'a','read':'nights.list','words':{'name':'Nights'}}]", "\n- It also shows \"Nights\" now (nights.list)."},
        {",'sources':[{'name':'a_b','read':'nights.list'}]", ",'sources':[]", "\n- It no longer shows \"a b\" (nights.list)."},
        {",'sources':[{'name':'a'},{'name':'b'}]", ",'sources':[{'name':'b'},{'name':'a'}]", "\n- It reads the same in another order now."}};
    block_check(test, &block_whole, cases, sizeof cases / sizeof cases[0]);
}

static void t_words_of_a_block(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",{'id':'a','component':'Text','text':'This event is cancelled.'}", ",{'id':'a','component':'Text','text':'Cancelled.'}",
         "\n- The words \"This event is cancelled.\" become \"Cancelled.\"."},
        {"", ",{'id':'a','component':'Text','text':'Ask at the bar.'}", "\n- The words \"Ask at the bar.\" are new."},
        {",{'id':'a','component':'Text','text':'Ask at the bar.'}", "", "\n- The words \"Ask at the bar.\" are gone."},
        {",{'id':'a','component':'Text','text':{'@call':'formatString','args':{'value':'${x} the position of ${y}'}}}",
         ",{'id':'a','component':'Text','text':{'@call':'formatString','args':{'value':'${x} the place of ${y}'}}}",
         "\n- Words made from the data changed: \"position\" becomes \"place\"."},
        {",{'id':'a_b','component':'Text','text':{'@call':'formatString','args':{'value':'${x}'}}}",
         ",{'id':'a_b','component':'Text','text':{'@call':'formatString','args':{'value':'${y}'}}}", "\n- Words made from the data changed: a text. (a_b)"},
        {",{'id':'a','component':'Text','text':{'@path':'title_short'}}", ",{'id':'a','component':'Text','text':{'@path':'title'}}",
         "\n- Words from the data changed: they come from \"title\" now, before from \"title short\"."},
        {",{'id':'a','component':'Text','text':{'@path':'title'}}", ",{'id':'a','component':'Text','text':'Title'}",
         "\n- Words made from the data changed: a text. (a)"}};
    block_check(test, &block_parts, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_look_is_counted(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&block_parts, ",{'id':'a','component':'Row'},{'id':'b','component':'Row'},{'id':'c','component':'Row'}",
                                             ",{'id':'a','component':'Column'},{'id':'b','component':'Row','align':'center'},{'id':'d','component':'Row'}"),
                 "\n- The way it is drawn changed: 1 part is new, 1 part is gone, 2 parts are changed.");
    CHECK_EQ_STR(test, screendiff_kit_member(&block_parts, ",{'id':'a','component':'Row','align':'center'}", ",{'id':'a','component':'Row'}"),
                 "\n- The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'a','text':'One'},{'id':'b','text':'Two'}]}",
                                           "{'document':[{'id':'a','text':'One'},{'id':'b','text':'Two'}],"
                                           "'narrow':[{'id':'a','text':'1'}],'pressed':[{'id':'c','text':'3'}]}"),
                 "\n- On a phone: The words \"One\" become \"1\".\n- While buttons are on: The words \"3\" are new.");
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'a','text':'One'}]}",
                                           "{'document':[{'id':'a','text':'One'}],'narrow':[{'id':'a','text':'One'}]}"), "\nNothing differs.");
}

static void t_what_is_shown_under_a_condition(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",{'id':'a','component':'Column','children':['go_words']}", ",{'id':'a','component':'Column','juiShown':{'@path':'x'},'children':['go_words']}",
         "\n- \"Go\" is shown only when \"x\" is yes now."},
        {",{'id':'a','component':'Column','juiShown':{'@path':'x'},'children':['go_words']}",
         ",{'id':'a','component':'Column','juiShown':{'@path':'y'},'children':['go_words']}",
         "\n- \"Go\" is shown only when \"y\" is yes now, before only when \"x\" is yes."},
        {",{'id':'a_b','component':'Column','juiShown':{'@path':'x'},'children':['line']}", ",{'id':'a_b','component':'Column','children':['line']}",
         "\n- The condition of a text is gone: it was shown only when \"x\" is yes. (a_b)"}};
    block_check(test, &block_parts, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_a_new_block(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(false, "", "{'title':'Links','need':['own'],'sources':[{'name':'a','read':'nights.list'}],'document':["
                                                      "{'id':'b','component':'Button','child':'t','action':{'event':{'name':'post.approve'}}},"
                                                      "{'id':'t','text':'Yes'}]}"),
                 "\n- A new block, \"Links\".\n- It is for everybody on the team, each their own.\n- The button \"Yes\" is new: it does \"Approve\".\n"
                 "- It also shows \"a\" now (nights.list).");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 4);
}

CTEST_SUITE("screendiff_block", {"what_a_block_says_about_itself", t_what_a_block_says_about_itself},
            {"how_a_block_stands_on_its_page", t_how_a_block_stands_on_its_page}, {"what_a_page_may_set", t_what_a_page_may_set},
            {"what_a_block_reads", t_what_a_block_reads}, {"the_words_around_a_read", t_the_words_around_a_read},
            {"the_words_of_joined_lists_are_not_how_they_are_joined", t_the_words_of_joined_lists_are_not_how_they_are_joined},
            {"how_lists_are_joined_weighs", t_how_lists_are_joined_weighs},
            {"reads_that_come_and_go", t_reads_that_come_and_go}, {"words_of_a_block", t_words_of_a_block}, {"the_look_is_counted", t_the_look_is_counted},
            {"what_is_shown_under_a_condition", t_what_is_shown_under_a_condition}, {"a_new_block", t_a_new_block})
