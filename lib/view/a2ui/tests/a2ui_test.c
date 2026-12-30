#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/a2ui/skeleton_server_fixture.h"
#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    TEST_COMP_CAP = 16,
    TEST_PROP_CAP = 64,
    TEST_DATA_CAP = 32,
    TEST_TEXT_CAP = 8192
};

typedef struct test_arena_t {
    a2ui_view_comp_t comps[TEST_COMP_CAP];
    a2ui_view_prop_t props[TEST_PROP_CAP];
    a2ui_view_data_t data[TEST_DATA_CAP];
    char text[TEST_TEXT_CAP];
} test_arena_t;

static a2ui_view_scratch_t scratch;
static test_arena_t arena_prev;
static test_arena_t arena_next;
static peer_state_t peer_actual;
static peer_state_t peer_expected;
static char out_storage[A2UI_MAX_OUTBOUND_LINE * 2u];
static char tiny_storage[24];
static char mid_storage[128];
static char big_json_buf[A2UI_MAX_OUTBOUND_LINE + 32u];
static char big_text_arena[A2UI_MAX_OUTBOUND_LINE + 64u];
static a2ui_view_comp_t cap_comps[2];
static a2ui_view_prop_t cap_props[2];
static a2ui_view_data_t cap_data[2];
static char cap_text[64];

static void init_surface(a2ui_view_surface_t *surface, test_arena_t *arena) {
    a2ui_view_caps_t caps = {TEST_COMP_CAP, TEST_PROP_CAP, TEST_DATA_CAP, TEST_TEXT_CAP};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

static a2ui_view_rc_t add_skeleton_header(a2ui_view_surface_t *surface) {
    core_str_t children[2] = {core_str_from_cstr("count_text"), core_str_from_cstr("add_button")};
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(
        surface, core_str_from_cstr("1.0"), core_str_from_cstr("skeleton"),
        core_str_from_cstr("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("root"), core_str_from_cstr("Column"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_children(surface, &scratch, children, 2u);
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("count_text"), core_str_from_cstr("Text"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_json(
            surface, &scratch, core_str_from_cstr("text"),
            core_str_from_cstr("{\"@call\":\"formatString\",\"args\":{\"value\":\"Count: ${/count}\"}}"));
    }
    return step_rc;
}

static a2ui_view_rc_t build_skeleton(a2ui_view_surface_t *surface, int64_t count) {
    a2ui_view_rc_t step_rc = add_skeleton_header(surface);
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("add_button"), core_str_from_cstr("Button"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_str(surface, &scratch, core_str_from_cstr("child"), core_str_from_cstr("add_label"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_json(
            surface, &scratch, core_str_from_cstr("action"), core_str_from_cstr("{\"event\":{\"name\":\"add\"}}"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("add_label"), core_str_from_cstr("Text"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_str(surface, &scratch, core_str_from_cstr("text"), core_str_from_cstr("Add"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_i64(surface, &scratch, core_str_from_cstr("/count"), count);
    }
    return step_rc;
}

static a2ui_view_rc_t add_text_comp(a2ui_view_surface_t *surface, const char *comp_id, const char *text) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(
        surface, core_str_from_cstr(comp_id), core_str_from_cstr("Text"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_str(surface, &scratch, core_str_from_cstr("text"), core_str_from_cstr(text));
    }
    return step_rc;
}

static a2ui_view_rc_t build_tree(a2ui_view_surface_t *surface, bool with_second, int64_t top_val, int64_t nested_val) {
    core_str_t both[2] = {core_str_from_cstr("a"), core_str_from_cstr("b")};
    core_str_t one[1] = {core_str_from_cstr("a")};
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(
        surface, core_str_from_cstr("1.0"), core_str_from_cstr("surf"), core_str_from_cstr("cat"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("root"), core_str_from_cstr("Column"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_children(surface, &scratch, with_second ? both : one, with_second ? 2u : 1u);
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = add_text_comp(surface, "a", "keep");
    }
    if (with_second && step_rc == A2UI_VIEW_OK) {
        step_rc = add_text_comp(surface, "b", "drop");
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_i64(surface, &scratch, core_str_from_cstr("/count"), top_val);
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_i64(surface, &scratch, core_str_from_cstr("/grp/x"), nested_val);
    }
    return step_rc;
}

static size_t find_nth_newline(const char *data, size_t len, size_t target_count) {
    size_t seen = 0u;
    for (size_t index = 0u; index < len; index++) {
        if (data[index] == '\n') {
            seen++;
            if (seen == target_count) {
                return index + 1u;
            }
        }
    }
    return 0u;
}

static size_t count_lines(core_str_t text) {
    size_t lines = 0u;
    for (size_t index = 0u; index < text.len; index++) {
        if (text.ptr[index] == '\n') {
            lines++;
        }
    }
    return lines;
}

static void check_peer_transition(
    ctest_t *test,
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    core_str_t diff_bytes) {
    core_buf_t full_out;
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, core_buf_init(&full_out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(prev_surface, &scratch, &full_out), A2UI_VIEW_OK);
    CHECK(test, peer_apply_all(&peer_actual, core_buf_str(&full_out)));
    CHECK(test, peer_apply_all(&peer_actual, diff_bytes));
    CHECK(test, peer_from_surface(&peer_expected, next_surface));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void check_skeleton_peer(ctest_t *test, const a2ui_view_surface_t *surface, core_str_t emitted, bool reset) {
    if (reset) {
        memset(&peer_actual, 0, sizeof peer_actual);
    }
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, peer_apply_all(&peer_actual, emitted));
    CHECK(test, peer_from_surface(&peer_expected, surface));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
    CHECK(test, peer_all_reachable_from_root(&peer_actual));
}

static void test_skeleton_matches_fixture_byte_for_byte(ctest_t *test) {
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, build_skeleton(&prev_surface, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_skeleton(&next_surface, 1), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&prev_surface, &scratch, &out), A2UI_VIEW_OK);
    size_t first_three_len = find_nth_newline((const char *)skeleton_server_fixture, skeleton_server_fixture_len, 3u);
    CHECK_EQ_U64(test, core_buf_len(&out), first_three_len);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), skeleton_server_fixture, first_three_len);
    check_skeleton_peer(test, &prev_surface, core_buf_str(&out), true);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    const unsigned char *line_four = skeleton_server_fixture + first_three_len;
    size_t line_four_len = skeleton_server_fixture_len - first_three_len;
    CHECK_EQ_U64(test, core_buf_len(&out), line_four_len);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), line_four, line_four_len);
    check_skeleton_peer(test, &next_surface, core_buf_str(&out), false);
}

static void test_equal_input_emits_nothing(ctest_t *test) {
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, build_skeleton(&prev_surface, 7), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_skeleton(&next_surface, 7), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
    check_peer_transition(test, &prev_surface, &next_surface, (core_str_t){"", 0u});
}

static a2ui_view_rc_t build_list_screen(a2ui_view_surface_t *surface, size_t rows) {
    core_str_t root_children[1] = {core_str_from_cstr("list")};
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(
        surface, core_str_from_cstr("1.0"), core_str_from_cstr("items"), core_str_from_cstr("cat"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("root"), core_str_from_cstr("Column"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_children(surface, &scratch, root_children, 1u);
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_begin_component(surface, core_str_from_cstr("list"), core_str_from_cstr("List"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_prop_str(surface, &scratch, core_str_from_cstr("source"), core_str_from_cstr("/rows"));
    }
    for (size_t row = 0u; row < rows && step_rc == A2UI_VIEW_OK; row++) {
        char path_buf[16];
        core_buf_t path_builder;
        (void)core_buf_init(&path_builder, path_buf, sizeof path_buf);
        core_buf_put_str(&path_builder, core_str_from_cstr("/rows/"));
        core_buf_put_u64(&path_builder, (uint64_t)row);
        step_rc = a2ui_view_set_data_i64(surface, &scratch, core_buf_str(&path_builder), (int64_t)(row + 10u));
    }
    return step_rc;
}

static void test_list_growth_emits_one_row_update(ctest_t *test) {
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, build_list_screen(&prev_surface, 2u), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_list_screen(&next_surface, 3u), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"items\",\"path\":\"/rows/2\",\"value\":12}}\n";
    CHECK_EQ_U64(test, count_lines(core_buf_str(&out)), 1u);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), expected, sizeof expected - 1u);
    check_peer_transition(test, &prev_surface, &next_surface, core_str_from_cstr(expected));
}

static void test_data_removal_diff(ctest_t *test) {
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, build_skeleton(&prev_surface, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surface, &scratch, core_str_from_cstr("/temp"), 9), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_skeleton(&next_surface, 0), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"path\":\"/temp\",\"value\":null}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), expected, sizeof expected - 1u);
    check_peer_transition(test, &prev_surface, &next_surface, core_str_from_cstr(expected));
}

static void test_data_ancestor_to_descendant(ctest_t *test) {
    static a2ui_view_surface_t prev_surface;
    static a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &prev_surface, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &next_surface, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surface, &scratch, core_str_from_cstr("/a"), 7), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surface, &scratch, core_str_from_cstr("/a/b"), 2), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b\",\"value\":2}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), expected, sizeof expected - 1u);
    check_peer_transition(test, &prev_surface, &next_surface, core_str_from_cstr(expected));
}

static void test_data_descendant_to_ancestor_object(ctest_t *test) {
    static a2ui_view_surface_t prev_surface;
    static a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &prev_surface, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &next_surface, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surface, &scratch, core_str_from_cstr("/a/b"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &next_surface, &scratch, core_str_from_cstr("/a"), core_str_from_cstr("{\"b\":5}")), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":{\"b\":5}}}\n";
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), expected, sizeof expected - 1u);
    check_peer_transition(test, &prev_surface, &next_surface, core_str_from_cstr(expected));
}

static void check_removal_output(ctest_t *test, core_str_t emitted) {
    static const char expected[] =
        "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"surf\"}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"surf\",\"catalogId\":\"cat\"}}\n"
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"surf\",\"components\":"
        "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\"]},"
        "{\"id\":\"a\",\"component\":\"Text\",\"text\":\"keep\"}]}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"surf\",\"value\":{\"count\":1}}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"surf\",\"path\":\"/grp/x\",\"value\":2}}\n";
    CHECK_EQ_MEM(test, emitted.ptr, emitted.len, expected, sizeof expected - 1u);
    CHECK(test, peer_apply_all(&peer_actual, emitted));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
    CHECK(test, peer_all_reachable_from_root(&peer_actual));
}

static void test_component_removal_resends_surface(ctest_t *test) {
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    CHECK_EQ_I64(test, build_tree(&prev_surface, true, 1, 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_tree(&next_surface, false, 1, 2), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&prev_surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK(test, peer_apply_all(&peer_actual, core_buf_str(&out)));
    CHECK(test, peer_from_surface(&peer_expected, &next_surface));
    CHECK(test, core_buf_init(&out, mid_storage, sizeof mid_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OVERFLOW);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    check_removal_output(test, core_buf_str(&out));
}

static void test_data_first_sends_values_before_components(ctest_t *test) {
    static const char full[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"surf\",\"catalogId\":\"cat\"}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"surf\",\"value\":{\"count\":1}}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"surf\",\"path\":\"/grp/x\",\"value\":2}}\n"
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"surf\",\"components\":"
        "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\"]},{\"id\":\"a\",\"component\":\"Text\",\"text\":\"keep\"}]}}\n";
    static const char diff[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"surf\",\"path\":\"/count\",\"value\":3}}\n"
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"surf\",\"components\":"
        "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\",\"b\"]},{\"id\":\"b\",\"component\":\"Text\",\"text\":\"drop\"}]}}\n";
    a2ui_view_surface_t prev_surface;
    a2ui_view_surface_t next_surface;
    core_buf_t out;
    init_surface(&prev_surface, &arena_prev);
    init_surface(&next_surface, &arena_next);
    a2ui_view_send_data_first(&prev_surface);
    a2ui_view_send_data_first(&next_surface);
    CHECK_EQ_I64(test, build_tree(&prev_surface, false, 1, 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_tree(&next_surface, true, 3, 2), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&prev_surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), full, sizeof full - 1u);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), diff, sizeof diff - 1u);
    check_peer_transition(test, &prev_surface, &next_surface, core_str_from_cstr(diff));
}

static void test_overlapping_and_reserved_refusals(ctest_t *test) {
    a2ui_view_surface_t surface;
    init_surface(&surface, &arena_prev);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&surface, core_str_from_cstr("x"), core_str_from_cstr("Text")),
                 A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&surface, &scratch, core_str_from_cstr("id"), core_str_from_cstr("bad")),
                 A2UI_VIEW_DUP_PROP);
    CHECK_EQ_I64(test, a2ui_view_prop_str(
        &surface, &scratch, core_str_from_cstr("component"), core_str_from_cstr("Bad")), A2UI_VIEW_DUP_PROP);
    CHECK_EQ_I64(test, a2ui_view_prop_json(
        &surface, &scratch, core_str_from_cstr("id"), core_str_from_cstr("\"bad\"")), A2UI_VIEW_DUP_PROP);
    CHECK_EQ_U64(test, surface.prop_count, 0u);

    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a"), 2), A2UI_VIEW_DUP_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a/b"), 2), A2UI_VIEW_DUP_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/ab"), 3), A2UI_VIEW_OK);

    a2ui_view_reset(&surface);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a/b"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a"), 2), A2UI_VIEW_DUP_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/ab"), 3), A2UI_VIEW_OK);
}

static void test_capacity_boundaries(ctest_t *test) {
    a2ui_view_surface_t surface;
    a2ui_view_caps_t caps = {2u, 2u, 2u, 64u};
    a2ui_view_mem_t mem = {cap_comps, cap_props, cap_data, cap_text};
    CHECK_EQ_I64(test, a2ui_view_init(&surface, &caps, &mem), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&surface, core_str_from_cstr("c1"), core_str_from_cstr("T")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&surface, &scratch, core_str_from_cstr("a"), core_str_from_cstr("x")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&surface, &scratch, core_str_from_cstr("b"), core_str_from_cstr("y")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&surface, &scratch, core_str_from_cstr("c"), core_str_from_cstr("z")), A2UI_VIEW_CAP_PROPS);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&surface, core_str_from_cstr("c2"), core_str_from_cstr("T")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&surface, core_str_from_cstr("c3"), core_str_from_cstr("T")), A2UI_VIEW_CAP_COMPONENTS);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/a"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/b"), 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/c"), 3), A2UI_VIEW_CAP_DATA);
}

static void test_text_capacity_exact_boundary(ctest_t *test) {
    a2ui_view_data_t data[1];
    char text[3];
    a2ui_view_surface_t surface;
    a2ui_view_caps_t caps = {0u, 0u, 1u, 3u};
    a2ui_view_mem_t mem = {NULL, NULL, data, text};
    CHECK_EQ_I64(test, a2ui_view_init(&surface, &caps, &mem), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/x"), 1), A2UI_VIEW_OK);
    a2ui_view_reset(&surface);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/x"), 10), A2UI_VIEW_CAP_TEXT);
}

static void test_refusals(ctest_t *test) {
    a2ui_view_surface_t surface;
    core_buf_t out;
    init_surface(&surface, &arena_prev);
    CHECK_EQ_I64(test, build_skeleton(&surface, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&surface, core_str_from_cstr("root"), core_str_from_cstr("Column")),
                 A2UI_VIEW_DUP_ID);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&surface, &scratch, core_str_from_cstr("text"), core_str_from_cstr("dup")),
                 A2UI_VIEW_DUP_PROP);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("/count"), 2), A2UI_VIEW_DUP_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surface, &scratch, core_str_from_cstr("count"), 2), A2UI_VIEW_BAD_ARG);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(&surface, &scratch, core_str_from_cstr("/bad"), core_str_from_cstr("{")),
                 A2UI_VIEW_BAD_JSON);
    CHECK(test, core_buf_init(&out, tiny_storage, sizeof tiny_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&surface, &scratch, &out), A2UI_VIEW_OVERFLOW);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK(test, core_buf_len(&out) > 0u);
}

static a2ui_view_rc_t build_big_data_surface(a2ui_view_surface_t *surface, size_t str_len) {
    memset(big_json_buf, 'a', str_len + 2u);
    big_json_buf[0] = '"';
    big_json_buf[str_len + 1u] = '"';
    a2ui_view_caps_t big_caps = {1u, 1u, 1u, sizeof big_text_arena};
    a2ui_view_mem_t big_mem = {arena_prev.comps, arena_prev.props, arena_prev.data, big_text_arena};
    a2ui_view_rc_t step_rc = a2ui_view_init(surface, &big_caps, &big_mem);
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_meta(
            surface, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c"));
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_json(
            surface, &scratch, core_str_from_cstr("/b"), (core_str_t){big_json_buf, str_len + 2u});
    }
    return step_rc;
}

static void test_wire_exact_and_overflow(ctest_t *test) {
    static const char prefix[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":{\"b\":\"";
    static const char suffix[] = "\"}}}\n";
    size_t exact_str_len = A2UI_MAX_OUTBOUND_LINE - (sizeof prefix - 1u) - (sizeof suffix - 1u);
    a2ui_view_surface_t surface;
    core_buf_t out;
    CHECK_EQ_I64(test, build_big_data_surface(&surface, exact_str_len), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&surface, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, build_big_data_surface(&surface, exact_str_len + 1u), A2UI_VIEW_OK);
    CHECK(test, core_buf_init(&out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(&surface, &scratch, &out), A2UI_VIEW_OVERFLOW);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
}

CTEST_SUITE("a2ui",
            {"skeleton_matches_fixture_byte_for_byte", test_skeleton_matches_fixture_byte_for_byte},
            {"equal_input_emits_nothing", test_equal_input_emits_nothing},
            {"list_growth_emits_one_row_update", test_list_growth_emits_one_row_update},
            {"data_removal_diff", test_data_removal_diff},
            {"data_ancestor_to_descendant", test_data_ancestor_to_descendant},
            {"data_descendant_to_ancestor_object", test_data_descendant_to_ancestor_object},
            {"component_removal_resends_surface", test_component_removal_resends_surface},
            {"data_first_sends_values_before_components", test_data_first_sends_values_before_components},
            {"overlapping_and_reserved_refusals", test_overlapping_and_reserved_refusals},
            {"capacity_boundaries", test_capacity_boundaries},
            {"text_capacity_exact_boundary", test_text_capacity_exact_boundary},
            {"refusals", test_refusals},
            {"wire_exact_and_overflow", test_wire_exact_and_overflow})
