#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

static char fault_buf_a[4096];
static char fault_buf_b[4096];
static char fault_buf_c[4096];

static designcheck_edit_buf buf_a = {fault_buf_a, sizeof fault_buf_a};
static designcheck_edit_buf buf_b = {fault_buf_b, sizeof fault_buf_b};
static designcheck_edit_buf buf_c = {fault_buf_c, sizeof fault_buf_c};

typedef struct fault_expect {
    const char *file;
    uint32_t line;
    const char *rule;
    const char *text;
} fault_expect;

static void check_one_rule(ctest_t *test, const designcheck_input_file *files, uint32_t count, fault_expect want) {
    int code = designcheck_kit_run(files, count);
    CHECK_EQ_U64(test, (uint64_t)code, 1u);
    CHECK_EQ_STR(test, designcheck_kit_message(want.file, want.line, want.rule), want.text);
}

static void t_planted_own_ancestor(ctest_t *test) {
    core_str_t cycle = designcheck_kit_replace(buf_a, designcheck_kit_mid_design(), "child door.entry.book\n", "child door\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), cycle},
    };
    check_one_rule(test, files, 2u, (fault_expect){"door.design", 11u, "own_ancestor",
                                             "the part door stands above itself through this line"});
}

static void t_planted_empty(ctest_t *test) {
    core_str_t empty = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                               "in door.scan from door.entry\nout door.refused to record\non door.scan gives door.refused\n", "");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), empty},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 3u, "empty",
                                             "the part door.entry.book has no event that comes in or goes out"});
}

static void t_planted_last_with_children(ctest_t *test) {
    core_str_t last_mid = designcheck_kit_replace(buf_a, designcheck_kit_mid_design(), "child door.entry.book\n", "module systems/door/entry\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), last_mid},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    check_one_rule(test, files, 3u, (fault_expect){"entry.design", 11u, "last_with_children",
                                             "the part door.entry has a module, but other parts stand below it"});
}

static void t_planted_upper_outside(ctest_t *test) {
    core_str_t upper_out = designcheck_kit_replace(buf_a, designcheck_kit_mid_design(),
                                                   "child door.entry.book\n", "child door.entry.book\noutside hardware\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), upper_out},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    check_one_rule(test, files, 3u, (fault_expect){"entry.design", 12u, "upper_outside",
                                             "the part door.entry touches the outside, but only a part with a module may do that"});
}

static void t_planted_no_sender(ctest_t *test) {
    core_str_t no_sender = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                   "in door.scan from door.entry\n", "in door.scan from door.other\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), no_sender},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 6u, "no_sender",
                                             "the event door.scan comes in here from door.other, but the folder has no part door.other"});
}

static void t_planted_no_receiver(ctest_t *test) {
    core_str_t no_recv = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                 "out door.refused to record\n", "out door.ping to door.entry\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), no_recv},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 7u, "no_receiver",
                                             "the event door.ping goes out here to door.entry, but door.entry does not take it from here"});
}

static void t_planted_no_child_takes(ctest_t *test) {
    core_str_t no_child_in = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                     "in door.scan from door.entry\n", "in door.scan from scanner\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), no_child_in},
    };
    check_one_rule(test, files, 3u, (fault_expect){"entry.design", 6u, "no_child_takes",
                                             "the event door.scan comes in here, but no part below door.entry takes it from door.entry"});
}

static void t_planted_no_child_sends(ctest_t *test) {
    core_str_t root_out = designcheck_kit_replace(buf_c, designcheck_kit_root_design(),
                                                  "out door.refused to record\n", "out door.refused to outside\n");
    core_str_t mid_out = designcheck_kit_replace(buf_a, designcheck_kit_mid_design(),
                                                 "out door.refused to record\n", "out door.refused to door\n");
    core_str_t leaf_rec = designcheck_kit_replace(buf_b, designcheck_kit_leaf_design(),
                                                  "out door.refused to record\n", "out door.ping to record\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), root_out},
        {core_str_from_cstr("entry.design"), mid_out},
        {core_str_from_cstr("book.design"), leaf_rec},
    };
    check_one_rule(test, files, 3u, (fault_expect){"entry.design", 7u, "no_child_sends",
                                             "the event door.refused goes out here, but no part below door.entry sends it to door.entry"});
}

static void t_planted_other_layout(ctest_t *test) {
    core_str_t bad_layout = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                    "event door.scan draft ticket:u64\n", "event door.scan draft ticket:u32\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), bad_layout},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 6u, "other_layout",
                                             "the event door.scan has other fields or types here than in door.entry"});
}

static void t_planted_second_sender(ctest_t *test) {
    core_str_t second = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                "out door.refused to record\n", "out door.scan to record\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), second},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 7u, "second_sender",
                                             "the event door.scan is sent here, but it also comes in from outside"});
}

static void t_planted_ring(ctest_t *test) {
    core_str_t ring_leaf = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                   "on door.scan gives door.refused\n", "on door.scan gives door.scan\n");
    core_str_t ring_inside = designcheck_kit_replace(buf_b, ring_leaf, "outside scanner hardware\n", "");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), ring_inside},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 8u, "ring",
                                             "the event door.scan starts itself again through this line"});
}

static void t_each_planted_fault_names_file_and_line(ctest_t *test) {
    t_planted_own_ancestor(test);
    t_planted_empty(test);
    t_planted_last_with_children(test);
    t_planted_upper_outside(test);
    t_planted_no_sender(test);
    t_planted_no_receiver(test);
    t_planted_no_child_takes(test);
    t_planted_no_child_sends(test);
    t_planted_other_layout(test);
    t_planted_second_sender(test);
    t_planted_ring(test);
}

static void t_other_layout_on_recorded_line(ctest_t *test) {
    core_str_t bad_rec = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                 "event door.refused draft ticket:u64\n", "event door.refused draft ticket:u32\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), bad_rec},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 7u, "other_layout",
                                             "the event door.refused has other fields or types here than in door.entry"});
    CHECK(test, !designcheck_kit_has_finding("book.design", 3u, "other_layout"));
}

static void t_other_layout_on_edge_out_line(ctest_t *test) {
    static const char root_edge[] =
        "form 1\nkind design\nname door\ngoal Root.\none person yes\n"
        "in door.scan from scanner\nout door.reply to record\non door.scan gives door.reply\n"
        "event door.reply draft ticket:u64\nchild door.entry\nrisk low ok\n";
    static const char mid_edge[] =
        "form 1\nkind design\nname door.entry\ngoal Mid.\none person yes\n"
        "in door.scan from door\nout door.reply to door\non door.scan gives door.reply\n"
        "event door.reply draft ticket:u32\nmodule systems/door/entry\nrisk low ok\n";
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), core_str_from_cstr(root_edge)},
        {core_str_from_cstr("entry.design"), core_str_from_cstr(mid_edge)},
    };
    check_one_rule(test, files, 2u, (fault_expect){"entry.design", 7u, "other_layout",
                                             "the event door.reply has other fields or types here than in door"});
    CHECK(test, !designcheck_kit_has_finding("entry.design", 3u, "other_layout"));
}

static void t_no_receiver_skips_recorded_line(ctest_t *test) {
    core_str_t bad_out = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                 "out door.refused to record\n", "out door.refused to record\nout door.refused to ghost\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), bad_out},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 8u, "no_receiver",
                                             "the event door.refused goes out here to ghost, but the folder has no part ghost"});
    CHECK(test, !designcheck_kit_has_finding("book.design", 7u, "no_receiver"));
}

static void t_no_sender_skips_valid_in_line(ctest_t *test) {
    core_str_t bad_in = designcheck_kit_replace(buf_a, designcheck_kit_leaf_design(),
                                                "in door.scan from door.entry\n", "in door.scan from door.entry\nin door.scan from ghost\n");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), designcheck_kit_root_design()},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), bad_in},
    };
    check_one_rule(test, files, 3u, (fault_expect){"book.design", 7u, "no_sender",
                                             "the event door.scan comes in here from ghost, but the folder has no part ghost"});
    CHECK(test, !designcheck_kit_has_finding("book.design", 6u, "no_sender"));
}

static void t_one_person_unknown_is_a_finding(ctest_t *test) {
    core_str_t unk = designcheck_kit_replace(buf_a, designcheck_kit_root_design(),
                                             "one person yes", "one person unknown not decided yet");
    designcheck_input_file files[] = {
        {core_str_from_cstr("door.design"), unk},
        {core_str_from_cstr("entry.design"), designcheck_kit_mid_design()},
        {core_str_from_cstr("book.design"), designcheck_kit_leaf_design()},
    };
    check_one_rule(test, files, 3u, (fault_expect){"door.design", 5u, "one_person_unknown",
                                             "one person must be decided before building"});
}

CTEST_SUITE("designcheck_faults",
            {"each_planted_fault_names_file_and_line", t_each_planted_fault_names_file_and_line},
            {"planted_own_ancestor", t_planted_own_ancestor},
            {"planted_empty", t_planted_empty},
            {"planted_last_with_children", t_planted_last_with_children},
            {"planted_upper_outside", t_planted_upper_outside},
            {"planted_no_sender", t_planted_no_sender},
            {"planted_no_receiver", t_planted_no_receiver},
            {"planted_no_child_takes", t_planted_no_child_takes},
            {"planted_no_child_sends", t_planted_no_child_sends},
            {"planted_other_layout", t_planted_other_layout},
            {"planted_second_sender", t_planted_second_sender},
            {"planted_ring", t_planted_ring},
            {"other_layout_on_recorded_line", t_other_layout_on_recorded_line},
            {"other_layout_on_edge_out_line", t_other_layout_on_edge_out_line},
            {"no_receiver_skips_recorded_line", t_no_receiver_skips_recorded_line},
            {"no_sender_skips_valid_in_line", t_no_sender_skips_valid_in_line},
            {"one_person_unknown_is_a_finding", t_one_person_unknown_is_a_finding})
