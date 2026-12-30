#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/channels_json.h"
#include "lib/view/screendoc/mynights_json.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screendoc/today_json.h"
#include "lib/view/screendoc/week_json.h"

enum { VERBATIM_TEXT_BYTES = 16384, VERBATIM_ARENA_BYTES = 65536 };

static const char verbatim_flag[] = "\"juiVerbatim\":true,";
static const char verbatim_words[] =
    "needs \"juiVerbatim\":true, written so in the screen, because it shows words from the data. They must stand there sign for sign.\n";

static const char *verbatim_place(const char *document, uint32_t number) {
    const char *place = strstr(document, verbatim_flag);
    for (uint32_t index = 0; index < number && place != NULL; index++) place = strstr(place + 1, verbatim_flag);
    return place;
}

static const char *verbatim_with(const char *document, const char *place, const char *fresh) {
    static char bytes[VERBATIM_TEXT_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, bytes, sizeof bytes);
    core_buf_put(&text, document, (size_t)(place - document));
    core_buf_put_str(&text, core_str_from_cstr(fresh));
    core_buf_put_str(&text, core_str_from_cstr(place + strlen(verbatim_flag)));
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

static uint32_t verbatim_each(ctest_t *test, const char *document, const char *screen, const char *fresh) {
    uint32_t number = 0;
    CHECK_EQ_STR(test, screendoc_kit_reasons(document, screen), "");
    for (const char *place = verbatim_place(document, 0); place != NULL; place = verbatim_place(document, number)) {
        CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(verbatim_with(document, place, fresh), screen), verbatim_words));
        number++;
    }
    return number;
}

static void t_each_text_from_the_data_needs_the_flag(ctest_t *test) {
    CHECK_EQ_U64(test, verbatim_each(test, (const char *)today_json, "today", ""), 18);
    CHECK_EQ_U64(test, verbatim_each(test, (const char *)week_json, "week", ""), 7);
    CHECK_EQ_U64(test, verbatim_each(test, (const char *)channels_json, "channels", ""), 6);
    CHECK_EQ_U64(test, verbatim_each(test, (const char *)mynights_json, "mynights", ""), 5);
}

static void t_no_document_switches_the_flag_off(ctest_t *test) {
    static const char *const off[] = {"\"juiVerbatim\":false,", "\"juiVerbatim\":null,", "\"juiVerbatim\":\"true\",", "\"juiVerbatim\":1,",
                                      "\"juiVerbatim\":{\"@path\":\"title\"},", "\"juiVerbatim\":{\"@call\":\"formatString\"},", "\"juiverbatim\":true,"};
    for (size_t index = 0; index < sizeof off / sizeof *off; index++) {
        CHECK_EQ_U64(test, verbatim_each(test, (const char *)week_json, "week", off[index]), 7);
    }
}

static const char *verbatim_small(const char *part) {
    return screendoc_kit_reasons(screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\"}", part), "today");
}

static void t_written_words_may_go_without_it(ctest_t *test) {
    CHECK_EQ_STR(test, verbatim_small("{\"id\":\"root\",\"component\":\"Text\",\"text\":\"# Today\"}"), "");
    CHECK_EQ_STR(test, verbatim_small("{\"id\":\"root\",\"component\":\"Text\",\"text\":\"# Today\",\"juiVerbatim\":true}"), "");
    CHECK(test, screendoc_kit_holds(verbatim_small("{\"id\":\"root\",\"component\":\"Text\",\"text\":\"# Today\",\"juiVerbatim\":false}"), verbatim_words));
}

static void t_only_a_text_takes_the_flag(ctest_t *test) {
    const char *said = verbatim_small("{\"id\":\"root\",\"component\":\"Divider\",\"juiVerbatim\":true}");
    CHECK(test, screendoc_kit_holds(said, "part root, juiVerbatim: is not known here."));
}

static bool verbatim_stands(const char *part) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[VERBATIM_ARENA_BYTES];
    core_arena_t arena;
    const json_value_t *value = NULL;
    if (!core_arena_init(&arena, bytes, sizeof bytes) ||
        json_parse(&arena, core_str_from_cstr(part), NULL, (json_output_t){&value, NULL}) != JSON_OK) return false;
    return screendoc_text_stands(value);
}

static void t_the_same_question_for_a_part_of_any_page(ctest_t *test) {
    CHECK(test, verbatim_stands("{\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"/text\"}}"));
    CHECK(test, verbatim_stands("{\"component\":\"Text\",\"text\":\"Yes\"}"));
    CHECK(test, verbatim_stands("{\"component\":\"Icon\",\"name\":\"home\"}"));
    CHECK(test, verbatim_stands("{\"component\":\"Other\",\"text\":{\"@path\":\"/text\"}}"));
    CHECK(test, !verbatim_stands("{\"component\":\"Text\",\"text\":{\"@path\":\"/text\"}}"));
    CHECK(test, !verbatim_stands("{\"component\":\"Text\",\"juiVerbatim\":false,\"text\":\"Yes\"}"));
}

CTEST_SUITE("screendoc_verbatim", {"each_text_from_the_data_needs_the_flag", t_each_text_from_the_data_needs_the_flag},
            {"no_document_switches_the_flag_off", t_no_document_switches_the_flag_off},
            {"written_words_may_go_without_it", t_written_words_may_go_without_it},
            {"only_a_text_takes_the_flag", t_only_a_text_takes_the_flag},
            {"the_same_question_for_a_part_of_any_page", t_the_same_question_for_a_part_of_any_page})
