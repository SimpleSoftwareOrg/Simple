#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    TREE_COMP_CAP = 8,
    TREE_PROP_CAP = 32,
    TREE_DATA_CAP = 32,
    TREE_TEXT_CAP = 4096,
    CAP_GROW_DATA = 4096,
    CAP_GROW_TEXT = 131072,
    CAP_GROW_OUT = 524288
};

typedef struct tree_arena_t {
    a2ui_view_comp_t comps[TREE_COMP_CAP];
    a2ui_view_prop_t props[TREE_PROP_CAP];
    a2ui_view_data_t data[TREE_DATA_CAP];
    char text[TREE_TEXT_CAP];
} tree_arena_t;

static a2ui_view_scratch_t scratch;
static tree_arena_t arena_prev;
static tree_arena_t arena_next;
static peer_state_t peer_actual;
static peer_state_t peer_expected;
static char out_storage[A2UI_MAX_OUTBOUND_LINE];
static a2ui_view_data_t grow_prev_data[CAP_GROW_DATA];
static a2ui_view_data_t grow_next_data[CAP_GROW_DATA];
static char grow_prev_text[CAP_GROW_TEXT];
static char grow_next_text[CAP_GROW_TEXT];
static char grow_out_buf[CAP_GROW_OUT];

static void add_root_comp(a2ui_view_surface_t *surface) {
    (void)a2ui_view_begin_component(surface, core_str_from_cstr("root"), core_str_from_cstr("Column"));
    (void)a2ui_view_prop_children(surface, &scratch, NULL, 0u);
}

static void init_pair(a2ui_view_surface_t *prev_surf, a2ui_view_surface_t *next_surf) {
    a2ui_view_caps_t caps = {TREE_COMP_CAP, TREE_PROP_CAP, TREE_DATA_CAP, TREE_TEXT_CAP};
    a2ui_view_mem_t prev_mem = {arena_prev.comps, arena_prev.props, arena_prev.data, arena_prev.text};
    a2ui_view_mem_t next_mem = {arena_next.comps, arena_next.props, arena_next.data, arena_next.text};
    (void)a2ui_view_init(prev_surf, &caps, &prev_mem);
    (void)a2ui_view_init(next_surf, &caps, &next_mem);
    (void)a2ui_view_set_meta(prev_surf, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c"));
    (void)a2ui_view_set_meta(next_surf, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c"));
    add_root_comp(prev_surf);
    add_root_comp(next_surf);
}

static void check_diff_and_peer(
    ctest_t *test,
    const a2ui_view_surface_t *prev_surf,
    const a2ui_view_surface_t *next_surf,
    const char *expected_lines) {
    core_buf_t full_out;
    core_buf_t diff_out;
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, core_buf_init(&full_out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_full(prev_surf, &scratch, &full_out), A2UI_VIEW_OK);
    CHECK(test, peer_apply_all(&peer_actual, core_buf_str(&full_out)));
    CHECK(test, core_buf_init(&diff_out, out_storage, sizeof out_storage));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(prev_surf, next_surf, &scratch, &diff_out), A2UI_VIEW_OK);
    if (expected_lines != NULL) {
        size_t exp_len = strlen(expected_lines);
        CHECK_EQ_MEM(test, core_buf_str(&diff_out).ptr, core_buf_len(&diff_out), expected_lines, exp_len);
    }
    CHECK(test, peer_apply_all(&peer_actual, core_buf_str(&diff_out)));
    CHECK(test, peer_from_surface(&peer_expected, next_surf));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void test_list_shrink_end(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/0"), 10), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/1"), 11), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/2"), 12), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/rows/0"), 10), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/rows/1"), 11), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows/0\",\"value\":10}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows/1\",\"value\":11}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, expected);
}

static void test_list_shrink_middle(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/0"), 10), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/1"), 11), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/rows/2"), 12), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/rows/0"), 10), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/rows/2"), 12), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows/0\",\"value\":10}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows/2\",\"value\":12}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, expected);
}

static void test_group_last_child_removed(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/grp/a"), 1), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/grp\",\"value\":null}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, expected);
}

static void test_nested_arrays_and_objects_in_arrays(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/grid/0/0"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/grid/0/1"), 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &prev_surf, &scratch, core_str_from_cstr("/items/0/name"), core_str_from_cstr("\"a\"")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &prev_surf, &scratch, core_str_from_cstr("/items/1/name"), core_str_from_cstr("\"b\"")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/grid/0/0"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &next_surf, &scratch, core_str_from_cstr("/items/0/name"), core_str_from_cstr("\"c\"")), A2UI_VIEW_OK);
    static const char expected[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/grid\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/grid/0/0\",\"value\":1}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/items\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/items/0/name\",\"value\":\"c\"}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, expected);
}

static void test_whole_top_key_and_all_removed(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/a"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/b/x"), 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&next_surf, &scratch, core_str_from_cstr("/a"), 1), A2UI_VIEW_OK);
    static const char drop_one[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/b\",\"value\":null}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, drop_one);

    a2ui_view_reset(&next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &next_surf, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    add_root_comp(&next_surf);
    static const char drop_all[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/b\",\"value\":null}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, drop_all);
}

static void test_prim_and_container_transitions(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&prev_surf, &scratch, core_str_from_cstr("/v"), 7), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &next_surf, &scratch, core_str_from_cstr("/v"), core_str_from_cstr("{\"x\":1}")), A2UI_VIEW_OK);
    static const char prim_to_obj[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":{\"x\":1}}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, prim_to_obj);

    static const char obj_to_prim[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":7}}\n";
    check_diff_and_peer(test, &next_surf, &prev_surf, obj_to_prim);
}

static void test_obj_and_arr_transitions(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &prev_surf, &scratch, core_str_from_cstr("/v"), core_str_from_cstr("[1,2]")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &next_surf, &scratch, core_str_from_cstr("/v"), core_str_from_cstr("{\"x\":1}")), A2UI_VIEW_OK);
    static const char arr_to_obj[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":{\"x\":1}}}\n";
    check_diff_and_peer(test, &prev_surf, &next_surf, arr_to_obj);

    static const char obj_to_arr[] =
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":null}}\n"
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/v\",\"value\":[1,2]}}\n";
    check_diff_and_peer(test, &next_surf, &prev_surf, obj_to_arr);
}

static void test_build_time_path_refusals(ctest_t *test) {
    a2ui_view_surface_t surf;
    a2ui_view_surface_t other;
    init_pair(&surf, &other);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("//a"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a//b"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a/"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/__proto__"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a/constructor"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/prototype/b"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/00"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/01"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/4096"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/1234567890"), 1), A2UI_VIEW_BAD_PATH);
    CHECK_EQ_U64(test, surf.data_count, 0u);

    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a/0"), 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a/4095"), 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/a/name"), 3), A2UI_VIEW_MIXED_CONTAINER);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/0"), 4), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_i64(&surf, &scratch, core_str_from_cstr("/x"), 5), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, surf.data_count, 4u);
}

static void test_null_data_value_refusal(ctest_t *test) {
    a2ui_view_surface_t surf;
    a2ui_view_surface_t other;
    init_pair(&surf, &other);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &surf, &scratch, core_str_from_cstr("/badnull"), core_str_from_cstr("null")), A2UI_VIEW_BAD_JSON);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &surf, &scratch, core_str_from_cstr("/badnull"), core_str_from_cstr(" null ")), A2UI_VIEW_BAD_JSON);
    CHECK_EQ_U64(test, surf.data_count, 0u);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &surf, &scratch, core_str_from_cstr("/obj"), core_str_from_cstr("{\"n\":null}")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_data_json(
        &surf, &scratch, core_str_from_cstr("/arr"), core_str_from_cstr("[null,1]")), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, surf.data_count, 2u);
}

static void test_peer_refusals(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/p"), core_str_from_cstr("7")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/p/x"), core_str_from_cstr("2")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/p/x/y"), core_str_from_cstr("null")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/__proto__"), core_str_from_cstr("1")));
}

static void test_peer_row_refusals(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/0"), core_str_from_cstr("1")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/01"), core_str_from_cstr("1")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/4096"), core_str_from_cstr("1")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/01/x"), core_str_from_cstr("null")));
}

static void test_peer_refused_set_atomic(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/0"), core_str_from_cstr("1")));
    CHECK(test, peer_apply_data_value(&peer_expected, true, core_str_from_cstr("/rows/0"), core_str_from_cstr("1")));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/01"), core_str_from_cstr("1")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
    CHECK(test, !peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/fresh/01"), core_str_from_cstr("1")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void test_peer_null_noop_rules(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/p"), core_str_from_cstr("7")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/p/x"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/0"), core_str_from_cstr("1")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/01"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/rows/4096"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/missing/x"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_actual, false, core_str_from_cstr(""), core_str_from_cstr("null")));
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void test_peer_set_and_null_through_hole(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/m/0/a"), core_str_from_cstr("1")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/m/2/a"), core_str_from_cstr("2")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/m/1/a"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(
        &peer_expected, true, core_str_from_cstr("/m"), core_str_from_cstr("[{\"a\":1},null,{\"a\":2}]")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/m/1/a"), core_str_from_cstr("3")));
    CHECK(test, peer_apply_data_value(
        &peer_expected, true, core_str_from_cstr("/m"), core_str_from_cstr("[{\"a\":1},{\"a\":3},{\"a\":2}]")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void test_peer_strict_surface_rules(ctest_t *test) {
    static const char create_line[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"c\"}}\n";
    static const char comp_no_root[] =
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":"
        "[{\"id\":\"leaf\",\"component\":\"Text\",\"text\":\"hi\"}]}}\n";
    static const char comp_with_root[] =
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":"
        "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[]}]}}\n";
    memset(&peer_actual, 0, sizeof peer_actual);
    CHECK(test, !peer_apply_all(&peer_actual, core_str_from_cstr(comp_with_root)));
    CHECK(test, peer_apply_all(&peer_actual, core_str_from_cstr(create_line)));
    CHECK(test, !peer_apply_all(&peer_actual, core_str_from_cstr(create_line)));
    CHECK(test, !peer_apply_all(&peer_actual, core_str_from_cstr(comp_no_root)));
    memset(&peer_actual, 0, sizeof peer_actual);
    CHECK(test, peer_apply_all(&peer_actual, core_str_from_cstr(create_line)));
    CHECK(test, peer_apply_all(&peer_actual, core_str_from_cstr(comp_with_root)));
}

static void fill_rows(a2ui_view_surface_t *surface, size_t row_count) {
    for (size_t row = 0u; row < row_count; row++) {
        char path_buf[24];
        core_buf_t path_builder;
        (void)core_buf_init(&path_builder, path_buf, sizeof path_buf);
        core_buf_put_str(&path_builder, core_str_from_cstr("/rows/"));
        core_buf_put_u64(&path_builder, (uint64_t)row);
        (void)a2ui_view_set_data_i64(surface, &scratch, core_buf_str(&path_builder), (int64_t)row);
    }
}

static void run_cap_diff(ctest_t *test, size_t prev_rows, size_t next_rows, size_t expected_lines) {
    static a2ui_view_surface_t prev_surf;
    static a2ui_view_surface_t next_surf;
    a2ui_view_caps_t caps = {0u, 0u, CAP_GROW_DATA, CAP_GROW_TEXT};
    a2ui_view_mem_t prev_mem = {NULL, NULL, grow_prev_data, grow_prev_text};
    a2ui_view_mem_t next_mem = {NULL, NULL, grow_next_data, grow_next_text};
    CHECK_EQ_I64(test, a2ui_view_init(&prev_surf, &caps, &prev_mem), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_init(&next_surf, &caps, &next_mem), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &prev_surf, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_set_meta(
        &next_surf, core_str_from_cstr("1.0"), core_str_from_cstr("s"), core_str_from_cstr("c")), A2UI_VIEW_OK);
    fill_rows(&prev_surf, prev_rows);
    fill_rows(&next_surf, next_rows);
    core_buf_t out;
    CHECK(test, core_buf_init(&out, grow_out_buf, sizeof grow_out_buf));
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&prev_surf, &next_surf, &scratch, &out), A2UI_VIEW_OK);
    size_t lines = 0u;
    core_str_t emitted = core_buf_str(&out);
    for (size_t index = 0u; index < emitted.len; index++) {
        if (emitted.ptr[index] == '\n') {
            lines++;
        }
    }
    CHECK_EQ_U64(test, lines, expected_lines);
}

static void test_single_key_cap_shrink(ctest_t *test) {
    run_cap_diff(test, CAP_GROW_DATA, CAP_GROW_DATA - 1u, CAP_GROW_DATA);
}

static void test_single_key_cap_growth(ctest_t *test) {
    run_cap_diff(test, CAP_GROW_DATA - 1u, CAP_GROW_DATA, 1u);
}

static void test_data_cap_over_limit_refused(ctest_t *test) {
    static a2ui_view_data_t over_data[CAP_GROW_DATA + 1u];
    a2ui_view_surface_t surf;
    a2ui_view_caps_t caps = {0u, 0u, CAP_GROW_DATA + 1u, CAP_GROW_TEXT};
    a2ui_view_mem_t mem = {NULL, NULL, over_data, grow_prev_text};
    CHECK_EQ_I64(test, a2ui_view_init(&surf, &caps, &mem), A2UI_VIEW_CAP_DATA);
}

static void test_peer_null_and_pad(ctest_t *test) {
    memset(&peer_actual, 0, sizeof peer_actual);
    memset(&peer_expected, 0, sizeof peer_expected);
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/arr/2"), core_str_from_cstr("9")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/arr/2"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_expected, true, core_str_from_cstr("/arr"), core_str_from_cstr("[null,null,null]")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));

    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("//obj///k/"), core_str_from_cstr("5")));
    CHECK(test, peer_apply_data_value(&peer_actual, true, core_str_from_cstr("/obj/k"), core_str_from_cstr("null")));
    CHECK(test, peer_apply_data_value(&peer_expected, true, core_str_from_cstr("/obj"), core_str_from_cstr("{}")));
    CHECK(test, peer_equals(&peer_actual, &peer_expected));
}

static void check_variant_json(ctest_t *test, a2ui_view_surface_t *surface, const char *json, a2ui_view_rc_t expected) {
    const size_t props = surface->prop_count;
    const size_t used = surface->text_used;
    CHECK_EQ_I64(test, a2ui_view_prop_json(surface, &scratch, core_str_from_cstr("variant"), core_str_from_cstr(json)), expected);
    CHECK_EQ_U64(test, surface->prop_count, props);
    CHECK_EQ_U64(test, surface->text_used, used);
}

static void test_a_password_field_is_refused(ctest_t *test) {
    a2ui_view_surface_t prev_surf;
    a2ui_view_surface_t next_surf;
    init_pair(&prev_surf, &next_surf);
    CHECK_EQ_I64(test, a2ui_view_begin_component(&next_surf, core_str_from_cstr("key"), core_str_from_cstr("TextField")), A2UI_VIEW_OK);
    const size_t props = next_surf.prop_count;
    const core_str_t variant = core_str_from_cstr("variant");
    CHECK_EQ_I64(test, a2ui_view_prop_str(&next_surf, &scratch, variant, core_str_from_cstr("obscured")), A2UI_VIEW_SECRET_FIELD);
    CHECK_EQ_U64(test, next_surf.prop_count, props);
    check_variant_json(test, &next_surf, "\"obscured\"", A2UI_VIEW_SECRET_FIELD);
    check_variant_json(test, &next_surf, "\"\\u006fbscured\"", A2UI_VIEW_SECRET_FIELD);
    check_variant_json(test, &next_surf, "{\"path\":\"/kind\"}", A2UI_VIEW_SECRET_FIELD);
    check_variant_json(test, &next_surf, " {\"@call\":\"pick\"}", A2UI_VIEW_SECRET_FIELD);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&next_surf, &scratch, core_str_from_cstr("label"), core_str_from_cstr("obscured")), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_prop_str(&next_surf, &scratch, variant, core_str_from_cstr("shortText")), A2UI_VIEW_OK);
}

CTEST_SUITE("a2ui_tree",
            {"list_shrink_end", test_list_shrink_end},
            {"list_shrink_middle", test_list_shrink_middle},
            {"group_last_child_removed", test_group_last_child_removed},
            {"nested_arrays_and_objects_in_arrays", test_nested_arrays_and_objects_in_arrays},
            {"whole_top_key_and_all_removed", test_whole_top_key_and_all_removed},
            {"prim_and_container_transitions", test_prim_and_container_transitions},
            {"obj_and_arr_transitions", test_obj_and_arr_transitions},
            {"build_time_path_refusals", test_build_time_path_refusals},
            {"null_data_value_refusal", test_null_data_value_refusal},
            {"peer_refusals", test_peer_refusals},
            {"peer_row_refusals", test_peer_row_refusals},
            {"peer_refused_set_atomic", test_peer_refused_set_atomic},
            {"peer_null_noop_rules", test_peer_null_noop_rules},
            {"peer_set_and_null_through_hole", test_peer_set_and_null_through_hole},
            {"peer_strict_surface_rules", test_peer_strict_surface_rules},
            {"single_key_cap_shrink", test_single_key_cap_shrink},
            {"single_key_cap_growth", test_single_key_cap_growth},
            {"data_cap_over_limit_refused", test_data_cap_over_limit_refused},
            {"peer_null_and_pad", test_peer_null_and_pad},
            {"a_password_field_is_refused", test_a_password_field_is_refused})
