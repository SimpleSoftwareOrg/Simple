#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

static const screendiff_kit_whole page_whole = {.head = "{'name':'nights'", .tail = ",'blocks':[]}", .page = true};
static const screendiff_kit_whole page_blocks = {.head = "{'name':'nights','title':'Nights','blocks':[", .tail = "]}", .page = true};

static void page_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, screendiff_kit_member(whole, cases[index].before, cases[index].after), cases[index].told);
    }
}

static void t_what_a_page_says_about_itself(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'title':'Nights'", ",'title':'All nights'", "\n- The page is called \"All nights\", before \"Nights\"."},
        {",'short_title':'All'", ",'short_title':'Nights'", "\n- On a phone the page is called \"Nights\", before \"All\"."},
        {"", ",'short_title':'Nights'", "\n- On a phone the page is called \"Nights\", before it had no short name."},
        {",'short_title':'All'", "", "\n- On a phone the page has no short name now, before \"All\"."},
        {",'says':'The month'", ",'says':'Every night'", "\n- The list of pages says \"Every night\", before \"The month\"."},
        {"", ",'says':'Every night'", "\n- The list of pages says \"Every night\", before nothing."},
        {",'says':'The month'", ",'says':''", "\n- The list of pages says nothing about it now, before \"The month\"."},
        {",'address':'/nights'", ",'address':'/all'", "\n- The page opens at /all, before at /nights."},
        {",'parent':'nights'", ",'parent':'money'", "\n- The way back leads to \"Money\", before to \"Nights\"."},
        {"", ",'parent':'some_page'", "\n- The way back leads to \"some page\", before there was none."},
        {",'parent':'nights'", "", "\n- There is no way back now, before to \"Nights\"."},
        {",'family':'day'", ",'family':'bar'", "\n- What only Claude reads about it changed: family."},
        {",'weight':[1,2,3]", "", "\nNothing differs."},
        {",'thing':'night'", ",'thing':'month'", "\n- Something changed that has no words here yet: thing."},
        {",'thing':'night'", "", "\n- Something changed that has no words here yet: thing."},
        {"", ",'thing':'night'", "\n- Something changed that has no words here yet: thing."}};
    page_check(test, &page_whole, cases, sizeof cases / sizeof cases[0]);
}

static void t_who_may_see_a_page(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'need':['basic']", ",'need':['owner']", "\n- This page is now for the owners only, before for everybody on the team."},
        {",'need':['owner']", ",'need':['own']", "\n- This page is now for everybody on the team, each their own, before for the owners only."},
        {",'need':['stock 1','money 1']", ",'need':['stock 1','money 1'],'any':true",
         "\n- This page is now for people with the right \"stock 1\" or people with the right \"money 1\", before for people with the right \"stock 1\" and "
         "people with the right \"money 1\"."}};
    page_check(test, &page_whole, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
}

static void t_the_place_in_the_menu(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {",'menu':{'place':4,'icon':'star'}", ",'menu':{'place':2,'icon':'star'}", "\n- In the menu the page moves up to place 2, before 4."},
        {",'menu':{'place':2,'icon':'star'}", ",'menu':{'place':4,'icon':'star'}", "\n- In the menu the page moves down to place 4, before 2."},
        {",'menu':{'place':2,'icon':'person'}", ",'menu':{'place':2,'icon':'star'}", "\n- The page has another sign in the menu. (star)"},
        {",'menu':{'place':3,'icon':'star','with':{'page':'money','place':4}}", ",'menu':{'place':3,'icon':'star','with':{'page':'money','place':5}}",
         "\n- For people who also have \"Money\" in the menu it stands at place 5, before 4."},
        {",'menu':{'place':3,'icon':'star'}", ",'menu':{'place':3,'icon':'star','with':{'page':'money','place':5}}",
         "\n- For people who also have \"Money\" in the menu it stands at place 5, before as for all others."},
        {",'menu':{'place':3,'icon':'star','with':{'page':'money','place':5}}", ",'menu':{'place':3,'icon':'star','with':{'page':'nights','place':6}}",
         "\n- For people who also have \"Nights\" in the menu it stands at place 6, before another page counted for this."},
        {",'menu':{'place':3,'icon':'star','with':{'page':'money','place':5}}", ",'menu':{'place':3,'icon':'star'}",
         "\n- It stands at the same place in the menu for everybody now."},
        {",'menu':{'place':3,'icon':'star'}", "", "\n- The page is no longer in the menu, before at place 3."},
        {"", ",'menu':{'place':3,'icon':'star'}", "\n- The page is in the menu now, at place 3."}};
    page_check(test, &page_whole, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.menu, SCREENDIFF_ADDED);
    CHECK_EQ_U64(test, screendiff_kit_found.in_menu, 1);
}

static void t_the_menu_is_told_apart(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&page_whole, ",'title':'A','says':'x','menu':{'place':1,'icon':'star'}",
                                             ",'title':'B','says':'y','menu':{'place':1,'icon':'star'}"),
                 "\n- The page is called \"B\", before \"A\".\n- The list of pages says \"y\", before \"x\".");
    CHECK_EQ_U64(test, screendiff_kit_found.in_menu, 1);
    CHECK_EQ_U64(test, screendiff_kit_found.menu, SCREENDIFF_CHANGED);
    CHECK_EQ_STR(test, screendiff_kit_member(&page_whole, ",'title':'A'", ",'title':'B'"), "\n- The page is called \"B\", before \"A\".");
    CHECK_EQ_U64(test, screendiff_kit_found.in_menu, 0);
    CHECK_EQ_U64(test, screendiff_kit_found.menu, SCREENDIFF_SAME);
}

static void t_the_order_of_the_blocks(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'block':'month'},{'block':'links'}", "{'block':'links'},{'block':'month'}", "\n- \"Links\" moves to the top (was second). (links)"},
        {"{'block':'month'},{'block':'a'},{'block':'b'}", "{'block':'a'},{'block':'b'},{'block':'month'}",
         "\n- \"The month\" moves to the end (was first). (month)"},
        {"{'block':'month'},{'block':'a'},{'block':'b'},{'block':'c'}", "{'block':'a'},{'block':'month'},{'block':'b'},{'block':'c'}",
         "\n- \"a\" moves to the top (was second). (a)"},
        {"{'block':'month'}", "{'block':'links'},{'block':'month'}", "\n- \"Links\" is new on the page, at the top. (links)"},
        {"{'block':'month'}", "{'block':'month'},{'block':'links'}", "\n- \"Links\" is new on the page, at the end. (links)"},
        {"{'block':'month'},{'block':'a_b'}", "{'block':'month'},{'block':'links'},{'block':'a_b'}",
         "\n- \"Links\" is new on the page, as the second block. (links)"},
        {"{'block':'month'},{'block':'links'}", "{'block':'month'}", "\n- \"Links\" is no longer on the page (was second). (links)"},
        {"{'block':'month'},{'block':'month'}", "{'block':'month'}", "\n- \"The month\" is no longer on the page (was second). (month)"}};
    page_check(test, &page_blocks, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_a_page_sets_for_a_block(ctest_t *test) {
    static const screendiff_kit_case cases[] = {
        {"{'block':'links','width':'full'}", "{'block':'links','width':'half'}", "\n- \"Links\" gets half the width, before the full width. (links)"},
        {"{'block':'links','width':'third'}", "{'block':'links'}", "\n- \"Links\" gets its usual width, before a third of the width. (links)"},
        {"{'block':'links','title':'Ways'}", "{'block':'links','title':'Ways out'}",
         "\n- \"Links\" is called \"Ways out\" on this page, before \"Ways\". (links)"},
        {"{'block':'links'}", "{'block':'links','title':'Ways'}", "\n- \"Links\" is called \"Ways\" on this page, before by its own name. (links)"},
        {"{'block':'links','title':'Ways'}", "{'block':'links'}", "\n- \"Links\" is called by its own name again, before \"Ways\". (links)"},
        {"{'block':'my_shifts','settings':{'days':'14'}}", "{'block':'my_shifts','settings':{'days':'31'}}",
         "\n- \"Your shifts\": Days is 31, before 14. (my_shifts)"},
        {"{'block':'my_shifts'}", "{'block':'my_shifts','settings':{'days':'31'}}", "\n- \"Your shifts\": Days is 31, before its usual value. (my_shifts)"},
        {"{'block':'my_shifts','settings':{'days':'14'}}", "{'block':'my_shifts'}",
         "\n- \"Your shifts\": Days has its usual value again, before 14. (my_shifts)"},
        {"{'block':'links'}", "{'block':'links','self_titled':true}", "\n- \"Links\" writes its heading itself now. (links)"},
        {"{'block':'links','self_titled':true}", "{'block':'links','self_titled':false}", "\n- \"Links\" gets its heading from the page now. (links)"},
        {"{'block':'links'}", "{'block':'links','counts':true}", "\n- \"Links\" shows how many there are now. (links)"},
        {"{'block':'links','counts':true}", "{'block':'links'}", "\n- \"Links\" no longer shows how many there are. (links)"}};
    page_check(test, &page_blocks, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[0], SCREENDIFF_CHANGED);
}

static void t_each_block_is_marked(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&page_blocks, "{'block':'month'},{'block':'links'},{'block':'a'}",
                                             "{'block':'links','width':'half'},{'block':'month'},{'block':'b'},{'block':'a','title':'x'}"),
                 "\n- \"Links\" moves to the top (was second). (links)\n- \"Links\" gets half the width, before its usual width. (links)\n"
                 "- \"b\" is new on the page, as the third block. (b)\n- \"a\" is called \"x\" on this page, before by its own name. (a)");
    CHECK_EQ_U64(test, screendiff_kit_found.entries[0], SCREENDIFF_MOVED);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[1], SCREENDIFF_SAME);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[2], SCREENDIFF_ADDED);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[3], SCREENDIFF_CHANGED);
}

static void t_a_new_page(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(true, "", "{'name':'d','title':'Drinks','address':'/drinks','need':['basic'],'menu':{'place':3,'icon':'star'},"
                                                     "'blocks':[{'block':'links'},{'block':'some_bar'}]}"),
                 "\n- A new page, \"Drinks\", at /drinks, in the menu at place 3, with \"Links\", \"some bar\".\n- It is for everybody on the team.");
    CHECK_EQ_U64(test, screendiff_kit_found.menu, SCREENDIFF_ADDED);
    CHECK_EQ_STR(test, screendiff_kit_told(true, "", "{'title':'Drinks','address':'/drinks','need':['owner'],'blocks':[{'block':'links'}]}"),
                 "\n- A new page, \"Drinks\", at /drinks, with \"Links\".\n- It is for the owners only.");
}

static void t_order_of_keys_and_spaces_are_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(true, "{'title':'A','need':['basic'],'blocks':[{'block':'a','settings':{'x':'1','y':'2'}}]}",
                                           " { 'blocks' : [ { 'settings':{'y':'2', 'x':'1'} , 'block':'a','title':'',"
                                           "'counts':false}],\n'need':['basic'],'title':'A' }"),
                 "\nNothing differs.");
    CHECK_EQ_U64(test, screendiff_kit_found.count, 0);
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'document':[{'id':'a','text':{'@call':'f','args':{'x':1,'y':{'p':2,'q':3}}}}]}",
                                           "{'document':[{'text':{'args':{'y':{'q':3,'p':2},'x':1},'@call':'f'},'id':'a'}]}"),
                 "\nNothing differs.");
}

static void t_what_is_no_document_is_not_read(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(true, "{'a':1}", "{'a':"), "not read");
    CHECK_EQ_STR(test, screendiff_kit_told(true, "[]", "{'a':1}"), "not read");
    CHECK_EQ_STR(test, screendiff_kit_told(false, "{'a':1}", ""), "not read");
}

CTEST_SUITE("screendiff_page", {"what_a_page_says_about_itself", t_what_a_page_says_about_itself}, {"who_may_see_a_page", t_who_may_see_a_page},
            {"the_place_in_the_menu", t_the_place_in_the_menu}, {"the_menu_is_told_apart", t_the_menu_is_told_apart},
            {"the_order_of_the_blocks", t_the_order_of_the_blocks}, {"what_a_page_sets_for_a_block", t_what_a_page_sets_for_a_block},
            {"each_block_is_marked", t_each_block_is_marked}, {"a_new_page", t_a_new_page},
            {"order_of_keys_and_spaces_are_nothing", t_order_of_keys_and_spaces_are_nothing},
            {"what_is_no_document_is_not_read", t_what_is_no_document_is_not_read})
