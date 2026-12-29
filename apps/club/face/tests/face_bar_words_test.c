#include <stdio.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"

enum { WORDS_DATA_BYTES = 8192 };

typedef struct words_case {
    const char *row;
    const char *said;
} words_case;

typedef struct words_sheet {
    const char *block;
    const char *head;
    const words_case *cases;
    size_t count;
} words_sheet;

static char words_data[WORDS_DATA_BYTES];

static const char words_group[] =
    "{\"likes\":{\"it\":{\"id\":\"new-1\",\"name\":\"Ciders\",\"kind\":\"new\",\"state\":\"waiting\",\"till_words\":null,"
    "\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,\"old_name\":null,\"in_till\":false}},"
    "\"changes\":{\"rows\":[]},\"groups\":{\"rows\":[{\"like\":\"it\"";

static const char words_change[] =
    "{\"likes\":{\"it\":{\"id\":\"17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"refused\",\"till_words\":null,"
    "\"till_words_cut\":null,\"server_words\":null,\"in_till\":true,\"new_name\":null,\"old_name\":\"Gin tonic\","
    "\"group_asked\":false,\"new_group\":null,\"new_group_number\":null,\"old_group\":\"Long drinks\",\"old_group_number\":10,"
    "\"old_groups_count\":1,\"new_price_cents\":900,\"old_price_cents\":850,\"new_sale\":null}},"
    "\"groups\":{\"rows\":[]},\"changes\":{\"rows\":[{\"like\":\"it\"";

static const char words_recipe[] =
    "{\"drink\":{\"none\":[],\"rows\":[]},\"likes\":{\"it\":{\"id\":\"501\",\"stock\":true,\"recipe\":\"none\",\"size_milli\":null,"
    "\"unit\":null,\"used_by_count\":2,\"more_users_count\":null,\"parts\":[],\"plain\":[]}},"
    "\"recipe\":{\"none\":[],\"rows\":[{\"like\":\"it\"";

static const char words_articles[] =
    "{\"likes\":{\"it\":{\"id\":\"1\",\"title\":\"Closing\",\"tags\":\"bar, cash\",\"more_tags\":false,\"changed_day\":\"2026-12-04\","
    "\"owners_only\":false,\"other_year\":false}},\"articles\":{\"none\":[],\"rows\":[{\"like\":\"it\"";

static const char words_unread[] =
    "{\"likes\":{\"it\":{\"id\":\"1\",\"title\":\"Closing\",\"tags\":\"bar, cash\",\"more_tags\":false,\"changed_day\":\"2026-12-04\","
    "\"owners_only\":false,\"other_year\":false,\"to_read_count\":1}},\"unread\":{\"none\":[],\"rows\":[{\"like\":\"it\"";

static const char words_article[] =
    "{\"likes\":{\"it\":{\"id\":\"1\",\"tags\":\"bar, cash\",\"more_tags\":false,\"version_number\":1,\"owners_only\":false,"
    "\"article_number\":1,\"say_title\":\"Closing\",\"archived\":false,\"for_everyone\":false,\"for_you\":false,\"for_bar\":false,"
    "\"for_door\":false,\"for_positions\":false,\"changed_since\":false,\"confirm\":\"none\",\"to_confirm\":null,\"to_next\":null,"
    "\"to_start\":null,\"text\":[],\"links\":[]}},\"article\":{\"none\":[],\"rows\":[{\"like\":\"it\"";

static const char *words_said(const char *name, const char *head, const char *row) {
    const screenfile_block *block = face_day_kit_read(name, SCREENFILE_WIDE);
    int bytes = snprintf(words_data, sizeof words_data, "%s%s}]}}", head, row);
    if (block == NULL || bytes <= 0 || (size_t)bytes >= sizeof words_data) return "no block or no room";
    return say_kit_said(block->drawn.document, words_data);
}

static void words_check(ctest_t *test, words_sheet sheet) {
    for (size_t index = 0; index < sheet.count; index++) {
        const words_case *wanted = &sheet.cases[index];
        CHECK_EQ_STR(test, words_said(sheet.block, sheet.head, wanted->row), wanted->said);
    }
}

static const words_case words_groups[] = {
    {"", "Ciders|New group"},
    {",\"server_words\":\"iCash didn't answer\"", "Ciders|iCash didn't answer|New group"},
    {",\"state\":\"refused\",\"till_words\":\"No room\",\"till_words_cut\":false",
     "Ciders|Refused by the till, Ask for it again or drop it|\xE2\x80\x9CNo room\xE2\x80\x9D|New group"},
    {",\"state\":\"refused\",\"till_words\":\"No room for the til\",\"till_words_cut\":true",
     "Ciders|Refused by the till, Ask for it again or drop it|\xE2\x80\x9CNo room for the til\xE2\x80\xA6\xE2\x80\x9D|New group"},
    {",\"state\":\"unclear\",\"kind\":\"change\",\"in_till\":true,\"new_name\":\"Cider\"", "Ciders|Not understood|New name Cider (now (no name))"},
};

static void t_only_what_the_till_said_of_a_group_is_quoted(ctest_t *test) {
    words_check(test, (words_sheet){"till_changes", words_group, words_groups, sizeof words_groups / sizeof words_groups[0]});
}

static const words_case words_changes[] = {
    {",\"server_words\":\"iCash didn't answer twice; check iCash, then change it again\"",
     "Gin tonic|Refused by the till, Ask again or ask for the old value|iCash didn't answer twice; check iCash, then change it again|"
     "New price 9.00\xC2\xA0\xE2\x82\xAC (now 8.50\xC2\xA0\xE2\x82\xAC)"},
    {",\"till_words\":\"Too cheap\",\"till_words_cut\":false",
     "Gin tonic|Refused by the till, Ask again or ask for the old value|\xE2\x80\x9CToo cheap\xE2\x80\x9D|"
     "New price 9.00\xC2\xA0\xE2\x82\xAC (now 8.50\xC2\xA0\xE2\x82\xAC)"},
    {",\"till_words\":\"Too cheap for the til\",\"till_words_cut\":true",
     "Gin tonic|Refused by the till, Ask again or ask for the old value|\xE2\x80\x9CToo cheap for the til\xE2\x80\xA6\xE2\x80\x9D|"
     "New price 9.00\xC2\xA0\xE2\x82\xAC (now 8.50\xC2\xA0\xE2\x82\xAC)"},
};

static void t_only_what_the_till_said_of_a_product_is_quoted(ctest_t *test) {
    words_check(test, (words_sheet){"till_changes", words_change, words_changes, sizeof words_changes / sizeof words_changes[0]});
}

static const words_case words_gaps[] = {
    {",\"state\":\"waiting\",\"name\":null,\"old_price_cents\":null,\"old_group\":null,\"old_groups_count\":null,\"in_till\":false",
     "(no name)|New price 9.00\xC2\xA0\xE2\x82\xAC"},
    {",\"kind\":\"new\",\"state\":\"waiting\",\"in_till\":false,\"group_asked\":true,\"old_groups_count\":null",
     "Gin tonic|New product, Group without a name, Price 9.00\xC2\xA0\xE2\x82\xAC"},
    {",\"kind\":\"new\",\"state\":\"group_waits\",\"in_till\":false,\"new_group\":\"Ciders\",\"new_sale\":\"off\"",
     "Gin tonic|Waiting for its group|New product, Group Ciders, Price 9.00\xC2\xA0\xE2\x82\xAC, Not on sale at first"},
    {",\"state\":\"waiting\",\"new_price_cents\":null,\"group_asked\":true,\"new_group_number\":7,\"old_group\":null,"
     "\"old_group_number\":null,\"old_groups_count\":0",
     "Gin tonic|New group 7 (now no group)"},
    {",\"state\":\"waiting\",\"new_price_cents\":null,\"group_asked\":true,\"new_group\":\"Ciders\",\"old_groups_count\":3",
     "Gin tonic|New group Ciders (now Long drinks and 2 more)"},
    {",\"state\":\"waiting\",\"new_price_cents\":null,\"new_sale\":\"off\"", "Gin tonic|Take it off sale"},
};

static void t_what_is_not_known_of_a_change_hides_no_line(ctest_t *test) {
    words_check(test, (words_sheet){"till_changes", words_change, words_gaps, sizeof words_gaps / sizeof words_gaps[0]});
}

static const words_case words_recipes[] = {
    {"", "### Recipe|Stock item, no size, used by 2 recipes."},
    {",\"size_milli\":700000,\"unit\":\"ml\",\"used_by_count\":1,\"more_users_count\":0,\"plain\":[{\"id\":\"9\",\"role\":\"user\","
     "\"name\":null,\"article_code\":null,\"product_number\":9,\"amount_milli\":40000,\"unit\":null}]",
     "### Recipe|product 9, not on the menu|40 in|Stock item, bottle 700 ml, used by 1 recipe."},
    {",\"stock\":false,\"recipe\":\"parts\",\"used_by_count\":null,\"parts\":[{\"id\":\"501\",\"to_product\":\"product:501\","
     "\"role\":\"part\",\"name\":null,\"amount_milli\":2000,\"unit\":null}],\"plain\":[{\"id\":\"9\",\"role\":\"part\",\"name\":null,"
     "\"article_code\":\"A-9\",\"product_number\":9,\"amount_milli\":1000,\"unit\":\"piece\"}]",
     "### Recipe|(no name)|2|supplier article A-9|1 piece"},
    {",\"stock\":false,\"used_by_count\":null", "### Recipe|No recipe yet."},
};

static void t_what_is_not_known_of_a_recipe_hides_no_line(ctest_t *test) {
    words_check(test, (words_sheet){"product", words_recipe, words_recipes, sizeof words_recipes / sizeof words_recipes[0]});
}

static const words_case words_tags[] = {
    {"", "Closing|bar, cash \xC2\xB7 4 Dec"},
    {",\"more_tags\":true", "Closing|bar, cash ... \xC2\xB7 4 Dec"},
    {",\"tags\":null,\"more_tags\":null", "Closing|4 Dec"},
};

static void t_a_list_of_articles_says_that_there_are_more_tags(ctest_t *test) {
    words_check(test, (words_sheet){"articles", words_articles, words_tags, sizeof words_tags / sizeof words_tags[0]});
}

static const words_case words_tags_unread[] = {
    {",\"more_tags\":true",
     "1|to read|### Please read|Closing|bar, cash ... \xC2\xB7 4 Dec|An article stays here until you have said that you read it."},
    {",\"tags\":null,\"more_tags\":null",
     "1|to read|### Please read|Closing|4 Dec|An article stays here until you have said that you read it."},
};

static void t_what_must_be_read_says_that_there_are_more_tags(ctest_t *test) {
    words_check(test, (words_sheet){"must_read", words_unread, words_tags_unread, sizeof words_tags_unread / sizeof words_tags_unread[0]});
}

static const words_case words_tags_article[] = {
    {"", "bar, cash"},
    {",\"more_tags\":true", "bar, cash ..."},
    {",\"tags\":null,\"more_tags\":null", ""},
};

static void t_an_article_says_that_there_are_more_tags(ctest_t *test) {
    words_check(test, (words_sheet){"article", words_article, words_tags_article, sizeof words_tags_article / sizeof words_tags_article[0]});
}

CTEST_SUITE("face_bar_words",
            {"only_what_the_till_said_of_a_group_is_quoted", t_only_what_the_till_said_of_a_group_is_quoted},
            {"only_what_the_till_said_of_a_product_is_quoted", t_only_what_the_till_said_of_a_product_is_quoted},
            {"what_is_not_known_of_a_change_hides_no_line", t_what_is_not_known_of_a_change_hides_no_line},
            {"what_is_not_known_of_a_recipe_hides_no_line", t_what_is_not_known_of_a_recipe_hides_no_line},
            {"a_list_of_articles_says_that_there_are_more_tags", t_a_list_of_articles_says_that_there_are_more_tags},
            {"what_must_be_read_says_that_there_are_more_tags", t_what_must_be_read_says_that_there_are_more_tags},
            {"an_article_says_that_there_are_more_tags", t_an_article_says_that_there_are_more_tags})
