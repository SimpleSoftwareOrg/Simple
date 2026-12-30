#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

enum { PARTS_BUF = 65536, DATA_BUF = 262144, PAD_BUF = 1048580 };

static char limit_parts[PARTS_BUF];
static char limit_other[PARTS_BUF];
static char limit_data[DATA_BUF];
static char limit_pad[PAD_BUF];

static void build_text_parts(char *storage, size_t cap, uint32_t count, const char *words) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr("\"p"));
        core_buf_put_u64(&out, index);
        core_buf_put_char(&out, '"');
    }
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(&out, core_str_from_cstr(",{\"id\":\"p"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr("\",\"component\":\"Text\",\"text\":"));
        core_buf_put_str(&out, core_str_from_cstr(words));
        core_buf_put_char(&out, '}');
    }
}

static void build_nested_lists(char *storage, size_t cap, uint32_t depth) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l0\"]}"));
    for (uint32_t index = 0; index < depth; index++) {
        core_buf_put_str(&out, core_str_from_cstr(",{\"id\":\"l"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr("\",\"component\":\"List\",\"children\":{\"path\":\"/r\",\"componentId\":\""));
        if (index + 1 < depth) {
            core_buf_put_char(&out, 'l');
            core_buf_put_u64(&out, index + 1);
        } else {
            core_buf_put_str(&out, core_str_from_cstr("leaf"));
        }
        core_buf_put_str(&out, core_str_from_cstr("\"}}"));
    }
    core_buf_put_str(&out, core_str_from_cstr(",{\"id\":\"leaf\",\"component\":\"Text\",\"text\":\"x\"}"));
}

static void build_number_list(char *storage, size_t cap, uint32_t count, const char *item) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"list\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr(item));
    }
    core_buf_put_str(&out, core_str_from_cstr("]}"));
}

static void t_as_many_parts_as_fit(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_text_parts(limit_parts, sizeof limit_parts, PAGEDIFF_PARTS_MOST - 1, "\"x\"");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, "{}"), pagediff_kit_page(1, limit_parts, "{}")), "");
    CHECK(test, pagediff_kit_answer()->equal);
    build_text_parts(limit_parts, sizeof limit_parts, PAGEDIFF_PARTS_MOST, "\"x\"");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, "{}"), pagediff_kit_page(1, limit_parts, "{}")), "agreed too many 2");
}

static void t_sixty_four_are_named_and_all_are_counted(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_text_parts(limit_parts, sizeof limit_parts, 70, "\"x\"");
    build_text_parts(limit_other, sizeof limit_other, 70, "\"y\"");
    (void)pagediff_kit_said(pagediff_kit_page(0, limit_parts, "{}"), pagediff_kit_page(1, limit_other, "{}"));
    CHECK_EQ_U64(test, pagediff_kit_answer()->named, PAGEDIFF_NAMED_MOST);
    CHECK_EQ_U64(test, pagediff_kit_answer()->counted, 70);
    CHECK_EQ_U64(test, pagediff_kit_answer()->counts[PAGEDIFF_WORDS], 70);
}

static void t_a_page_as_long_as_allowed(ctest_t *test) {
    core_str_t base = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t fit = {limit_pad, PAGEDIFF_PAGE_BYTES};
    core_str_t over = {limit_pad, PAGEDIFF_PAGE_BYTES + 1};
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    memset(limit_pad, ' ', PAGEDIFF_PAGE_BYTES + 1);
    memcpy(limit_pad, base.ptr, base.len);
    CHECK_EQ_STR(test, pagediff_kit_said(fit, fit), "");
    CHECK(test, pagediff_kit_answer()->equal);
    CHECK_EQ_STR(test, pagediff_kit_said(over, over), "agreed too long");
}

static void build_members(char *storage, size_t cap, uint32_t count) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_char(&out, '{');
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr("\"k"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr("\":1"));
    }
    core_buf_put_char(&out, '}');
}

static void build_depth(char *storage, size_t cap, uint32_t depth) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    for (uint32_t index = 0; index < depth; index++) core_buf_put_char(&out, '[');
    for (uint32_t index = 0; index < depth; index++) core_buf_put_char(&out, ']');
}

static void t_depth_and_members_have_a_border(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_members(limit_data, sizeof limit_data, PAGEDIFF_MEMBERS_MOST);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, pagediff_kit_parts, limit_data),
                                         pagediff_kit_page(1, pagediff_kit_parts, limit_data)), "");
    build_members(limit_data, sizeof limit_data, PAGEDIFF_MEMBERS_MOST + 1);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, pagediff_kit_parts, limit_data),
                                         pagediff_kit_page(1, pagediff_kit_parts, limit_data)), "agreed too many 3");
    build_depth(limit_data, sizeof limit_data, PAGEDIFF_DEPTH_MOST - 2);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, pagediff_kit_parts, limit_data),
                                         pagediff_kit_page(1, pagediff_kit_parts, limit_data)), "");
    build_depth(limit_data, sizeof limit_data, PAGEDIFF_DEPTH_MOST - 1);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, pagediff_kit_parts, limit_data),
                                         pagediff_kit_page(1, pagediff_kit_parts, limit_data)), "agreed not json 3");
}

static void t_five_lists_in_each_other_are_too_many(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_nested_lists(limit_parts, sizeof limit_parts, PAGEDIFF_LISTS_MOST);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, "{\"r\":[]}"),
                                         pagediff_kit_page(1, limit_parts, "{\"r\":[]}")), "");
    CHECK(test, pagediff_kit_answer()->equal);
    build_nested_lists(limit_parts, sizeof limit_parts, PAGEDIFF_LISTS_MOST + 1);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, "{\"r\":[]}"),
                                         pagediff_kit_page(1, limit_parts, "{\"r\":[]}")), "agreed too many");
}

static void build_big_data(char *storage, size_t cap) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"r\":["));
    for (uint32_t index = 0; index < 200; index++) {
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_char(&out, '1');
    }
    core_buf_put_str(&out, core_str_from_cstr("],\"big\":\""));
    for (uint32_t index = 0; index < 1000; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, core_str_from_cstr("\"}"));
}

static void t_too_much_work_ends(ctest_t *test) {
    static const char two_lists[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l0\"]},"
        "{\"id\":\"l0\",\"component\":\"List\",\"children\":{\"path\":\"/r\",\"componentId\":\"l1\"}},"
        "{\"id\":\"l1\",\"component\":\"List\",\"children\":{\"path\":\"/r\",\"componentId\":\"leaf\"}},"
        "{\"id\":\"leaf\",\"component\":\"Text\",\"text\":{\"@path\":\"/big\"}}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_number_list(limit_data, sizeof limit_data, 30000, "10000");
    build_text_parts(limit_parts, sizeof limit_parts, 150, "{\"@path\":\"/list\"}");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, limit_data),
                                         pagediff_kit_page(1, limit_parts, limit_data)), "agreed too many");
    CHECK(test, !pagediff_kit_answer()->equal);
    build_nested_lists(limit_parts, sizeof limit_parts, 3);
    build_number_list(limit_data, sizeof limit_data, 200, "1");
    core_str_t data_two = {limit_data + 8, strlen(limit_data + 8)};
    core_buf_t wrap;
    (void)core_buf_init(&wrap, limit_other, sizeof limit_other);
    core_buf_put_str(&wrap, core_str_from_cstr("{\"r\":"));
    core_buf_put_str(&wrap, data_two);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, limit_parts, core_buf_cstr(&wrap)),
                                         pagediff_kit_page(1, limit_parts, core_buf_cstr(&wrap))), "agreed too many");
    build_big_data(limit_data, sizeof limit_data);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, two_lists, limit_data),
                                         pagediff_kit_page(1, two_lists, limit_data)), "agreed too many");
}

static void build_tabs_pair(char *storage, size_t cap, bool wrapped) {
    core_buf_t out;
    const char *open = wrapped ? "{\"@call\":\"formatString\",\"args\":{\"value\":\"" : "\"";
    const char *close = wrapped ? "\"}}" : "\"";
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"));
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":[{\"title\":"));
    core_buf_put_str(&out, core_str_from_cstr(open));
    for (uint32_t index = 0; index < 40000; index++) core_buf_put_char(&out, 'x');
    core_buf_put_str(&out, core_str_from_cstr(close));
    core_buf_put_str(&out, core_str_from_cstr(",\"child\":\"aaa\"},{\"title\":"));
    core_buf_put_str(&out, core_str_from_cstr(open));
    for (uint32_t index = 0; index < 40000; index++) core_buf_put_char(&out, 'y');
    core_buf_put_str(&out, core_str_from_cstr(close));
    core_buf_put_str(&out, core_str_from_cstr(",\"child\":\"bbb\"}]},{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"}"));
}

static void t_two_forty_k_format_strings_fit(ctest_t *test) {
    core_str_t fmt_page;
    core_str_t plain_page;
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_tabs_pair(limit_pad, sizeof limit_pad, true);
    fmt_page = pagediff_kit_page(0, limit_pad, "{}");
    build_tabs_pair(limit_pad, sizeof limit_pad, false);
    plain_page = pagediff_kit_page(1, limit_pad, "{}");
    CHECK_EQ_STR(test, pagediff_kit_said(fmt_page, plain_page), "");
}

static void build_long_path_page(char *storage, size_t cap, const char *tail) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, cap);
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n"));
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":["));
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Divider\"}]}}\n"));
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/"));
    for (uint32_t index = 0; index < 600000; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, core_str_from_cstr(tail));
    core_buf_put_str(&out, core_str_from_cstr("\",\"value\":1}}\n"));
}

static void t_long_update_path_fits_in_pool(ctest_t *test) {
    core_str_t page;
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    build_long_path_page(limit_pad, sizeof limit_pad, "");
    page = core_str_from_cstr(limit_pad);
    CHECK_EQ_STR(test, pagediff_kit_said(page, page), "");
    CHECK(test, pagediff_kit_answer()->equal);
    build_long_path_page(limit_pad, sizeof limit_pad, "/b");
    page = core_str_from_cstr(limit_pad);
    CHECK_EQ_STR(test, pagediff_kit_said(page, page), "");
    CHECK(test, pagediff_kit_answer()->equal);
}

CTEST_SUITE("pagediff_limits",
            {"as_many_parts_as_fit", t_as_many_parts_as_fit},
            {"sixty_four_are_named_and_all_are_counted", t_sixty_four_are_named_and_all_are_counted},
            {"a_page_as_long_as_allowed", t_a_page_as_long_as_allowed},
            {"depth_and_members_have_a_border", t_depth_and_members_have_a_border},
            {"five_lists_in_each_other_are_too_many", t_five_lists_in_each_other_are_too_many},
            {"too_much_work_ends", t_too_much_work_ends},
            {"two_forty_k_format_strings_fit", t_two_forty_k_format_strings_fit},
            {"long_update_path_fits_in_pool", t_long_update_path_fits_in_pool})
