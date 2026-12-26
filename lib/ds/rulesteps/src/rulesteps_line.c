#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

static void put_link_prefix(const rulesteps *steps, uint32_t target, core_str_t binary, rulesteps_words *words) {
    core_str_t listing = rulesteps_path_place(words, steps, target, core_str_from_cstr("needed.txt"));
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_SHELL_HEAD, RULESTEPS_LINK);
    rulesteps_push_arg(words, rulesteps_save_cstr(words, rulesteps_script_link));
    rulesteps_push_arg(words, core_str_from_cstr("link"));
    rulesteps_push_arg(words, binary);
    rulesteps_push_arg(words, listing);
    rulesteps_push_arg(words, rulesteps_path_tools_bin());
    rulesteps_push_output(words, binary);
    rulesteps_push_output(words, listing);
}

static void put_test_prefix(const rulesteps *steps, uint32_t target, core_str_t binary, rulesteps_words *words) {
    core_str_t results = rulesteps_path_place(words, steps, target, core_str_from_cstr("results.jsonl"));
    core_str_t report = rulesteps_path_place(words, steps, target, core_str_from_cstr("san_report.txt"));
    core_str_t listing = rulesteps_path_place(words, steps, target, core_str_from_cstr("needed.txt"));
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_SHELL_HEAD, RULESTEPS_TEST);
    rulesteps_push_arg(words, rulesteps_save_cstr(words, rulesteps_script_test));
    rulesteps_push_arg(words, core_str_from_cstr("test"));
    rulesteps_push_arg(words, binary);
    rulesteps_push_arg(words, results);
    rulesteps_push_arg(words, report);
    rulesteps_push_arg(words, listing);
    rulesteps_push_arg(words, rulesteps_path_tools_bin());
    rulesteps_push_output(words, results);
    rulesteps_push_output(words, report);
    rulesteps_push_output(words, listing);
}

static void put_fuzz_prefix(const rulesteps *steps, uint32_t target, core_str_t binary, rulesteps_words *words) {
    core_str_t verdict = rulesteps_path_place(words, steps, target, core_str_from_cstr("verdict"));
    core_str_t crash = rulesteps_path_place(words, steps, target, core_str_from_cstr("crash"));
    core_str_t report = rulesteps_path_place(words, steps, target, core_str_from_cstr("report.txt"));
    core_str_t listing = rulesteps_path_place(words, steps, target, core_str_from_cstr("needed.txt"));
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_SHELL_HEAD, RULESTEPS_FUZZ);
    rulesteps_push_arg(words, rulesteps_save_cstr(words, rulesteps_script_fuzz));
    rulesteps_push_arg(words, core_str_from_cstr("fuzz"));
    rulesteps_push_arg(words, binary);
    rulesteps_push_arg(words, verdict);
    rulesteps_push_arg(words, crash);
    rulesteps_push_arg(words, report);
    rulesteps_push_arg(words, listing);
    rulesteps_push_arg(words, rulesteps_path_tools_bin());
    rulesteps_push_arg(words, rulesteps_save_u64(words, steps->ask.runs));
    rulesteps_push_output(words, verdict);
    rulesteps_push_output(words, crash);
    rulesteps_push_output(words, report);
    rulesteps_push_output(words, listing);
}

static void put_archives(const rulesteps *steps, uint32_t kind, const rulesteps_work *work, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    for (uint32_t index = 0; index < work->node_count; index++) {
        uint32_t node = work->nodes[index];
        if (node == RULESTEPS_MBEDTLS || steps->last[node] != BUILDGRAPH_NONE) {
            core_str_t archive = rulesteps_path_archive(words, steps, node);
            rulesteps_push_arg(words, archive);
            rulesteps_push_input(words, archive);
        }
        if (node < RULESTEPS_CTEST && rulesteps_has_setting(graph, node, "system_libs")) {
            rulesteps_put_flags(steps, words, RULESTEPS_FLAG_LINK_THREAD, kind);
        }
    }
}

static void put_prefix(const rulesteps *steps, const rulesteps_step *row, core_str_t binary, rulesteps_words *words) {
    if (row->kind == RULESTEPS_LINK) put_link_prefix(steps, row->target, binary, words);
    else if (row->kind == RULESTEPS_TEST) put_test_prefix(steps, row->target, binary, words);
    else put_fuzz_prefix(steps, row->target, binary, words);
}

void rulesteps_spell_line(const rulesteps *steps, uint32_t step, rulesteps_work *work, rulesteps_words *words) {
    const rulesteps_step *row = &steps->steps[step];
    uint32_t target = row->target;
    uint32_t first = rulesteps_first_object_step(steps, target);
    core_str_t binary = rulesteps_path_place(words, steps, target, rulesteps_target_name(steps->ask.graph, target));
    put_prefix(steps, row, binary, words);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_LINK_HEAD, row->kind);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_LINK_OUTPUT, row->kind);
    rulesteps_push_arg(words, binary);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_LINK_MODE, row->kind);
    for (uint32_t own = first; own < step; own++) {
        core_str_t object = rulesteps_path_object(words, steps, target, steps->steps[own].file);
        rulesteps_push_arg(words, object);
        rulesteps_push_input(words, object);
    }
    rulesteps_walk(steps, target, false, work);
    put_archives(steps, row->kind, work, words);
    rulesteps_push_input(words, rulesteps_path_needed_check());
}
