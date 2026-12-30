#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenweight/screenweight.h"

enum { WEIGHT_GROUP = 24, WEIGHT_CHAINS = 10, WEIGHT_CHAIN = 14, WEIGHT_TEXT = 32768, WEIGHT_ARENA = 1048576 };

static const char weight_says[] =
    "components: together hold more than a page can take. Each setting counts, a button's action and a date the most. Take parts out, or make a "
    "second screen.\n";

typedef struct weight_document {
    char room[WEIGHT_TEXT];
    core_buf_t text;
} weight_document;

static weight_document weight_parts;

static void weight_say(const char *words) {
    core_buf_put_str(&weight_parts.text, core_str_from_cstr(words));
}

static void weight_put(const char *words, uint32_t number, const char *rest) {
    weight_say(words);
    core_buf_put_u64(&weight_parts.text, number);
    weight_say(rest);
}

static void weight_begin(void) {
    (void)core_buf_init(&weight_parts.text, weight_parts.room, sizeof weight_parts.room);
}

static const char *weight_reasons(void) {
    return screendoc_kit_reasons(screendoc_kit_small("", core_buf_cstr(&weight_parts.text)), "today");
}

static void weight_groups(uint32_t leaves) {
    uint32_t groups = (leaves + WEIGHT_GROUP - 1) / WEIGHT_GROUP;
    weight_say("{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t group = 0; group < groups; group++) weight_put(group == 0 ? "\"g" : ",\"g", group, "\"");
    weight_say("]}");
    for (uint32_t group = 0; group < groups; group++) {
        uint32_t until = (group + 1) * WEIGHT_GROUP < leaves ? (group + 1) * WEIGHT_GROUP : leaves;
        weight_put(",{\"id\":\"g", group, "\",\"component\":\"Column\",\"children\":[");
        for (uint32_t leaf = group * WEIGHT_GROUP; leaf < until; leaf++) weight_put(leaf % WEIGHT_GROUP == 0 ? "\"x" : ",\"x", leaf, "\"");
        weight_say("]}");
    }
}

static void weight_kept(uint32_t letters) {
    enum { TEXTS = 21 };
    const char *sum = screendoc_kit_sum();
    weight_begin();
    weight_groups(TEXTS);
    for (uint32_t leaf = 0; leaf < TEXTS; leaf++) {
        weight_put(",{\"id\":\"x", leaf, "\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"");
        weight_say(sum);
        weight_say(leaf == 0 ? screendoc_kit_repeated("w", letters) : "w");
        weight_say("\"}}}");
    }
}

static void weight_sent(uint32_t letters) {
    enum { COLUMNS = WEIGHT_CHAINS * WEIGHT_CHAIN };
    weight_begin();
    weight_say("{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t chain = 0; chain < WEIGHT_CHAINS; chain++) weight_put(chain == 0 ? "\"column_in_chain_" : ",\"column_in_chain_", chain * WEIGHT_CHAIN, "\"");
    weight_say("]}");
    for (uint32_t column = 0; column < COLUMNS; column++) {
        bool last = column % WEIGHT_CHAIN == WEIGHT_CHAIN - 1;
        weight_put(",{\"id\":\"column_in_chain_", column, "\",\"component\":\"Column\",\"align\":\"end\",\"weight\":1");
        if (!last) weight_say(",\"justify\":\"end\"");
        weight_put(last ? ",\"children\":[\"d" : ",\"children\":[\"column_in_chain_", last ? column / WEIGHT_CHAIN : column + 1, "\"]}");
    }
    for (uint32_t chain = 0; chain < WEIGHT_CHAINS; chain++) {
        weight_put(",{\"id\":\"d", chain, "\",\"component\":\"Text\",\"text\":\"");
        weight_say(screendoc_kit_repeated("w", chain == 0 ? letters : 1));
        weight_say("\"}");
    }
}

static screenweight weight_counted(ctest_t *test) {
    static _Alignas(16) unsigned char bytes[WEIGHT_ARENA];
    core_arena_t arena;
    const json_value_t *parts = NULL;
    screenweight weight = {0};
    CHECK(test, core_arena_init(&arena, bytes, sizeof bytes));
    const char *list = screendoc_kit_joined("[", core_buf_cstr(&weight_parts.text), "]");
    CHECK_EQ_I64(test, json_parse(&arena, core_str_from_cstr(list), NULL, (json_output_t){&parts, NULL}), JSON_OK);
    for (size_t index = 0; index < json_len(parts); index++) CHECK(test, screenweight_add(&weight, json_at(parts, index)));
    return weight;
}

static uint32_t weight_left(ctest_t *test, uint64_t now, uint64_t most) {
    CHECK(test, now < most && most - now < SCREENDOC_STORED_MAX / 2);
    return now < most ? (uint32_t)(most - now) / 8 * 8 : 0;
}

static void t_the_settings_of_a_document_weigh_at_most_35840(ctest_t *test) {
    weight_kept(4);
    uint32_t left = weight_left(test, weight_counted(test).kept, 35840);
    weight_kept(4 + left);
    CHECK(test, weight_counted(test).kept > 35840 - 8);
    CHECK_EQ_STR(test, weight_reasons(), "");
    weight_kept(12 + left);
    CHECK_EQ_STR(test, weight_reasons(), weight_says);
}

static void t_a_part_that_is_too_much_is_named(ctest_t *test) {
    weight_begin();
    weight_say("{\"id\":\"root\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"");
    weight_say(screendoc_kit_repeated("${5}", 256));
    weight_say("w\"}}}");
    const char *says = "part root: is too much for one part: one setting has more than 768 steps or puts more than 256 values together";
    CHECK(test, screendoc_kit_holds(weight_reasons(), says));
}

static const char *weight_deep_reasons(bool label, uint32_t sums, const char *last) {
    weight_begin();
    weight_say("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"sum\",\"nights\"]},"
               "{\"id\":\"nights\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
               "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},");
    weight_say(label ? "{\"id\":\"sum\",\"component\":\"Text\",\"text\":\"Sum\",\"@accessibility\":{\"label\":"
                     : "{\"id\":\"sum\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":");
    weight_say("{\"@call\":\"formatNumber\",\"args\":{\"value\":");
    for (uint32_t sum = 0; sum < sums; sum++) weight_say("{\"@call\":\"juiAdd\",\"args\":{\"b\":1,\"a\":");
    weight_say(last);
    for (uint32_t sum = 0; sum < sums; sum++) weight_say("}}");
    weight_say(label ? "}}}}" : "}}}");
    return screendoc_kit_reasons(screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", core_buf_cstr(&weight_parts.text)), "today");
}

static void t_a_part_goes_at_most_16_levels_deep_itself_counted(ctest_t *test) {
    static const char says[] = "part sum: goes more than 16 levels deep: its lists, its functions and what they are given stand inside each other, "
                               "the part itself is the first level. Make two parts, or take functions out.\n";
    const char *count = "{\"@call\":\"juiCount\",\"args\":{\"values\":{\"@path\":\"/nights/rows\"}}}";
    CHECK_EQ_STR(test, weight_deep_reasons(false, 5, count), "");
    CHECK_EQ_STR(test, weight_deep_reasons(true, 4, count), "");
    CHECK_EQ_STR(test, weight_deep_reasons(false, 6, count), says);
    CHECK_EQ_STR(test, weight_deep_reasons(true, 5, count), says);
    CHECK_EQ_STR(test, weight_deep_reasons(false, 6, "1"), "");
    CHECK_EQ_STR(test, weight_deep_reasons(true, 6, "1"), "");
    CHECK_EQ_STR(test, weight_deep_reasons(false, 7, "1"), says);
    CHECK_EQ_STR(test, weight_deep_reasons(true, 7, "1"), says);
    CHECK_EQ_STR(test, weight_deep_reasons(false, 29, "1"), says);
}

static void t_the_message_of_a_document_weighs_at_most_57344(ctest_t *test) {
    weight_sent(8);
    uint32_t left = weight_left(test, weight_counted(test).sent, 57344);
    weight_sent(8 + left);
    CHECK(test, weight_counted(test).sent > 57344 - 8);
    CHECK_EQ_STR(test, weight_reasons(), "");
    weight_sent(16 + left);
    CHECK_EQ_STR(test, weight_reasons(), weight_says);
}

static void weight_drawn(ctest_t *test, const char *settings, uint64_t computed, uint64_t spoken) {
    const char *parts = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"row\"}},"
                                             "{\"id\":\"row\",\"component\":\"Text\",", settings, "}");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed("{\"nights\":{\"rows\":[{\"title\":\"Fog\"},{\"title\":\"Frost\"}]}}");
    CHECK_EQ_U64(test, screendoc_computed(screendoc_kit_read(), &feed), computed);
    CHECK_EQ_U64(test, screendoc_spoken(screendoc_kit_read(), &feed), spoken);
}

static void weight_template(ctest_t *test, const char *words, uint64_t computed) {
    const char *before = "\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"";
    weight_drawn(test, screendoc_kit_joined(before, words, "\"}}"), computed, 0);
}

static void t_only_words_the_renderer_makes_itself_are_computed(ctest_t *test) {
    weight_drawn(test, "\"text\":\"Written\"", 0, 0);
    weight_drawn(test, "\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}", 0, 0);
    weight_template(test, "On ${title}", 14);
    weight_template(test, "${title}", 0);
    weight_template(test, "${juiKnown(value: title, otherwise: 'No name')}", 0);
    weight_template(test, "${title}${title}", 16);
    weight_template(test, "${formatDate(value: /page/today, format: 'd MMM')}", 18);
    weight_drawn(test, "\"text\":\"Written\",\"@accessibility\":{\"label\":{\"@path\":\"title\"}}", 0, 8);
    weight_drawn(test, "\"text\":\"Written\",\"@accessibility\":{\"description\":\"Night\"}", 0, 10);
}

CTEST_SUITE("screendoc_weight", {"a_part_that_is_too_much_is_named", t_a_part_that_is_too_much_is_named},
            {"the_settings_of_a_document_weigh_at_most_35840", t_the_settings_of_a_document_weigh_at_most_35840},
            {"a_part_goes_at_most_16_levels_deep_itself_counted", t_a_part_goes_at_most_16_levels_deep_itself_counted},
            {"the_message_of_a_document_weighs_at_most_57344", t_the_message_of_a_document_weighs_at_most_57344},
            {"only_words_the_renderer_makes_itself_are_computed", t_only_words_the_renderer_makes_itself_are_computed})
