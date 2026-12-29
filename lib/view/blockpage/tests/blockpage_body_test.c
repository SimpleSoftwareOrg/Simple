#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char body_parts[] =
    "[{\"id\":\"c_body\",\"component\":\"Column\",\"children\":[\"c_ask\",\"c_rows\"]},{\"id\":\"c_ask\",\"component\":\"Text\",\"text\":\"Really?\"},"
    "{\"id\":\"c_rows\",\"component\":\"Column\",\"children\":{\"path\":\"/asked/rows\",\"componentId\":\"c_row\"}},"
    "{\"id\":\"c_row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}}";
static const char body_data[] = "{\"asked\":{\"rows\":[{\"text\":\"One\"}]},\"form\":{\"name\":\"\"}}";

static const char body_two_filled[] =
    ",{\"id\":\"c_x\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"c_ask\"}"
    ",{\"id\":\"c_y\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"c_ask\"}";

static const char *body_with(const char *more) {
    return screendoc_kit_joined(body_parts, more, "]");
}

static blockpage_kit *body_page(void) {
    blockpage_kit *kit = blockpage_kit_begin(0);
    for (uint32_t index = 0; index < 3; index++) {
        kit->entries[index] = (blockpage_entry){.address = core_str_from_cstr("/nights"), .title = core_str_from_cstr("Nights")};
    }
    kit->page.entry_count = 3;
    return kit;
}

static void t_a_finished_body_stands_without_a_menu(ctest_t *test) {
    blockpage_kit *kit = body_page();
    CHECK(test, blockpage_kit_finish(kit, body_with(""), body_data, false));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes c_body _quiet _who _answers");
    CHECK(test, blockpage_kit_part(kit, "_menu") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "asked/rows/0/text"), "One");
    CHECK(test, json_type(blockpage_kit_at(kit, "form")) == JSON_OBJECT);
    kit = body_page();
    CHECK(test, blockpage_kit_finish(kit, body_with(",{\"id\":\"c_foot\",\"component\":\"Row\",\"children\":[]}"), "{}", true));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll c_foot");
}

static void t_a_finished_body_is_refreshed_without_its_form(ctest_t *test) {
    blockpage_kit *kit = body_page();
    CHECK(test, blockpage_kit_finish(kit, body_with(""), body_data, false));
    kit->page.stamp = core_str_from_cstr(blockpage_kit_stamp());
    kit->page.surfaces[0] = core_str_from_cstr("p1");
    kit->page.surface_count = 1;
    kit->page.same = 1;
    CHECK(test, blockpage_kit_finish(kit, body_with(""), body_data, false) && blockpage_kit_build()->how == SCREENFRAME_STAY);
    CHECK(test, blockpage_kit_shows(kit, "\"path\":\"/asked\"") && !blockpage_kit_shows(kit, "form"));
}

static void t_a_body_with_names_of_the_frame_is_refused(ctest_t *test) {
    static const char *const wrong[] = {
        ",{\"id\":\"root\",\"component\":\"Column\",\"children\":[]}",
        ",{\"id\":\"other\",\"component\":\"Column\",\"children\":[]}",
        ",{\"id\":\"c_ask\",\"component\":\"Column\",\"children\":[]}",
        ",{\"id\":\"c_x\",\"component\":\"Column\",\"children\":[\"_head\"]}",
        ",{\"id\":\"c_x\",\"component\":\"Card\",\"child\":\"c_none\"}",
        ",{\"id\":\"c_x\",\"component\":\"Column\",\"children\":{\"path\":\"/asked/rows\",\"componentId\":\"_state\"}}",
        ",{\"id\":\"c_x\",\"component\":\"Column\",\"children\":\"c_ask\"}",
        ",{\"id\":\"c_x\",\"component\":\"Text\",\"text\":{\"@path\":\"/form/name\"}}",
        ",{\"id\":\"c_foot\",\"component\":\"Row\",\"children\":[]}",
        body_two_filled,
        ",",
    };
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        CHECK(test, !blockpage_kit_finish(body_page(), body_with(wrong[index]), "{}", false));
    }
    CHECK(test, !blockpage_kit_finish(body_page(), "[{\"id\":\"c_ask\",\"component\":\"Column\",\"children\":[]}]", "{}", false));
    CHECK(test, !blockpage_kit_finish(body_page(), body_with(""), "{}", true));
    CHECK(test, blockpage_kit_finish(body_page(), body_with(""), "{}", false));
}

static void t_a_body_writes_only_under_its_own_names(ctest_t *test) {
    static const char *const wrong[] = {"{\"_\":{}}", "{\"nav\":{}}", "{\"answers\":[]}", "{\"A\":1}", "{\"a/b\":1}", "[]", "", "{\"a\":1"};
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        CHECK(test, !blockpage_kit_finish(body_page(), body_with(""), wrong[index], false));
    }
    CHECK(test, blockpage_kit_finish(body_page(), body_with(""), "{\"a\":1,\"b\":2,\"c\":3,\"d\":4,\"e\":5,\"f\":6,\"g\":7,\"h\":8}", false));
    CHECK(test, !blockpage_kit_finish(body_page(), body_with(""), "{\"a\":1,\"b\":2,\"c\":3,\"d\":4,\"e\":5,\"f\":6,\"g\":7,\"h\":8,\"i\":9}", false));
}

static const char *body_ask(uint32_t bytes) {
    static char words[60000];
    core_buf_t out;
    (void)core_buf_init(&out, words, sizeof words);
    core_buf_put_str(&out, core_str_from_cstr("{\"asked\":{\"rows\":[{\"text\":\""));
    for (uint32_t index = 0; index < bytes; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, core_str_from_cstr("\"}]}}"));
    return core_buf_cstr(&out);
}

static void body_sentence(ctest_t *test, blockpage_kit *kit, const char *words) {
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _quiet _answers");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), words);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll _menu");
    CHECK(test, !blockpage_kit_shows(kit, "c_") && !blockpage_kit_shows(kit, "asked"));
}

static void t_a_body_with_a_text_too_long_leaves_the_page(ctest_t *test) {
    CHECK(test, blockpage_kit_finish(body_page(), body_with(""), body_ask(8192), false));
    blockpage_kit *kit = body_page();
    CHECK(test, !blockpage_kit_finish(kit, body_with(""), body_ask(8193), false));
    CHECK(test, blockpage_kit_close(kit) && kit->end.verdict == BLOCKPAGE_FITS);
    body_sentence(test, kit, "This is too long to be shown here now.");
}

static void t_a_body_too_heavy_leaves_the_page(ctest_t *test) {
    static char data[40000];
    core_buf_t out;
    (void)core_buf_init(&out, data, sizeof data);
    core_buf_put_str(&out, core_str_from_cstr("{\"asked\":{\"rows\":["));
    for (uint32_t index = 0; index < 1001; index++) core_buf_put_str(&out, core_str_from_cstr(index == 0 ? "1" : ",1"));
    core_buf_put_str(&out, core_str_from_cstr("]}}"));
    blockpage_kit *kit = body_page();
    CHECK(test, blockpage_kit_finish(kit, body_with(",{\"id\":\"c_foot\",\"component\":\"Row\",\"children\":[]}"), core_buf_cstr(&out), true));
    body_sentence(test, kit, "This is too long to be shown here now.");
}

typedef enum { BODY_NO_PAGE = 0, BODY_STANDS, BODY_LEFT_OUT } body_end;

static body_end body_ended(const char *parts, const char *data) {
    if (!blockpage_kit_finish(body_page(), parts, data, false)) return BODY_NO_PAGE;
    return blockpage_kit_build()->has_body ? BODY_STANDS : BODY_LEFT_OUT;
}

static body_end body_of_values(uint32_t count) {
    static char data[8192];
    core_buf_t out;
    (void)core_buf_init(&out, data, sizeof data);
    core_buf_put_str(&out, core_str_from_cstr("{\"asked\":{\"rows\":[1"));
    for (uint32_t index = 1; index < count; index++) core_buf_put_str(&out, core_str_from_cstr(",1"));
    core_buf_put_str(&out, core_str_from_cstr("]}}"));
    return body_ended(body_with(""), core_buf_cstr(&out));
}

static body_end body_of_parts(uint32_t count) {
    static char parts[32768];
    core_buf_t out;
    (void)core_buf_init(&out, parts, sizeof parts);
    core_buf_put_str(&out, core_str_from_cstr("[{\"id\":\"c_body\",\"component\":\"Column\",\"children\":[]}"));
    for (uint32_t index = 1; index < count; index++) {
        core_buf_put_str(&out, core_str_from_cstr(",{\"id\":\"c_"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr("\",\"component\":\"Divider\"}"));
    }
    core_buf_put_char(&out, ']');
    return body_ended(core_buf_cstr(&out), "{}");
}

static void t_a_page_has_a_thousand_values_and_not_one_more(ctest_t *test) {
    CHECK(test, body_of_values(1) == BODY_STANDS);
    uint32_t most = 1001 - (uint32_t)blockpage_kit_build()->room.values;
    CHECK(test, body_of_values(most) == BODY_STANDS);
    CHECK_EQ_U64(test, blockpage_kit_build()->room.values, 1000);
    CHECK(test, body_of_values(most + 1) == BODY_LEFT_OUT);
}

static void t_a_page_draws_380_parts_and_not_one_more(ctest_t *test) {
    CHECK(test, body_of_parts(1) == BODY_STANDS);
    uint32_t most = 381 - (uint32_t)blockpage_kit_build()->room.components;
    CHECK(test, body_of_parts(most) == BODY_STANDS);
    CHECK_EQ_U64(test, blockpage_kit_build()->room.components, 380);
    CHECK(test, body_of_parts(most + 1) == BODY_LEFT_OUT);
}

static void t_a_body_that_is_not_sound_leaves_the_page(ctest_t *test) {
    blockpage_kit *kit = body_page();
    CHECK(test, !blockpage_kit_finish(kit, "no parts", "{}", false));
    CHECK(test, blockpage_kit_close(kit) && kit->end.verdict == BLOCKPAGE_FITS);
    body_sentence(test, kit, "This could not be shown just now. Load the page again.");
}

static void t_a_page_has_blocks_or_a_body_never_both(ctest_t *test) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[BLOCKPAGE_SCRATCH_BYTES];
    core_arena_t scratch;
    blockpage_body body = {.parts = core_str_from_cstr(body_with("")), .data = core_str_from_cstr("{}")};
    (void)core_arena_init(&scratch, bytes, sizeof bytes);
    blockpage_kit *kit = blockpage_kit_begin(1);
    CHECK(test, blockpage_open(blockpage_kit_build(), &kit->page) && !blockpage_finished(blockpage_kit_build(), &body, &scratch));
    kit->page.block_count = 0;
    CHECK(test, blockpage_open(blockpage_kit_build(), &kit->page) && blockpage_finished(blockpage_kit_build(), &body, &scratch));
    CHECK(test, !blockpage_finished(blockpage_kit_build(), &body, &scratch) && !blockpage_kit_put(kit, 0));
}

CTEST_SUITE("blockpage_body", {"a_finished_body_stands_without_a_menu", t_a_finished_body_stands_without_a_menu},
            {"a_finished_body_is_refreshed_without_its_form", t_a_finished_body_is_refreshed_without_its_form},
            {"a_body_with_names_of_the_frame_is_refused", t_a_body_with_names_of_the_frame_is_refused},
            {"a_body_writes_only_under_its_own_names", t_a_body_writes_only_under_its_own_names},
            {"a_body_with_a_text_too_long_leaves_the_page", t_a_body_with_a_text_too_long_leaves_the_page},
            {"a_body_too_heavy_leaves_the_page", t_a_body_too_heavy_leaves_the_page},
            {"a_page_has_a_thousand_values_and_not_one_more", t_a_page_has_a_thousand_values_and_not_one_more},
            {"a_page_draws_380_parts_and_not_one_more", t_a_page_draws_380_parts_and_not_one_more},
            {"a_body_that_is_not_sound_leaves_the_page", t_a_body_that_is_not_sound_leaves_the_page},
            {"a_page_has_blocks_or_a_body_never_both", t_a_page_has_blocks_or_a_body_never_both})
