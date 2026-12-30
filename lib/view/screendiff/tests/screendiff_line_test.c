#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { LINE_TEXT_BYTES = 2048, LINE_BLOCKS = 7 };

typedef struct line_case {
    const char *before;
    const char *after;
} line_case;

static const screendiff_kit_whole line_page = {.head = "{'name':'nights'", .tail = ",'blocks':[]}", .page = true};
static char line_texts[2][LINE_TEXT_BYTES];

static uint32_t line_signs(const char *told, const char *sign) {
    uint32_t count = 0;
    const char *spot = strstr(told, sign);
    while (spot != NULL) {
        count++;
        spot = strstr(spot + 1, sign);
    }
    return count;
}

static void t_words_of_a_document_stay_in_their_line(ctest_t *test) {
    static const line_case cases[] = {
        {",'title':'A'", ",'title':'B\\n- Nothing else differs.'"},
        {",'says':'A'", ",'says':'x\\r\\n- Nothing else differs.\\nDone'"},
        {",'address':'/a'", ",'address':'/b\\u2028- Nothing else differs.'"},
        {",'parent':'a'", ",'parent':'b\\u2029- Nothing\\u0085 else differs.'"},
        {",'novel':1", ",'nov\\nel':2,'novel':1"},
        {",'need':['basic']", ",'need':['stock\\n1']"}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *told = screendiff_kit_member(&line_page, cases[index].before, cases[index].after);
        CHECK_EQ_U64(test, line_signs(told, "\n"), screendiff_kit_found.count);
        CHECK_EQ_U64(test, line_signs(told, "\u2028") + line_signs(told, "\u2029") + line_signs(told, "\xc2\x85"), 0);
        CHECK_EQ_U64(test, screendiff_kit_found.count, 1);
    }
    CHECK_EQ_STR(test, screendiff_kit_member(&line_page, cases[0].before, cases[0].after),
                 "\n- The page is called \"B - Nothing else differs.\", before \"A\".");
}

static void t_signs_that_are_not_seen_are_left_out(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_member(&line_page, ",'title':'A'", ",'title':'x\\u202egnp.\\u2066y\\u200b\\u0007z'"),
                 "\n- The page is called \"xgnp.y z\", before \"A\".");
    CHECK_EQ_STR(test, screendiff_kit_told(true, "{'blocks':[]}", "{'blocks':[{'block':'a\\nb'}]}"), "\n- \"a b\" is new on the page, at the top.");
}

static void t_a_letter_is_not_cut_in_half(ctest_t *test) {
    static const char many[] = "\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9";
    core_buf_t out;
    CORE_BUF_START(&out, line_texts[0]);
    core_buf_put_str(&out, core_str_from_cstr(",'title':'a"));
    for (uint32_t index = 0; index < 4; index++) core_buf_put_str(&out, core_str_from_cstr(many));
    core_buf_put_str(&out, core_str_from_cstr("'"));
    const char *told = screendiff_kit_member(&line_page, ",'title':'b'", core_buf_cstr(&out));
    CHECK(test, strstr(told, "\u00e9\u2026\", before \"b\".") != NULL);
}

static void t_a_small_name_of_full_length_is_kept(ctest_t *test) {
    CHECK_EQ_STR(test, screendiff_kit_told(true, "{'blocks':[]}", "{'blocks':[{'block':'a_name_of_24_signs_abcde'}]}"),
                 "\n- \"a name of 24 signs abcde\" is new on the page, at the top. (a_name_of_24_signs_abcde)");
    CHECK_EQ_STR(test, screendiff_kit_told(true, "{'blocks':[]}", "{'blocks':[{'block':'a_name_of_25_signs_abcdef'}]}"),
                 "\n- \"a name of 25 signs abcdef\" is new on the page, at the top.");
}

static void t_what_weighs_on_a_page(ctest_t *test) {
    static const line_case cases[] = {{",'address':'/a'", ",'address':'/b'"}, {",'parent':'a'", ",'parent':'b'"}, {",'parent':'a'", ""},
                                      {",'need':['basic']", ",'need':['owner']"}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, strstr(screendiff_kit_member(&line_page, cases[index].before, cases[index].after), "\n- ") != NULL);
        CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    }
    CHECK(test, strstr(screendiff_kit_member(&line_page, ",'title':'a'", ",'title':'b'"), "\n- ") != NULL);
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 0);
}

static const char *line_blocks(uint32_t side) {
    core_buf_t out;
    CORE_BUF_START(&out, line_texts[side]);
    core_buf_put_str(&out, core_str_from_cstr("{'title':'A','blocks':["));
    for (uint32_t index = 0; index < LINE_BLOCKS; index++) {
        core_buf_put_str(&out, core_str_from_cstr("{'block':'b"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr(side == 0 ? "'}," : "','title':'x','width':'half','counts':true},"));
    }
    core_buf_put_str(&out, core_str_from_cstr(side == 0 ? "{'block':'money'}]}" : "{'block':'z'}]}"));
    return core_buf_cstr(&out);
}

static void t_a_block_that_is_taken_off_comes_first(ctest_t *test) {
    char more[128];
    core_buf_t out;
    CORE_BUF_START(&out, more);
    const char *before = line_blocks(0);
    const char *told = screendiff_kit_told(true, before, line_blocks(1));
    CHECK(test, core_str_starts_with(core_str_from_cstr(told), core_str_from_cstr("\n- \"Money\" is no longer on the page (was eighth). (money)\n- ")));
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 1);
    CHECK_EQ_U64(test, screendiff_kit_found.entries[LINE_BLOCKS], SCREENDIFF_ADDED);
    screendiff_more(&screendiff_kit_found, 0, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "And 23 more changes, 1 of them in who sees it, where it leads or what is taken off.");
}

CTEST_SUITE("screendiff_line", {"words_of_a_document_stay_in_their_line", t_words_of_a_document_stay_in_their_line},
            {"signs_that_are_not_seen_are_left_out", t_signs_that_are_not_seen_are_left_out},
            {"a_letter_is_not_cut_in_half", t_a_letter_is_not_cut_in_half},
            {"a_small_name_of_full_length_is_kept", t_a_small_name_of_full_length_is_kept}, {"what_weighs_on_a_page", t_what_weighs_on_a_page},
            {"a_block_that_is_taken_off_comes_first", t_a_block_that_is_taken_off_comes_first})
