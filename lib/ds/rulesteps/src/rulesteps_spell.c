#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

core_str_t rulesteps_finish_buf(rulesteps_words *words, const core_buf_t *buffer) {
    size_t length = core_buf_len(buffer);
    size_t room = RULESTEPS_TEXT_BYTES - words->text_bytes;
    if (core_buf_overflow(buffer) || length > room) {
        words->full = true;
        return (core_str_t){0};
    }
    words->text_bytes += length & UINT32_MAX;
    return core_buf_str(buffer);
}

core_str_t rulesteps_save_str(rulesteps_words *words, core_str_t text) {
    core_buf_t buffer = {0};
    size_t room = RULESTEPS_TEXT_BYTES - words->text_bytes;
    core_buf_start(&buffer, words->texts + words->text_bytes, room);
    core_buf_put_str(&buffer, text);
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_save_cstr(rulesteps_words *words, const char *text) {
    return rulesteps_save_str(words, core_str_from_cstr(text));
}

core_str_t rulesteps_save_u64(rulesteps_words *words, uint64_t number) {
    core_buf_t buffer = {0};
    size_t room = RULESTEPS_TEXT_BYTES - words->text_bytes;
    core_buf_start(&buffer, words->texts + words->text_bytes, room);
    core_buf_put_u64(&buffer, number);
    return rulesteps_finish_buf(words, &buffer);
}

void rulesteps_push_arg(rulesteps_words *words, core_str_t text) {
    if (words->argument_count >= RULESTEPS_WORDS) {
        words->full = true;
        return;
    }
    words->arguments[words->argument_count] = text;
    words->argument_count++;
}

void rulesteps_push_input(rulesteps_words *words, core_str_t text) {
    if (words->input_count >= RULESTEPS_WORDS) {
        words->full = true;
        return;
    }
    words->inputs[words->input_count] = text;
    words->input_count++;
}

void rulesteps_push_output(rulesteps_words *words, core_str_t text) {
    if (words->output_count >= RULESTEPS_OUTPUTS) {
        words->full = true;
        return;
    }
    words->outputs[words->output_count] = text;
    words->output_count++;
}

static void put_make_option(const rulesteps *steps, rulesteps_words *words, uint32_t place, core_str_t value) {
    rulesteps_put_flags(steps, words, place, RULESTEPS_MAKE);
    rulesteps_push_arg(words, value);
}

enum { EMBED_BYTES_USUAL = 1048576 };

static void put_make_fields(const rulesteps *steps, uint32_t target, core_str_t source, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    const buildgraph_setting *symbol = rulesteps_find_setting(graph, target, "symbol");
    const buildgraph_setting *max_bytes = rulesteps_find_setting(graph, target, "max_bytes");
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_SYMBOL,
                    symbol == NULL ? (core_str_t){0} : rulesteps_save_str(words, buildgraph_text(graph, symbol->text)));
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_MAX_BYTES,
                    rulesteps_save_u64(words, max_bytes == NULL ? EMBED_BYTES_USUAL : max_bytes->number));
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_HEADER, rulesteps_path_header_arg(words, graph, target));
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_SOURCE, source);
}

static void put_make_outputs(const rulesteps *steps, uint32_t target, core_str_t source, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    const buildgraph_setting *nul = rulesteps_find_setting(graph, target, "nul");
    core_str_t out_header = rulesteps_path_made(words, graph, target, ".h");
    core_str_t out_source = rulesteps_path_made(words, graph, target, ".c");
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_OUT_HEADER, out_header);
    put_make_option(steps, words, RULESTEPS_FLAG_MAKE_OUT_SOURCE, out_source);
    if (nul != NULL && nul->number != 0u) rulesteps_put_flags(steps, words, RULESTEPS_FLAG_MAKE_NUL, RULESTEPS_MAKE);
    rulesteps_push_input(words, source);
    rulesteps_push_input(words, rulesteps_path_bin2c());
    rulesteps_push_output(words, out_header);
    rulesteps_push_output(words, out_source);
}

static bool spell_make(const rulesteps *steps, uint32_t step, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    uint32_t target = steps->steps[step].target;
    const buildgraph_target *row = &graph->targets[target];
    core_str_t source;
    if (row->own_count == 0u) return false;
    source = rulesteps_save_str(words, buildgraph_text(graph, graph->files[graph->owns[row->first_own].file].path));
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_MAKE_HEAD, RULESTEPS_MAKE);
    put_make_fields(steps, target, source, words);
    put_make_outputs(steps, target, source, words);
    return !words->full;
}

static bool put_reach_inputs(const rulesteps *steps, const rulesteps_step *row,
                             rulesteps_work *work, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    bool sees_mbedtls;
    (void)rulesteps_reach(steps, row->target, row->file, work);
    sees_mbedtls = rulesteps_nodes_have(work, RULESTEPS_MBEDTLS);
    for (uint32_t index = 0; index < work->file_count; index++) {
        core_str_t path = buildgraph_text(graph, graph->files[work->files[index]].path);
        rulesteps_push_input(words, rulesteps_save_str(words, path));
    }
    for (uint32_t index = 0; index < work->made_count; index++) {
        rulesteps_push_input(words, rulesteps_path_made(words, graph, work->made[index], ".h"));
    }
    if (graph->targets[row->target].kind == BUCKREAD_TEST) {
        rulesteps_push_input(words, rulesteps_path_ctest_file(0u, true));
    }
    if (sees_mbedtls) rulesteps_push_input(words, rulesteps_path_mbedtls_include());
    return sees_mbedtls;
}

static core_str_t compile_inputs(const rulesteps *steps, const rulesteps_step *row, rulesteps_words *words) {
    const buildgraph *graph = steps->ask.graph;
    if (row->target == RULESTEPS_CTEST) {
        core_str_t source = rulesteps_path_ctest_file(row->file, false);
        rulesteps_push_input(words, source);
        rulesteps_push_input(words, rulesteps_path_ctest_file(0u, true));
        rulesteps_push_input(words, rulesteps_path_ctest_file(1u, true));
        return source;
    }
    if (row->file == BUILDGRAPH_NONE) {
        core_str_t source = rulesteps_path_made(words, graph, row->target, ".c");
        rulesteps_push_input(words, source);
        rulesteps_push_input(words, rulesteps_path_made(words, graph, row->target, ".h"));
        return source;
    }
    return rulesteps_save_str(words, buildgraph_text(graph, graph->files[row->file].path));
}

static bool spell_compile(const rulesteps *steps, uint32_t step, rulesteps_work *work, rulesteps_words *words) {
    const rulesteps_step *row = &steps->steps[step];
    bool sees_mbedtls = false;
    core_str_t source = compile_inputs(steps, row, words);
    core_str_t object = rulesteps_path_object(words, steps, row->target, row->file);
    if (row->target < RULESTEPS_CTEST && row->file != BUILDGRAPH_NONE) {
        sees_mbedtls = put_reach_inputs(steps, row, work, words);
    }
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_HEAD, RULESTEPS_COMPILE);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_OUTPUT, RULESTEPS_COMPILE);
    rulesteps_push_arg(words, object);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_FIRST, RULESTEPS_COMPILE);
    if (sees_mbedtls) rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_GIVEN, RULESTEPS_COMPILE);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_MODE, RULESTEPS_COMPILE);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_SEALED, RULESTEPS_COMPILE);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_COMPILE_SOURCE, RULESTEPS_COMPILE);
    rulesteps_push_arg(words, source);
    rulesteps_push_output(words, object);
    return !words->full;
}

static bool spell_pack(const rulesteps *steps, uint32_t step, rulesteps_words *words) {
    uint32_t target = steps->steps[step].target;
    uint32_t first = rulesteps_first_object_step(steps, target);
    core_str_t archive = rulesteps_path_archive(words, steps, target);
    rulesteps_put_flags(steps, words, RULESTEPS_FLAG_PACK_HEAD, RULESTEPS_PACK);
    rulesteps_push_arg(words, archive);
    for (uint32_t own = first; own < step; own++) {
        core_str_t object = rulesteps_path_object(words, steps, target, steps->steps[own].file);
        rulesteps_push_arg(words, object);
        rulesteps_push_input(words, object);
    }
    rulesteps_push_output(words, archive);
    return !words->full;
}

bool rulesteps_spell(const rulesteps *steps, uint32_t step, rulesteps_work *work, rulesteps_words *words) {
    uint32_t kind;
    if (steps == NULL || work == NULL || words == NULL || step >= steps->step_count) return false;
    words->argument_count = 0u;
    words->input_count = 0u;
    words->output_count = 0u;
    words->text_bytes = 0u;
    words->full = false;
    kind = steps->steps[step].kind;
    if (kind == RULESTEPS_MAKE) return spell_make(steps, step, words);
    if (kind == RULESTEPS_COMPILE) return spell_compile(steps, step, work, words);
    if (kind == RULESTEPS_PACK) return spell_pack(steps, step, words);
    rulesteps_spell_line(steps, step, work, words);
    return !words->full;
}
