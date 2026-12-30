#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { PAIRS_BYTES = 16000, PAIRS_LONG = 150, PAIRS_LONG_ROOM = 200 };

typedef struct pairs_letter {
    const char *letter;
    uint32_t before;
    char end;
    uint8_t reserved[3];
} pairs_letter;

static const screendiff_kit_whole pairs_two = {
    .head = "{'document':[{'id':'a','component':'Button','child':'first','action':{'event':{'name':'_go','context':{'to':'link:x'}}}},"
            "{'id':'b','component':'Button','child':'second','action':{'event':{'name':'_go','context':{'to':'link:y'}}}},",
    .tail = "]}"};
static const screendiff_kit_whole pairs_one = {.head = "{'document':[", .tail = "]}"};
static const screendiff_kit_whole pairs_row = {
    .head = "{'document':[{'id':'a','component':'Button','child':'row','action':{'event':{'name':'_go','context':{'to':'link:x'}}}},"
            "{'id':'first','text':'Delete'},{'id':'second','text':'for good'},{'id':'data','text':{'@path':'how_many'}},"
            "{'id':'made','text':{'@call':'f','args':{'then':'x'}}},{'id':'more','text':{'@call':'g','args':{'then':'x'}}},",
    .tail = "]}"};
static char pairs_texts[2][PAIRS_BYTES];

static void pairs_check(ctest_t *test, const screendiff_kit_whole *whole, const screendiff_kit_case *one) {
    CHECK_EQ_STR(test, screendiff_kit_member(whole, one->before, one->after), one->told);
    CHECK(test, screendiff_kit_found.weighty > 0);
}

static void t_two_buttons_with_the_same_words(ctest_t *test) {
    static const screendiff_kit_case renamed = {"{'id':'first','text':'Open'},{'id':'second','text':'Open'}",
                                                "{'id':'first','text':'Open'},{'id':'second','text':'Show'}",
                                                "\n- The button \"Open\" is called \"Show\" now. It still leads to the page \"y\" outside."};
    static const screendiff_kit_case exchanged = {
        "{'id':'a','child':'t','action':{'event':{'name':'post.stop'}}},{'id':'b','child':'u','action':{'event':{'name':'_back'}}},{'id':'t','text':'Open'},"
        "{'id':'u','text':'Open'}",
        "{'id':'a','child':'t','action':{'event':{'name':'_back'}}},{'id':'b','child':'u','action':{'event':{'name':'post.stop'}}},{'id':'t','text':'Open'},"
        "{'id':'u','text':'Open'}",
        "\n- The button \"Open\" goes back now, before: does \"Stop\".\n- The button \"Open\" does \"Stop\" now, before: goes back."};
    pairs_check(test, &pairs_two, &renamed);
    pairs_check(test, &pairs_one, &exchanged);
}

static void t_moved_and_renamed(ctest_t *test) {
    static const screendiff_kit_case moved = {
        "{'id':'r','children':['a']},{'id':'s','children':[]},{'id':'a','child':'t','action':{'event':{'name':'_back'}}},{'id':'t','text':'Open'}",
        "{'id':'r','children':[]},{'id':'s','children':['a']},{'id':'a','child':'t','action':{'event':{'name':'_back'}}},{'id':'t','text':'Show'}",
        "\n- The button \"Open\" is called \"Show\" now. It still goes back.\n- The way it is drawn changed: 2 parts are changed."};
    pairs_check(test, &pairs_one, &moved);
}

static void t_one_out_and_another_in(ctest_t *test) {
    static const screendiff_kit_case other = {
        "{'id':'a','child':'t','action':{'event':{'name':'post.stop'}}},{'id':'t','text':'Open'}",
        "{'id':'b','child':'u','action':{'event':{'name':'_back'}}},{'id':'u','text':'Open'}",
        "\n- The button \"Open\" is new: it goes back.\n- The button \"Open\" is no longer there (it does \"Stop\").\n- The words \"Open\" are new.\n"
        "- The words \"Open\" are gone.\n- The way it is drawn changed: 1 part is new, 1 part is gone."};
    static const screendiff_kit_case same = {
        "{'id':'a','child':'t','action':{'event':{'name':'post.stop'}}},{'id':'t','text':'Open'}",
        "{'id':'a','child':'u','action':{'event':{'name':'_back'}}},{'id':'u','text':'Send'}",
        "\n- The button \"Open\" is called \"Send\" now.\n- The button \"Send\" goes back now, before: does \"Stop\".\n"
        "- The way it is drawn changed: 1 part is changed."};
    pairs_check(test, &pairs_one, &other);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    pairs_check(test, &pairs_one, &same);
}

static void t_words_that_enter_or_leave_a_button(ctest_t *test) {
    static const char bare[] = "{'id':'row','children':['first']}";
    static const screendiff_kit_case cases[] = {
        {bare, "{'id':'row','children':['first','second']}", "\n- The words \"for good\" stand in the button \"Delete\" now."},
        {"{'id':'row','children':['first','second']}", bare, "\n- The words \"for good\" no longer stand in the button \"Delete\"."},
        {bare, "{'id':'row','children':['first','data']}", "\n- Words from \"how many\" stand in the button \"Delete\" now."},
        {"{'id':'row','children':['first','data']}", bare, "\n- Words from \"how many\" no longer stand in the button \"Delete\"."},
        {bare, "{'id':'row','children':['first','made']}", "\n- Words made from the data stand in the button \"Delete\" now."},
        {"{'id':'row','children':['first','made']}", bare, "\n- Words made from the data no longer stand in the button \"Delete\"."},
        {bare, "{'id':'row','children':['first','made','more']}", "\n- Words made from the data stand in the button \"Delete\" now, at 2 places."},
        {"{'id':'row','children':['first','made','more']}", bare, "\n- Words made from the data no longer stand in the button \"Delete\", at 2 places."}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *told = screendiff_kit_member(&pairs_row, cases[index].before, cases[index].after);
        CHECK(test, core_str_starts_with(core_str_from_cstr(told), core_str_from_cstr(cases[index].told)));
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
        CHECK_EQ_U64(test, screendiff_kit_found.count, 2);
    }
}

static void t_words_deep_in_a_button_and_words_that_are_gone(ctest_t *test) {
    static const screendiff_kit_case gone = {"{'id':'row','children':['first','hold']},{'id':'hold','children':['deep']},{'id':'deep','text':'at once'}",
                                             "{'id':'row','children':['first','hold']},{'id':'hold','children':[]}",
                                             "\n- The words \"at once\" are gone.\n- The way it is drawn changed: 1 part is changed."};
    static const screendiff_kit_case other = {"{'id':'row','children':['first','hold']},{'id':'hold','children':['deep']},{'id':'deep','text':'at once'}",
                                              "{'id':'row','children':['first','hold']},{'id':'hold','children':['deep']},{'id':'deep','text':'for ever'}",
                                              "\n- The words \"at once\" become \"for ever\"."};
    pairs_check(test, &pairs_row, &gone);
    pairs_check(test, &pairs_row, &other);
}

static void t_two_words_in_a_button_change_places(ctest_t *test) {
    static const screendiff_kit_case turned = {"{'id':'row','children':['first','second']}", "{'id':'row','children':['second','first']}",
                                               "\n- The button \"Delete\" is called \"for good\" now. It still leads to the page \"x\" outside.\n"
                                               "- The way it is drawn changed: 1 part is changed."};
    pairs_check(test, &pairs_row, &turned);
}

static uint32_t pairs_many(uint32_t count) {
    for (uint32_t side = 0; side < 2; side++) {
        core_buf_t out;
        CORE_BUF_START(&out, pairs_texts[side]);
        core_buf_put_str(&out, core_str_from_cstr("{'document':[{'id':'z'}"));
        for (uint32_t index = 0; index < count; index++) {
            char one[PAIRS_LONG_ROOM];
            (void)snprintf(one, sizeof one, ",{'id':'b%u','child':'t%u','action':{'event':{'name':'_back'}}},{'id':'t%u','text':'%s%u'}", index, index, index,
                           side == 0 ? "One " : "Two ", index);
            core_buf_put_str(&out, core_str_from_cstr(one));
        }
        core_buf_put_str(&out, core_str_from_cstr("]}"));
    }
    (void)screendiff_kit_told(false, pairs_texts[0], pairs_texts[1]);
    return screendiff_kit_found.count;
}

static void t_many_buttons_are_counted_right(ctest_t *test) {
    static const uint32_t counts[] = {30, 32, 33, 64, 120};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        CHECK_EQ_U64(test, pairs_many(counts[index]), counts[index]);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, counts[index]);
    }
}

static bool pairs_letters_whole(const char *told) {
    const unsigned char *text = (const unsigned char *)told;
    uint32_t left = 0;
    for (size_t index = 0; text[index] != 0; index++) {
        bool inside = (text[index] & 0xC0) == 0x80;
        if (inside != (left > 0)) return false;
        if (inside) left--;
        else if (text[index] >= 0xF0) left = 3;
        else if (text[index] >= 0xE0) left = 2;
        else if (text[index] >= 0xC0) left = 1;
    }
    return left == 0;
}

static void pairs_long(char *out, const pairs_letter *with) {
    size_t used = with->before;
    memset(out, 'x', used);
    while (used < PAIRS_LONG) used += (size_t)snprintf(out + used, PAIRS_LONG_ROOM - used, "%s", with->letter);
    out[used] = with->end;
    out[used + 1] = '\0';
}

static uint32_t pairs_longest(const char *one, const char *two) {
    uint32_t longest = 0;
    for (uint32_t side = 0; side < 2; side++) {
        const char *mine = side == 0 ? one : two;
        (void)snprintf(pairs_texts[side], PAIRS_BYTES,
                       "{'title':'%s','document':[{'id':'q'}],'pressed':[{'id':'go','child':'w','action':{'event':{'name':'post.stop','context':{'%s':'%s'}}},"
                       "'@checks':[{'condition':{'@path':'x'},'message':'%s'}]},{'id':'w','text':'%s'},{'id':'v','text':'%s'}]}",
                       mine, one, mine, mine, one, mine);
    }
    if (!pairs_letters_whole(screendiff_kit_told(false, pairs_texts[0], pairs_texts[1]))) return 0;
    for (uint32_t line = 0; line < screendiff_shown(&screendiff_kit_found); line++) {
        core_str_t words = screendiff_words(&screendiff_kit_found, line);
        if (words.len == 0 || words.ptr[words.len - 1] != '.') return 0;
        if (words.len > longest) longest = words.len & UINT32_MAX;
    }
    return longest;
}

static void t_no_letter_is_cut_and_every_line_ends(ctest_t *test) {
    static const char *const letters[] = {"\u00e9", "\u20ac", "\U0001f389"};
    for (uint32_t index = 0; index < 24; index++) {
        char one[PAIRS_LONG_ROOM];
        char two[PAIRS_LONG_ROOM];
        const pairs_letter first = {.letter = letters[index % 3], .before = index / 3, .end = 'a'};
        const pairs_letter second = {.letter = letters[index % 3], .before = index / 3, .end = 'b'};
        pairs_long(one, &first);
        pairs_long(two, &second);
        uint32_t longest = pairs_longest(one, two);
        CHECK(test, longest > SCREENDIFF_LINE_BYTES - 40 && longest <= SCREENDIFF_LINE_BYTES);
        CHECK_EQ_U64(test, screendiff_kit_found.count, 4);
    }
}

CTEST_SUITE("screendiff_pairs", {"two_buttons_with_the_same_words", t_two_buttons_with_the_same_words}, {"moved_and_renamed", t_moved_and_renamed},
            {"one_out_and_another_in", t_one_out_and_another_in}, {"words_that_enter_or_leave_a_button", t_words_that_enter_or_leave_a_button},
            {"words_deep_in_a_button_and_words_that_are_gone", t_words_deep_in_a_button_and_words_that_are_gone},
            {"two_words_in_a_button_change_places", t_two_words_in_a_button_change_places},
            {"many_buttons_are_counted_right", t_many_buttons_are_counted_right},
            {"no_letter_is_cut_and_every_line_ends", t_no_letter_is_cut_and_every_line_ends})
