#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { WEIGHT_GROUP = 24, WEIGHT_CHAINS = 10, WEIGHT_CHAIN = 14, WEIGHT_TEXT = 32768 };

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

static const char *weight_kept(uint32_t dividers, uint32_t letters) {
    enum { TEXTS = 118 };
    weight_begin();
    weight_groups(TEXTS + dividers);
    for (uint32_t leaf = 0; leaf < TEXTS; leaf++) {
        weight_put(",{\"id\":\"x", leaf, "\",\"component\":\"Text\",\"variant\":\"caption\",\"weight\":1,\"text\":\"");
        weight_say(leaf == 0 ? screendoc_kit_repeated("w", letters) : "w");
        weight_say("\"}");
    }
    for (uint32_t leaf = TEXTS; leaf < TEXTS + dividers; leaf++) weight_put(",{\"id\":\"x", leaf, "\",\"component\":\"Divider\"}");
    return weight_reasons();
}

static void t_the_settings_of_a_document_weigh_at_most_16384(ctest_t *test) {
    CHECK_EQ_STR(test, weight_kept(2, 232), "");
    CHECK_EQ_STR(test, weight_kept(1, 252), weight_says);
}

static const char *weight_sent(uint32_t bare, uint32_t light, uint32_t justified) {
    enum { COLUMNS = WEIGHT_CHAINS * WEIGHT_CHAIN };
    weight_begin();
    weight_say("{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t chain = 0; chain < WEIGHT_CHAINS; chain++) weight_put(chain == 0 ? "\"c" : ",\"c", chain * WEIGHT_CHAIN, "\"");
    weight_say("]}");
    for (uint32_t column = 0; column < COLUMNS; column++) {
        bool last = column % WEIGHT_CHAIN == WEIGHT_CHAIN - 1;
        weight_put(",{\"id\":\"c", column, "\",\"component\":\"Column\"");
        if (column >= bare) weight_say(column < bare + justified ? ",\"justify\":\"end\"" : ",\"align\":\"end\"");
        if (column >= light) weight_say(",\"weight\":1");
        weight_put(last ? ",\"children\":[\"d" : ",\"children\":[\"c", last ? column / WEIGHT_CHAIN : column + 1, "\"]}");
    }
    for (uint32_t chain = 0; chain < WEIGHT_CHAINS; chain++) weight_put(",{\"id\":\"d", chain, "\",\"component\":\"Divider\"}");
    return weight_reasons();
}

static void t_the_message_of_a_document_weighs_at_most_57344(ctest_t *test) {
    CHECK_EQ_STR(test, weight_sent(1, 1, 23), "");
    CHECK_EQ_STR(test, weight_sent(2, 0, 21), weight_says);
}

static uint64_t weight_computed(ctest_t *test, const char *settings) {
    const char *parts = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"row\"}},"
                                             "{\"id\":\"row\",\"component\":\"Text\",", settings, "}");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts), "today"), "");
    screendoc_feed feed = screendoc_kit_feed("{\"nights\":{\"rows\":[{\"title\":\"Fog\"},{\"title\":\"Frost\"}]}}");
    return screendoc_computed(screendoc_kit_read(), &feed);
}

static void t_only_words_the_renderer_makes_itself_are_computed(ctest_t *test) {
    CHECK_EQ_U64(test, weight_computed(test, "\"text\":\"Written\""), 0);
    CHECK_EQ_U64(test, weight_computed(test, "\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}"), 0);
    CHECK_EQ_U64(test, weight_computed(test, "\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"On ${title}\"}}"), 14);
    CHECK_EQ_U64(test, weight_computed(test, "\"text\":\"Written\",\"@accessibility\":{\"label\":{\"@path\":\"title\"}}"), 8);
    CHECK_EQ_U64(test, weight_computed(test, "\"text\":\"Written\",\"@accessibility\":{\"description\":\"Night\"}"), 10);
}

CTEST_SUITE("screendoc_weight",
            {"the_settings_of_a_document_weigh_at_most_16384", t_the_settings_of_a_document_weigh_at_most_16384},
            {"the_message_of_a_document_weighs_at_most_57344", t_the_message_of_a_document_weighs_at_most_57344},
            {"only_words_the_renderer_makes_itself_are_computed", t_only_words_the_renderer_makes_itself_are_computed})
