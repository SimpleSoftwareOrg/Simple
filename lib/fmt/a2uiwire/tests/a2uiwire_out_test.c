#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/session_server_fixture.h"

static a2ui_out_scratch_t out_scratch;
static char storage[A2UI_MAX_OUTBOUND_LINE + 64];
static char small_storage[16];
static char big_value[A2UI_MAX_OUTBOUND_LINE + 16];

static void test_server_fixture_matches_byte_for_byte(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    core_str_t version = core_str_from_cstr("1.0");
    core_str_t surface = core_str_from_cstr("skeleton");
    core_str_t catalog = core_str_from_cstr("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    core_str_t components = core_str_from_cstr(
        "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"count_text\",\"add_button\"]},"
        "{\"id\":\"count_text\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
        "\"args\":{\"value\":\"Count: ${/count}\"}}},"
        "{\"id\":\"add_button\",\"component\":\"Button\",\"child\":\"add_label\","
        "\"action\":{\"event\":{\"name\":\"add\"}}},"
        "{\"id\":\"add_label\",\"component\":\"Text\",\"text\":\"Add\"}]");
    a2ui_update_data_t initial_data = {version, surface, core_str_from_cstr(""), false,
                                       core_str_from_cstr("{\"count\":0}")};
    a2ui_update_data_t next_data = {version, surface, core_str_from_cstr("/count"), true,
                                    core_str_from_cstr("1")};
    a2ui_update_components_t comp_msg = {version, surface, components};
    CHECK_EQ_I64(test, a2ui_encode_create_surface(&out, version, surface, catalog), A2UI_OUT_OK);
    CHECK_EQ_I64(test, a2ui_encode_update_components(&out, &out_scratch, &comp_msg), A2UI_OUT_OK);
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &initial_data), A2UI_OUT_OK);
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &next_data), A2UI_OUT_OK);
    CHECK_EQ_U64(test, core_buf_len(&out), session_server_fixture_len);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out),
                 session_server_fixture, session_server_fixture_len);
}

static void test_pretty_fragment_is_compacted(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    a2ui_update_data_t pretty_obj = {
        core_str_from_cstr("1.0"),
        core_str_from_cstr("skeleton"),
        core_str_from_cstr(""),
        false,
        core_str_from_cstr("{\n  \"count\": 0\n}\n"),
    };
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &pretty_obj), A2UI_OUT_OK);
    static const char exp_obj[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"value\":{\"count\":0}}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), exp_obj, sizeof exp_obj - 1u);

    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    a2ui_update_data_t trailing_nl = {
        core_str_from_cstr("1.0"),
        core_str_from_cstr("main"),
        core_str_from_cstr("/n"),
        true,
        core_str_from_cstr(" 5 \n"),
    };
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &trailing_nl), A2UI_OUT_OK);
    static const char exp_num[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/n\",\"value\":5}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), exp_num, sizeof exp_num - 1u);
}

static void test_encode_delete_surface(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    CHECK_EQ_I64(test, a2ui_encode_delete_surface(&out, core_str_from_cstr("1.0"),
                                                  core_str_from_cstr("skeleton")),
                 A2UI_OUT_OK);
    static const char expected[] = "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"skeleton\"}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), expected, sizeof expected - 1u);
}

static void test_encode_line_cap_boundary(ctest_t *test) {
    static const char prefix[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":\"";
    static const char suffix[] = "\"}}\n";
    size_t overhead = (sizeof prefix - 1u) + (sizeof suffix - 1u);
    size_t exact_payload = A2UI_MAX_OUTBOUND_LINE - overhead;

    big_value[0] = '"';
    memset(big_value + 1u, 'a', exact_payload);
    big_value[exact_payload + 1u] = '"';
    core_buf_t out;
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    a2ui_update_data_t at_cap = {core_str_from_cstr("1.0"), core_str_from_cstr("s"),
                                 core_str_from_cstr(""), false,
                                 {big_value, exact_payload + 2u}};
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &at_cap), A2UI_OUT_OK);
    CHECK_EQ_U64(test, core_buf_len(&out), A2UI_MAX_OUTBOUND_LINE);

    memset(big_value + 1u, 'a', exact_payload + 1u);
    big_value[exact_payload + 2u] = '"';
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    a2ui_update_data_t over_cap = {core_str_from_cstr("1.0"), core_str_from_cstr("s"),
                                   core_str_from_cstr(""), false,
                                   {big_value, exact_payload + 3u}};
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &over_cap), A2UI_OUT_OVERFLOW);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
}

static void test_encode_rejects_bad_inputs_and_overflow(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    core_str_t version = core_str_from_cstr("1.0");
    core_str_t surface = core_str_from_cstr("main");

    CHECK_EQ_I64(test, a2ui_encode_create_surface(NULL, version, surface, surface), A2UI_OUT_BAD_ARG);
    CHECK_EQ_I64(test, a2ui_encode_create_surface(&out, core_str_from_cstr("2.0"), surface, surface),
                 A2UI_OUT_BAD_ARG);
    a2ui_update_components_t bad_comp = {version, surface, core_str_from_cstr("{}")};
    CHECK_EQ_I64(test, a2ui_encode_update_components(&out, &out_scratch, &bad_comp), A2UI_OUT_BAD_JSON);
    a2ui_update_data_t bad_data = {version, surface, core_str_from_cstr("/n"), true, core_str_from_cstr("{bad")};
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &bad_data), A2UI_OUT_BAD_JSON);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);

    a2ui_update_data_t trailing = {version, surface, core_str_from_cstr("/n"), true, core_str_from_cstr("1 2")};
    CHECK_EQ_I64(test, a2ui_encode_update_data_model(&out, &out_scratch, &trailing), A2UI_OUT_BAD_JSON);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);

    static const unsigned char bad_utf8[] = {0xFF};
    core_str_t bad_str = {(const char *)bad_utf8, 1u};
    CHECK_EQ_I64(test, a2ui_encode_delete_surface(&out, version, bad_str), A2UI_OUT_BAD_UTF8);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);

    core_buf_t tiny;
    CHECK(test, core_buf_init(&tiny, small_storage, sizeof small_storage));
    CHECK_EQ_I64(test, a2ui_encode_delete_surface(&tiny, version, surface), A2UI_OUT_OVERFLOW);
    CHECK_EQ_U64(test, core_buf_len(&tiny), 0u);
}

CTEST_SUITE("a2uiwire_out",
            {"server_fixture_matches_byte_for_byte", test_server_fixture_matches_byte_for_byte},
            {"pretty_fragment_is_compacted", test_pretty_fragment_is_compacted},
            {"encode_delete_surface", test_encode_delete_surface},
            {"encode_line_cap_boundary", test_encode_line_cap_boundary},
            {"encode_rejects_bad_inputs_and_overflow", test_encode_rejects_bad_inputs_and_overflow})
