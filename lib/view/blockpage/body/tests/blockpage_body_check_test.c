#include "ctest/ctest.h"
#include "lib/view/blockpage/body/blockpage_body.h"

enum { BODY_TEST_ARENA = 262144, BODY_TEST_BUF = 65536, BODY_TEST_MEMBERS = 8, BODY_TEST_NAME = 32 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char body_test_arena[BODY_TEST_ARENA];
static char body_test_parts[BODY_TEST_BUF];
static char body_test_data[BODY_TEST_BUF];
static char body_test_many[BODY_TEST_BUF];
static screenframe_member body_test_members[BODY_TEST_MEMBERS];

static bool body_test_run(const char *parts, const char *data, bool foot, blockpage_body_out *out) {
    static core_arena_t arena;
    static core_buf_t parts_buf;
    static core_buf_t data_buf;
    static core_buf_t kept_buf;
    if (!core_arena_init(&arena, body_test_arena, sizeof body_test_arena)) return false;
    if (!core_buf_init(&parts_buf, body_test_parts, sizeof body_test_parts)) return false;
    if (!core_buf_init(&data_buf, body_test_data, sizeof body_test_data)) return false;
    if (!core_buf_init(&kept_buf, body_test_data, 0)) return false;
    *out = (blockpage_body_out){.arena = &arena, .parts = &parts_buf, .data = &data_buf, .kept_data = &kept_buf,
                                .data_bytes = body_test_data, .members = body_test_members,
                                .members_max = BODY_TEST_MEMBERS, .name_max = BODY_TEST_NAME};
    blockpage_body_in body = {.parts = core_str_from_cstr(parts), .data = core_str_from_cstr(data), .foot = foot};
    return blockpage_body_check(&body, out);
}

static void t_valid_body_and_foot(ctest_t *test) {
    blockpage_body_out out;
    const char parts[] =
        "[{\"id\":\"c_body\",\"component\":\"Column\",\"children\":[\"c_btn\"]},{\"id\":\"c_btn\",\"component\":\"Button\",\"variant\":\"primary\"}]";
    CHECK(test, body_test_run(parts, "{\"c_one\":{\"a\":1}}", false, &out));
    CHECK_EQ_U64(test, out.member_count, 1);
    CHECK_EQ_MEM(test, out.members[0].name.ptr, out.members[0].name.len, "c_one", 5);
    CHECK_EQ_MEM(test, out.members[0].value.ptr, out.members[0].value.len, "{\"a\":1}", 7);
    const char with_foot[] = "[{\"id\":\"c_body\",\"component\":\"Column\"},{\"id\":\"c_foot\",\"component\":\"Column\"}]";
    CHECK(test, body_test_run(with_foot, "{}", true, &out));
    CHECK_EQ_U64(test, out.member_count, 0);
    CHECK(test, !body_test_run(with_foot, "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\",\"component\":\"Column\"}]", "{}", true, &out));
}

static void t_bad_names_links_and_buttons(ctest_t *test) {
    blockpage_body_out out;
    CHECK(test, !body_test_run("[]", "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\"},{\"id\":\"c_body\"}]", "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"body\"}]", "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\",\"child\":\"other\"}]", "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\",\"child\":\"c_missing\"}]", "{}", false, &out));
    const char two_primary[] = "[{\"id\":\"c_body\",\"variant\":\"primary\"},{\"id\":\"c_two\",\"variant\":\"primary\"}]";
    CHECK(test, !body_test_run(two_primary, "{}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\"}]", "{\"nav\":1}", false, &out));
    CHECK(test, !body_test_run("[{\"id\":\"c_body\"}]", "{\"answers\":[]}", false, &out));
}

static void body_test_fill_parts(core_buf_t *buf, uint32_t count) {
    core_buf_put_str(buf, core_str_from_cstr("[{\"id\":\"c_body\"}"));
    for (uint32_t index = 1; index < count; index++) {
        core_buf_put_str(buf, core_str_from_cstr(",{\"id\":\"c_p"));
        core_buf_put_u64(buf, index);
        core_buf_put_str(buf, core_str_from_cstr("\"}"));
    }
    core_buf_put_char(buf, ']');
}

static void t_parts_limit_480_and_481(ctest_t *test) {
    core_buf_t buf;
    blockpage_body_out out;
    CHECK(test, core_buf_init(&buf, body_test_many, sizeof body_test_many));
    body_test_fill_parts(&buf, 480);
    core_buf_put_char(&buf, '\0');
    CHECK(test, body_test_run(body_test_many, "{}", false, &out));
    CHECK(test, core_buf_init(&buf, body_test_many, sizeof body_test_many));
    body_test_fill_parts(&buf, 481);
    core_buf_put_char(&buf, '\0');
    CHECK(test, !body_test_run(body_test_many, "{}", false, &out));
}

static void t_data_limit_8_and_9(ctest_t *test) {
    blockpage_body_out out;
    const char eight[] = "{\"a\":1,\"b\":2,\"c\":3,\"d\":4,\"e\":5,\"f\":6,\"g\":7,\"h\":8}";
    const char nine[] = "{\"a\":1,\"b\":2,\"c\":3,\"d\":4,\"e\":5,\"f\":6,\"g\":7,\"h\":8,\"k\":9}";
    CHECK(test, body_test_run("[{\"id\":\"c_body\"}]", eight, false, &out));
    CHECK_EQ_U64(test, out.member_count, 8);
    CHECK(test, !body_test_run("[{\"id\":\"c_body\"}]", nine, false, &out));
}

CTEST_SUITE("blockpage_body_check", {"valid_body_and_foot", t_valid_body_and_foot},
            {"bad_names_links_and_buttons", t_bad_names_links_and_buttons},
            {"parts_limit_480_and_481", t_parts_limit_480_and_481}, {"data_limit_8_and_9", t_data_limit_8_and_9})
