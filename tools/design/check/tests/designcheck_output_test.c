#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

static designform parsed_tree;
static char edited_buf[4096];
static designcheck_input_file many_designs[DESIGNCHECK_FILES];
static char many_design_names[DESIGNCHECK_FILES][32];
static char many_design_texts[DESIGNCHECK_FILES][1024];
static uint8_t hash_before[DESIGNFORM_HASH_BYTES];
static uint8_t hash_after[DESIGNFORM_HASH_BYTES];
static char oversized_name[DESIGNCHECK_FILES * (DESIGNCHECK_NAME_LEN + DESIGNFORM_HASH_BYTES * 2 + 4) + 64];

static void run_sound_three(ctest_t *test) {
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 3u), 0u);
}

static void check_part_hash(ctest_t *test, const char *part_name, core_str_t text) {
    uint8_t digest[DESIGNFORM_HASH_BYTES];
    char line_buf[160];
    core_buf_t line;
    (void)designform_hash(text, digest);
    (void)core_buf_init(&line, line_buf, sizeof line_buf);
    core_buf_put_str(&line, core_str_from_cstr("part "));
    core_buf_put_str(&line, core_str_from_cstr(part_name));
    core_buf_put_char(&line, ' ');
    for (size_t index = 0; index < DESIGNFORM_HASH_BYTES; index++) {
        static const char digits[] = "0123456789abcdef";
        core_buf_put_char(&line, digits[(digest[index] >> 4u) & 0x0fu]);
        core_buf_put_char(&line, digits[digest[index] & 0x0fu]);
    }
    core_buf_put_char(&line, ' ');
    CHECK(test, !core_buf_overflow(&line));
    CHECK(test, designcheck_kit_contains(core_buf_cstr(&line)));
}

static void add_children_range(core_buf_t *buf, uint32_t first, uint32_t last) {
    for (uint32_t child = first; child <= last; child++) {
        core_buf_put_str(buf, core_str_from_cstr("child p"));
        core_buf_put_u64(buf, child);
        core_buf_put_char(buf, '\n');
    }
}

static void write_one_tree_file(uint32_t index) {
    core_buf_t buf;
    (void)snprintf(many_design_names[index], sizeof many_design_names[index], "part_%03u.design", index);
    (void)core_buf_init(&buf, many_design_texts[index], sizeof many_design_texts[index]);
    core_buf_put_str(&buf, core_str_from_cstr("form 1\nkind design\nname p"));
    core_buf_put_u64(&buf, index);
    core_buf_put_str(&buf, core_str_from_cstr("\ngoal Part goal.\none person yes\nin e.a from "));
    if (index == 0u) {
        core_buf_put_str(&buf, core_str_from_cstr("ext\nchild p1\n"));
    } else if (index == 1u) {
        core_buf_put_str(&buf, core_str_from_cstr("p0\n"));
        add_children_range(&buf, 2u, 32u);
    } else if (index == 2u) {
        core_buf_put_str(&buf, core_str_from_cstr("p1\n"));
        add_children_range(&buf, 33u, 63u);
    } else {
        core_buf_put_str(&buf, index < 33u ? core_str_from_cstr("p1\nmodule systems/p") : core_str_from_cstr("p2\nmodule systems/p"));
        core_buf_put_u64(&buf, index);
        core_buf_put_char(&buf, '\n');
    }
    core_buf_put_str(&buf, core_str_from_cstr("risk low ok\n"));
    many_designs[index] = (designcheck_input_file){core_str_from_cstr(many_design_names[index]), core_buf_str(&buf)};
}

static void t_rules_are_printed_with_their_numbers(ctest_t *test) {
    run_sound_three(test);
    CHECK(test, designcheck_write_rules(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("\"rule\":\"R1\""));
    CHECK(test, designcheck_kit_contains("\"rule\":\"R2\""));
    CHECK(test, designcheck_kit_contains("\"examples\":[\"X1\"]"));
    CHECK(test, designcheck_kit_contains("\"examples\":[]"));
    CHECK(test, !designcheck_kit_contains("parts: "));
}

static void t_the_tree_names_every_part_with_the_hash_of_its_file(ctest_t *test) {
    run_sound_three(test);
    CHECK(test, designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    designform_refusal why = {0};
    CHECK(test, designform_read(core_buf_str(&designcheck_kit_buf), &parsed_tree, &why));
    CHECK_EQ_U64(test, parsed_tree.kind, DESIGNFORM_TREE);
    check_part_hash(test, "door", designcheck_kit_root_design());
    check_part_hash(test, "door.entry", designcheck_kit_mid_design());
    check_part_hash(test, "door.entry.book", designcheck_kit_leaf_design());
}

static void t_tree_hash_covers_all_64_long_names(ctest_t *test) {
    for (uint32_t index = 0; index < DESIGNCHECK_FILES; index++) write_one_tree_file(index);
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_designs, DESIGNCHECK_FILES), 0u);
    CHECK(test, designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    memcpy(hash_before, designcheck_kit_state.tree_hash, sizeof hash_before);
    many_designs[63].text = core_str_from_cstr(
        "form 1\nkind design\nname p63\ngoal Changed goal.\none person yes\nin e.a from p2\nmodule systems/p63\nrisk low ok\n");
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(many_designs, DESIGNCHECK_FILES), 0u);
    CHECK(test, designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    memcpy(hash_after, designcheck_kit_state.tree_hash, sizeof hash_after);
    CHECK(test, memcmp(hash_before, hash_after, sizeof hash_before) != 0);
}

static void t_tree_hash_refuses_overflow(ctest_t *test) {
    memset(oversized_name, 'a', sizeof oversized_name - 1u);
    oversized_name[sizeof oversized_name - 1u] = '\0';
    designcheck_input_file files[] = {
        {core_str_from_cstr(oversized_name), designcheck_kit_root_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 1u), 2u);
    CHECK(test, strcmp(designcheck_kit_state.error.rule, "too_many") == 0);
}

static void t_distinct_external_partners_and_unknown_senders(ctest_t *test) {
    static const char two_ext[] =
        "form 1\nkind design\nname door\ngoal Root.\none person yes\n"
        "in door.scan from scanner_a\n"
        "in door.scan from scanner_b\n"
        "out door.refused to record\n"
        "on door.scan gives door.refused\n"
        "event door.scan draft ticket:u64\n"
        "event door.refused draft ticket:u64\n"
        "module systems/door\n"
        "risk low ok\n";
    designcheck_input_file ext_files[] = {{core_str_from_cstr("door.design"), core_str_from_cstr(two_ext)}};
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(ext_files, 1u), 0u);
    CHECK(test, !designcheck_kit_has_rule("invalid_tree"));

    core_str_t bad_leaf = designcheck_kit_replace((designcheck_edit_buf){edited_buf, sizeof edited_buf}, designcheck_kit_leaf_design(),
                                                  "in door.scan from door.entry\n",
                                                  "in door.scan from ghost_a\nin door.scan from ghost_b\n");
    designcheck_input_file bad_files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), bad_leaf},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(bad_files, 3u), 1u);
    CHECK(test, designcheck_kit_has_finding("book.design", 6u, "no_sender"));
    CHECK_EQ_STR(test, designcheck_kit_message("book.design", 7u, "no_sender"),
                 "the event door.scan comes in here from ghost_b, but the folder has no part ghost_b");
    CHECK_EQ_U64(test, designcheck_kit_count_rule("no_sender"), 2u);
    CHECK(test, !designcheck_kit_has_rule("invalid_tree"));
}

static void t_tree_and_order_errors_explain_why(ctest_t *test) {
    static const char second_root[] =
        "form 1\nkind design\nname lamp\ngoal Light.\none person yes\n"
        "in lamp.on from button\nout lamp.lit to record\non lamp.on gives lamp.lit\n"
        "module systems/lamp\nrisk low ok\n";
    designcheck_input_file two_roots[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
        {core_str_from_cstr("lamp.design"), core_str_from_cstr(second_root)},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(two_roots, 4u), 0u);
    CHECK(test, !designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK_EQ_U64(test, core_buf_len(&designcheck_kit_buf), 0u);
    CHECK(test, designcheck_write_tree_error(&designcheck_kit_state, true, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("lamp.design:3: multiple_roots:"));

    designcheck_input_file analysis_only[] = {{core_str_from_cstr("analysis.design"), designcheck_kit_analysis()}};
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(analysis_only, 1u), 0u);
    CHECK(test, !designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK_EQ_U64(test, core_buf_len(&designcheck_kit_buf), 0u);
    CHECK(test, designcheck_write_tree_error(&designcheck_kit_state, true, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("analysis.design:3: no_design: no design file for --tree\n"));

    (void)core_buf_init(&designcheck_kit_buf, designcheck_kit_out, sizeof designcheck_kit_out);
    CHECK(test, !designcheck_write_order(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK_EQ_U64(test, core_buf_len(&designcheck_kit_buf), 0u);
    CHECK(test, designcheck_write_tree_error(&designcheck_kit_state, false, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("analysis.design:3: no_design: no design file for --order\n"));
}

static void t_a_folder_with_a_finding_gives_no_tree(ctest_t *test) {
    core_str_t broken = designcheck_kit_replace((designcheck_edit_buf){edited_buf, sizeof edited_buf}, designcheck_kit_root_design(),
                                                "one person yes", "one person unknown not sure");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), broken},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 3u), 1u);
    CHECK(test, !designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK_EQ_U64(test, core_buf_len(&designcheck_kit_buf), 0u);
}

static void t_one_no_is_a_no_for_the_whole(ctest_t *test) {
    run_sound_three(test);
    CHECK(test, designcheck_kit_state.has_one_no);
    CHECK(test, designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("one person no shared ticket list across doors\n"));
}

static void t_the_order_names_the_last_level_first(ctest_t *test) {
    run_sound_three(test);
    CHECK(test, designcheck_write_order(&designcheck_kit_state, &designcheck_kit_buf));
    core_str_t out = core_buf_str(&designcheck_kit_buf);
    size_t pos_leaf = core_str_find(out, core_str_from_cstr("level 2 door.entry.book"));
    size_t pos_mid = core_str_find(out, core_str_from_cstr("level 1 door.entry "));
    size_t pos_root = core_str_find(out, core_str_from_cstr("level 0 door "));
    CHECK(test, pos_leaf != CORE_NPOS && pos_mid != CORE_NPOS && pos_root != CORE_NPOS);
    CHECK(test, pos_leaf < pos_mid && pos_mid < pos_root);
    CHECK(test, designcheck_kit_contains("early door.entry.book\n"));
}

static void t_a_part_of_low_risk_never_starts_early(ctest_t *test) {
    core_str_t calm = designcheck_kit_replace((designcheck_edit_buf){edited_buf, sizeof edited_buf}, designcheck_kit_leaf_design(), "risk high",
                                              "risk low");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), calm},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 3u), 0u);
    CHECK(test, designcheck_write_order(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, designcheck_kit_contains("level 2 door.entry.book low\n"));
    CHECK(test, !designcheck_kit_contains("early"));
}

static void check_no_control_sign(ctest_t *test) {
    core_str_t text = core_buf_str(&designcheck_kit_buf);
    uint32_t controls = 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        controls += (byte < 0x20u && byte != '\n') || byte == 0x7fu || byte == 0xc2u ? 1u : 0u;
    }
    CHECK_EQ_U64(test, controls, 0u);
    CHECK(test, designcheck_kit_contains("bad name [2J .design"));
    designcheck_kit_fresh_buf();
}

static void check_file_name_in_every_output(ctest_t *test) {
    core_str_t undecided = designcheck_kit_replace((designcheck_edit_buf){edited_buf, sizeof edited_buf}, designcheck_kit_root_design(),
                                                   "one person yes", "one person unknown not sure");
    designcheck_input_file files[] = {{core_str_from_cstr("bad\x1bname\xc2\x9b[2J\x7f.design"), undecided}};
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 1u), 1u);
    CHECK(test, designcheck_write_plain(&designcheck_kit_state, &designcheck_kit_buf));
    check_no_control_sign(test);
    CHECK(test, designcheck_write_json(&designcheck_kit_state, &designcheck_kit_buf));
    check_no_control_sign(test);
    CHECK(test, designcheck_write_rules(&designcheck_kit_state, &designcheck_kit_buf));
    check_no_control_sign(test);
}

static void t_words_from_a_file_cannot_change_the_terminal(ctest_t *test) {
    static const char dirty[] = "name\x1b[31m\r\n\t\x7f\xc2\x85" "ok";
    (void)core_buf_init(&designcheck_kit_buf, designcheck_kit_out, sizeof designcheck_kit_out);
    designcheck_put_safe(&designcheck_kit_buf, (core_str_t){dirty, sizeof dirty - 1u});
    CHECK(test, core_str_eq(core_buf_str(&designcheck_kit_buf), core_str_from_cstr("name [31m     ok")));
    designcheck_input_file files[] = {
        {core_str_from_cstr("bad\x1bname.design"), core_str_from_cstr("form 1\nkind design\nunknown\n")},
    };
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, 1u), 2u);
    (void)core_buf_init(&designcheck_kit_buf, designcheck_kit_out, sizeof designcheck_kit_out);
    CHECK(test, designcheck_write_error(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK(test, core_str_find(core_buf_str(&designcheck_kit_buf), core_str_from_cstr("\x1b")) == CORE_NPOS);
    CHECK(test, designcheck_kit_contains("bad name.design:3:"));
    check_file_name_in_every_output(test);
}

CTEST_SUITE("designcheck_output",
            {"rules_are_printed_with_their_numbers", t_rules_are_printed_with_their_numbers},
            {"the_tree_names_every_part_with_the_hash_of_its_file", t_the_tree_names_every_part_with_the_hash_of_its_file},
            {"tree_hash_covers_all_64_long_names", t_tree_hash_covers_all_64_long_names},
            {"tree_hash_refuses_overflow", t_tree_hash_refuses_overflow},
            {"distinct_external_partners_and_unknown_senders", t_distinct_external_partners_and_unknown_senders},
            {"tree_and_order_errors_explain_why", t_tree_and_order_errors_explain_why},
            {"a_folder_with_a_finding_gives_no_tree", t_a_folder_with_a_finding_gives_no_tree},
            {"one_no_is_a_no_for_the_whole", t_one_no_is_a_no_for_the_whole},
            {"the_order_names_the_last_level_first", t_the_order_names_the_last_level_first},
            {"a_part_of_low_risk_never_starts_early", t_a_part_of_low_risk_never_starts_early},
            {"words_from_a_file_cannot_change_the_terminal", t_words_from_a_file_cannot_change_the_terminal})
