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
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_middle");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes c_body _who _answers");
    CHECK(test, blockpage_kit_part(kit, "_menu") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "asked/rows/0/text"), "One");
    CHECK(test, json_type(blockpage_kit_at(kit, "form")) == JSON_OBJECT);
    kit = body_page();
    CHECK(test, blockpage_kit_finish(kit, body_with(",{\"id\":\"c_foot\",\"component\":\"Row\",\"children\":[]}"), "{}", true));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_middle c_foot");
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

static void t_a_page_has_blocks_or_a_body_never_both(ctest_t *test) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[BLOCKPAGE_SCRATCH_BYTES];
    core_arena_t scratch;
    blockpage_body body = {.parts = core_str_from_cstr(body_with("")), .data = core_str_from_cstr("{}")};
    core_arena_init(&scratch, bytes, sizeof bytes);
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
            {"a_page_has_blocks_or_a_body_never_both", t_a_page_has_blocks_or_a_body_never_both})
