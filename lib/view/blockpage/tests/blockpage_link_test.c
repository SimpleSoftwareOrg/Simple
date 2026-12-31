#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { LINK_BYTES = 256, LINK_DOCUMENT = 8192 };

static const char link_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"keys\",\"card\",\"list\"]},"
    "{\"id\":\"keys\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"keys_t\","
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:keys\"}}}},"
    "{\"id\":\"keys_t\",\"component\":\"Text\",\"text\":\"Open the keys\"},"
    "{\"id\":\"card\",\"component\":\"Card\",\"child\":\"staff\"},"
    "{\"id\":\"staff\",\"component\":\"Button\",\"child\":\"staff_r\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:staff\"}}}},"
    "{\"id\":\"staff_r\",\"component\":\"Row\",\"children\":[\"staff_t\"]},"
    "{\"id\":\"staff_t\",\"component\":\"Text\",\"text\":\"Open the door list\"},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
    "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}";
static blockpage_link link_table[2];

static blockpage_kit *link_page(const char *keys, const char *staff) {
    static char document[LINK_DOCUMENT];
    const char *made = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", link_parts);
    blockpage_kit *kit = blockpage_kit_begin(1);
    if (strlen(made) < sizeof document) memcpy(document, made, strlen(made) + 1);
    kit->documents[0] = document;
    link_table[0] = (blockpage_link){.name = core_str_from_cstr("keys"), .address = core_str_from_cstr(keys)};
    link_table[1] = (blockpage_link){.name = core_str_from_cstr("staff"), .address = core_str_from_cstr(staff)};
    kit->page.links = link_table;
    kit->page.link_count = 2;
    return kit;
}

static void t_a_button_opens_the_address_the_page_has(ctest_t *test) {
    blockpage_kit *kit = link_page("https://keys.example.org/", "https://staff.example.org/door?day=1");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__keys b1__card b1__list");
    CHECK(test, blockpage_kit_shows(kit, "{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"https://keys.example.org/\"}}}"));
    CHECK(test, blockpage_kit_shows(kit, "{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"https://staff.example.org/door?day=1\"}}}"));
    CHECK(test, blockpage_kit_shows(kit, "Open the keys") && !blockpage_kit_shows(kit, "link:"));
}

static void t_a_name_without_an_address_draws_no_button(ctest_t *test) {
    blockpage_kit *kit = link_page("https://keys.example.org/", "https://staff.example.org/");
    kit->page.link_count = 0;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__card b1__list");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__staff"), "");
    CHECK(test, blockpage_kit_part(kit, "b1__staff_t") == NULL && blockpage_kit_part(kit, "b1__staff_r") == NULL);
    CHECK(test, blockpage_kit_part(kit, "b1__keys_t") == NULL && !blockpage_kit_shows(kit, "openUrl"));
    CHECK(test, !blockpage_kit_shows(kit, "Open the") && blockpage_kit_shows(kit, "Night 1"));
    kit->page.link_count = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__keys b1__card b1__list");
    CHECK(test, !blockpage_kit_shows(kit, "Open the door list"));
}

static void t_an_address_that_is_no_safe_one_counts_as_none(ctest_t *test) {
    static const char *const addresses[] = {"http://keys.example.org/", "https://name@keys.example.org/", "javascript:alert(1)", "/keys", "", "https://"};
    for (size_t index = 0; index < sizeof addresses / sizeof *addresses; index++) {
        blockpage_kit *kit = link_page(addresses[index], "https://staff.example.org/");
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__card b1__list");
    }
}

static void t_an_address_has_200_bytes_at_most(ctest_t *test) {
    char address[LINK_BYTES] = "https://keys.example.org/";
    size_t begun = strlen(address);
    memset(address + begun, 'a', 200 - begun);
    blockpage_kit *kit = link_page(address, "https://staff.example.org/");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__keys b1__card b1__list");
    address[200] = 'a';
    kit = link_page(address, "https://staff.example.org/");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__root"), "b1__card b1__list");
}

static blockpage_kit *link_two_lists(const char *last_tone) {
    static const char list[] = "{'id':'^','component':'Column','children':{'path':'/nights/rows','componentId':'<'}}";
    static const char row[] = "{'id':'^','component':'Column','children':['^_a','^_b','^_c','^_d','^_e','^_f']},"
                              "{'id':'^_a','component':'Text','juiVerbatim':true,'juiTone':'quiet','text':{'@path':'title'}},"
                              "{'id':'^_b','component':'Text','juiVerbatim':true,'juiTone':'quiet','text':{'@path':'title'}},"
                              "{'id':'^_c','component':'Text','juiVerbatim':true,'juiTone':'quiet','text':{'@path':'title'}},"
                              "{'id':'^_e','component':'Text','juiVerbatim':true,'juiTone':'quiet','text':{'@path':'title'}},"
                              "{'id':'^_f','component':'Text','juiVerbatim':true,'juiTone':'quiet','text':{'@path':'title'}},"
                              "{'id':'^_d','component':'Text','juiVerbatim':true,'juiTone':'<','text':{'@path':'title'}}";
    const screendoc_kit_shape parts[] = {
        {"{'id':'^','component':'Column','children':['list','again']}", "root", "", ""},
        {list, "list", "night", ""},
        {list, "again", "other", ""},
        {row, "night", "quiet", ""},
        {row, "other", last_tone, ""},
    };
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", screendoc_kit_shaped(parts, sizeof parts / sizeof parts[0]));
    kit->count = 40;
    return kit;
}

static void t_two_lists_with_the_same_form_of_rows_write_it_once(ctest_t *test) {
    static const char *const last[] = {"quiet", "error"};
    uint64_t parts[2] = {0};
    uint64_t kept[2] = {0};
    size_t rows[2] = {0};
    for (size_t index = 0; index < 2; index++) {
        blockpage_kit *kit = link_two_lists(last[index]);
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, blockpage_kit_part(kit, "b1__night") != NULL && blockpage_kit_part(kit, "b1__again") != NULL);
        CHECK(test, (blockpage_kit_part(kit, "b1__other") != NULL) == (index == 1));
        CHECK(test, blockpage_kit_shows(kit, "\"componentId\":\"b1__other\"") == (index == 1));
        parts[index] = blockpage_kit_build()->room.components;
        kept[index] = blockpage_kit_build()->room.kept;
        rows[index] = json_len(blockpage_kit_at(kit, "b1/nights/rows"));
    }
    CHECK_EQ_U64(test, parts[1], parts[0] + 7);
    CHECK(test, kept[1] > kept[0] + 300);
    CHECK_EQ_U64(test, rows[1], rows[0]);
    CHECK(test, rows[0] > 3 && rows[0] < 40);
}

CTEST_SUITE("blockpage_link", {"a_button_opens_the_address_the_page_has", t_a_button_opens_the_address_the_page_has},
            {"a_name_without_an_address_draws_no_button", t_a_name_without_an_address_draws_no_button},
            {"an_address_that_is_no_safe_one_counts_as_none", t_an_address_that_is_no_safe_one_counts_as_none},
            {"an_address_has_200_bytes_at_most", t_an_address_has_200_bytes_at_most},
            {"two_lists_with_the_same_form_of_rows_write_it_once", t_two_lists_with_the_same_form_of_rows_write_it_once})
