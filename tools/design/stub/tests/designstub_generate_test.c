#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/stub/designstub_example.h"
#include "tools/design/stub/tests/designstub_kit.h"

static bool line_is_lock_line(core_str_t line) {
    return core_str_starts_with(line, core_str_from_cstr("lock ")) || core_str_starts_with(line, core_str_from_cstr("range field ")) ||
           core_str_starts_with(line, core_str_from_cstr("range record ")) || core_str_starts_with(line, core_str_from_cstr("head "));
}

static bool file_is_a_lock(uint32_t index) {
    const char *path = designstub_kit_state.files[index].path;
    size_t length = strlen(path);
    core_str_t rest = designstub_file_text(&designstub_kit_state, index);
    core_str_t line = {NULL, 0u};
    if (length >= 5u && strcmp(path + length - 5u, ".lock") == 0) return true;
    while (rest.len > 0u) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        if (line_is_lock_line(line)) return true;
    }
    return false;
}

static uint32_t count_locks(void) {
    uint32_t count = 0u;
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) count += file_is_a_lock(index) ? 1u : 0u;
    return count;
}

static size_t same_bytes(core_str_t left, core_str_t right) {
    size_t index = 0u;
    while (index < left.len && index < right.len && left.ptr[index] == right.ptr[index]) index++;
    return index;
}

static void t_the_example_is_written_as_the_kept_text(ctest_t *test) {
    static char whole[65536];
    core_str_t kept = {(const char *)designstub_example_text, designstub_example_text_len};
    core_buf_t buf;
    CHECK_EQ_I64(test, designstub_kit_run_example(), 0);
    CHECK(test, core_buf_init(&buf, whole, sizeof whole));
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) {
        core_buf_put_str(&buf, core_str_from_cstr("=== "));
        core_buf_put_str(&buf, core_str_from_cstr(designstub_kit_state.files[index].path));
        core_buf_put_char(&buf, '\n');
        core_buf_put_str(&buf, designstub_file_text(&designstub_kit_state, index));
    }
    CHECK_EQ_U64(test, same_bytes(core_buf_str(&buf), kept), kept.len);
    CHECK_EQ_U64(test, core_buf_len(&buf), kept.len);
}

static void t_no_lock_line_is_written(ctest_t *test) {
    CHECK_EQ_I64(test, designstub_kit_run_example(), 0);
    CHECK_EQ_U64(test, count_locks(), 0u);
    CHECK(test, designstub_kit_file_contains("README.md", "DRAFT:"));
    CHECK(test, designstub_kit_file_contains("systems/door/entry/catalog/README.md", "DRAFT:"));
    CHECK(test, designstub_kit_file_contains("lib/mod/door/catalog/README.md", "DRAFT:"));
    CHECK(test, designstub_kit_file_contains("systems/door/entry/book/README.md", "DRAFT:"));
}

static void t_a_limit_that_reads_like_a_lock_line_is_a_list_item(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_design(&(designstub_kit_part){"one.design", "app.one.book", "scanner",
                                                 "module systems/app/one/book\nlimit lock 1 door.entry 1\n", "door.scan", "one.refused", NULL});
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK(test, designstub_kit_file_contains("systems/app/one/book/README.md", "\n- lock 1 door.entry 1\n"));
    CHECK_EQ_U64(test, count_locks(), 0u);
}

static void t_two_runs_give_the_same_bytes(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_design(&(designstub_kit_part){"book.design", "app.zeta.book", "scanner", "module systems/app/zeta/book\n",
                                                 "door.scan", "zeta.refused", "app.zeta.audit"});
    designstub_kit_leaf("app.alpha.list", "systems/app/alpha/list", "door.scan", "alpha.refused");
    designstub_kit_design(&(designstub_kit_part){"audit.design", "app.zeta.audit", "app.zeta.book", "module systems/app/zeta/audit\n",
                                                 "zeta.refused", "zeta.noted", NULL});
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK_EQ_I64(test, designstub_kit_build_backwards(), 0);
    CHECK(test, designstub_kit_same_files());
    CHECK(test, designstub_kit_file_contains("systems/app/alpha/catalog/alpha_catalog.h", "    APP_ALPHA_SCOPE = 1,\n"));
    CHECK(test, designstub_kit_file_contains("systems/app/zeta/catalog/zeta_catalog.h", "    APP_ZETA_SCOPE = 2,\n"));
    CHECK(test, designstub_kit_file_contains("README.md", "- app.alpha (systems/app/alpha/catalog)\n- app.zeta (systems/app/zeta/catalog)\n"));
}

static void t_a_shared_event_stands_once_in_a_library(ctest_t *test) {
    static const char shared[] = "    &door_library,\n";
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
    designstub_kit_leaf("app.two.list", "systems/app/two/list", "door.scan", "two.refused");
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK_EQ_U64(test, designstub_kit_state.library_count, 1u);
    CHECK(test, designstub_kit_file_contains("lib/mod/door/catalog/door_catalog.c", "const ev_entry door_scan_entry = {"));
    CHECK(test, designstub_kit_file_contains("systems/app/one/catalog/one_catalog.c", shared));
    CHECK(test, designstub_kit_file_contains("systems/app/two/catalog/two_catalog.c", shared));
    CHECK(test, designstub_kit_file_contains("systems/app/one/catalog/one_catalog.c", "const ev_entry one_refused_entry = {"));
    CHECK(test, !designstub_kit_file_contains("systems/app/two/catalog/two_catalog.c", "const ev_entry door_scan_entry"));
    CHECK(test, designstub_kit_file_contains("systems/app/two/catalog/two_catalog.c", "    .entry_count = 2,\n"));
}

static void t_two_subsystems_with_one_last_word_share_a_library(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "one.scan", "one.refused");
    designstub_kit_leaf("hall.one.list", "systems/hall/one/list", "one.scan", "one.noted");
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK(test, designstub_kit_file_contains("lib/mod/one/catalog/one_catalog.c", "const ev_entry one_scan_entry = {"));
    CHECK(test, !designstub_kit_file_contains("systems/app/one/catalog/one_catalog.c", "const ev_entry one_scan_entry"));
}

static void t_an_own_event_used_by_two_subsystems_moves_to_a_library(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_design(&(designstub_kit_part){"book.design", "app.one.book", "scanner", "module systems/app/one/book\n",
                                                 "one.scan", "one.refused", "app.two.list"});
    designstub_kit_design(&(designstub_kit_part){"list.design", "app.two.list", "app.one.book", "module systems/app/two/list\n",
                                                 "one.refused", "two.refused", NULL});
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK(test, designstub_kit_file_contains("lib/mod/one/catalog/one_catalog.c", "const ev_entry one_scan_entry = {"));
    CHECK(test, designstub_find_file(&designstub_kit_state, "lib/mod/two/catalog/BUCK") < 0);
}

static void open_four_levels(void) {
    static const char both[] = "door.moved door.scan";
    static const char answers[] = "door.noted door.refused";
    designstub_kit_open();
    designstub_kit_design(&(designstub_kit_part){"d.design", "door", "scanner", "child door.entry\n", both, answers, NULL});
    designstub_kit_design(&(designstub_kit_part){"b.design", "door.entry", "door", "child door.entry.beta\nchild door.entry.alpha\n", both, answers, NULL});
    designstub_kit_design(&(designstub_kit_part){"a.design", "door.entry.alpha", "door.entry", "child door.entry.alpha.list\n",
                                                 "door.moved", "door.noted", NULL});
    designstub_kit_design(&(designstub_kit_part){"c.design", "door.entry.beta", "door.entry", "child door.entry.beta.book\n",
                                                 "door.scan", "door.refused", NULL});
    designstub_kit_design(&(designstub_kit_part){"e.design", "door.entry.alpha.list", "door.entry.alpha",
                                                 "module systems/door/entry/list\n", "door.moved", "door.noted", NULL});
    designstub_kit_design(&(designstub_kit_part){"f.design", "door.entry.beta.book", "door.entry.beta",
                                                 "module systems/door/entry/book\n", "door.scan", "door.refused", NULL});
}

static void t_the_map_names_the_part_that_owns_the_catalog(ctest_t *test) {
    open_four_levels();
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK_EQ_I64(test, designstub_kit_build_backwards(), 0);
    CHECK(test, designstub_kit_same_files());
    CHECK(test, designstub_kit_file_contains("stub_map.tsv", "systems/door/entry/catalog/entry_catalog.c\tdoor.entry\tb.design\n"));
    CHECK(test, designstub_kit_file_contains("stub_map.tsv", "lib/mod/door/catalog/door_catalog.c\tdoor\td.design\n"));
    CHECK(test, designstub_kit_file_contains("stub_map.tsv", "systems/door/entry/book/src/book_on.c\tdoor.entry.beta.book\tf.design\n"));
    CHECK(test, designstub_kit_file_contains("stub_map.tsv", "systems/door/entry/list/BUCK\tdoor.entry.alpha.list\te.design\n"));
}

static void t_a_handler_that_refuses_is_marked(ctest_t *test) {
    static const char path[] = "systems/app/one/book/tests/book_test.c";
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.moved door.refused door.scan", "one.done one.other one.refused");
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK(test, designstub_kit_file_contains(path, "    {APP_ONE_DOOR_MOVED, false},\n"));
    CHECK(test, designstub_kit_file_contains(path, "    {APP_ONE_DOOR_REFUSED, true},\n    {APP_ONE_DOOR_SCAN, true},\n"));
    CHECK(test, designstub_kit_file_contains("systems/app/one/book/src/book_on.c",
                                             "kinds[] = {\n    APP_ONE_DOOR_REFUSED,\n    APP_ONE_DOOR_SCAN,\n};\n"));
}

static size_t longest_line_of(uint32_t index) {
    size_t longest = 0u;
    core_str_t rest = designstub_file_text(&designstub_kit_state, index);
    core_str_t line = {NULL, 0u};
    while (rest.len > 0u) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        if (line.len > longest) longest = line.len;
    }
    return longest;
}

static size_t longest_line_of_c(void) {
    size_t longest = 0u;
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) {
        const char *path = designstub_kit_state.files[index].path;
        size_t here = longest_line_of(index);
        bool is_c = strcmp(path + strlen(path) - 2u, ".c") == 0 || strcmp(path + strlen(path) - 2u, ".h") == 0;
        if (is_c && here > longest) longest = here;
    }
    return longest;
}

static void t_long_names_make_no_line_above_160_bytes(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app_with_longer_words.one_with_longer_words_too.book",
                        "systems/app/one/module_with_a_name_of_all_the_47_bytes_allowed_",
                        "door.an_event_with_a_name_of_all_47_bytes_allow", "one.refused");
    designstub_kit_add("in door.moved from scanner\non door.moved gives one.refused\nevent door.moved draft code:u8 ");
    designstub_kit_add("field_with_a_name_of_all_the_47_bytes_allowed_a:i64(-9223372036854775807..9223372036854775807)\n");
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK(test, longest_line_of_c() <= DESIGNSTUB_LINE_BYTES);
    CHECK(test, longest_line_of_c() > DESIGNSTUB_LINE_BYTES - 16);
}

CTEST_SUITE("designstub_generate",
            {"the_example_is_written_as_the_kept_text", t_the_example_is_written_as_the_kept_text},
            {"no_lock_line_is_written", t_no_lock_line_is_written},
            {"a_limit_that_reads_like_a_lock_line_is_a_list_item", t_a_limit_that_reads_like_a_lock_line_is_a_list_item},
            {"two_runs_give_the_same_bytes", t_two_runs_give_the_same_bytes},
            {"a_shared_event_stands_once_in_a_library", t_a_shared_event_stands_once_in_a_library},
            {"two_subsystems_with_one_last_word_share_a_library", t_two_subsystems_with_one_last_word_share_a_library},
            {"an_own_event_used_by_two_subsystems_moves_to_a_library", t_an_own_event_used_by_two_subsystems_moves_to_a_library},
            {"the_map_names_the_part_that_owns_the_catalog", t_the_map_names_the_part_that_owns_the_catalog},
            {"a_handler_that_refuses_is_marked", t_a_handler_that_refuses_is_marked},
            {"long_names_make_no_line_above_160_bytes", t_long_names_make_no_line_above_160_bytes})
