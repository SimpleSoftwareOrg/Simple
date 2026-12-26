#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

core_str_t rulesteps_mode_folder(buildgraph_mode mode) {
    if (mode == BUILDGRAPH_SANITIZER) return core_str_from_cstr("san");
    if (mode == BUILDGRAPH_FUZZ) return core_str_from_cstr("fuzz");
    return core_str_from_cstr("release");
}

core_str_t rulesteps_target_package(const buildgraph *graph, uint32_t node) {
    if (node == RULESTEPS_CTEST) return core_str_from_cstr("gate/ctest");
    return buildgraph_text(graph, graph->packages[graph->targets[node].package].path);
}

core_str_t rulesteps_target_name(const buildgraph *graph, uint32_t node) {
    if (node == RULESTEPS_CTEST) return core_str_from_cstr("ctest");
    return buildgraph_text(graph, graph->targets[node].name);
}

static core_buf_t start_buf(rulesteps_words *words) {
    core_buf_t buffer = {0};
    size_t room = RULESTEPS_TEXT_BYTES - words->text_bytes;
    (void)core_buf_init(&buffer, words->texts + words->text_bytes, room);
    return buffer;
}

static void put_package_slash(core_buf_t *buffer, core_str_t package) {
    if (package.len == 0u) return;
    core_buf_put_str(buffer, package);
    core_buf_put_char(buffer, '/');
}

static void put_place_prefix(core_buf_t *buffer, const rulesteps *steps, uint32_t node) {
    core_str_t package = rulesteps_target_package(steps->ask.graph, node);
    core_str_t name = rulesteps_target_name(steps->ask.graph, node);
    core_buf_put_str(buffer, core_str_from_cstr("out/"));
    core_buf_put_str(buffer, rulesteps_mode_folder(steps->ask.mode));
    core_buf_put_char(buffer, '/');
    put_package_slash(buffer, package);
    core_buf_put_str(buffer, core_str_from_cstr("__"));
    core_buf_put_str(buffer, name);
    core_buf_put_str(buffer, core_str_from_cstr("__/"));
}

core_str_t rulesteps_path_place(rulesteps_words *words, const rulesteps *steps, uint32_t node, core_str_t leaf) {
    core_buf_t buffer = start_buf(words);
    put_place_prefix(&buffer, steps, node);
    core_buf_put_str(&buffer, leaf);
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_path_made(rulesteps_words *words, const buildgraph *graph, uint32_t node, const char *suffix) {
    core_buf_t buffer = start_buf(words);
    core_buf_put_str(&buffer, core_str_from_cstr("out/made/"));
    put_package_slash(&buffer, rulesteps_target_package(graph, node));
    core_buf_put_str(&buffer, rulesteps_target_name(graph, node));
    core_buf_put_str(&buffer, core_str_from_cstr(suffix));
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_path_object(rulesteps_words *words, const rulesteps *steps, uint32_t node, uint32_t file) {
    const buildgraph *graph = steps->ask.graph;
    core_buf_t buffer = start_buf(words);
    put_place_prefix(&buffer, steps, node);
    if (node == RULESTEPS_CTEST) {
        core_buf_put_str(&buffer, core_str_from_cstr(file == 0u ? "ctest.c.o" : "sanlog.c.o"));
        return rulesteps_finish_buf(words, &buffer);
    }
    if (file == BUILDGRAPH_NONE) {
        core_buf_put_str(&buffer, rulesteps_target_name(graph, node));
        core_buf_put_str(&buffer, core_str_from_cstr(".c.o"));
        return rulesteps_finish_buf(words, &buffer);
    }
    core_str_t package = rulesteps_target_package(graph, node);
    core_str_t path = buildgraph_text(graph, graph->files[file].path);
    size_t skip = package.len == 0u ? 0u : package.len + 1u;
    core_buf_put_str(&buffer, (core_str_t){path.ptr + skip, path.len - skip});
    core_buf_put_str(&buffer, core_str_from_cstr(".o"));
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_path_archive(rulesteps_words *words, const rulesteps *steps, uint32_t node) {
    core_buf_t buffer = start_buf(words);
    if (node == RULESTEPS_MBEDTLS) {
        core_buf_put_str(&buffer, core_str_from_cstr("out/given/mbedtls/"));
        core_buf_put_str(&buffer, rulesteps_mode_folder(steps->ask.mode));
        core_buf_put_str(&buffer, core_str_from_cstr("/libmbedtls.a"));
        return rulesteps_finish_buf(words, &buffer);
    }
    put_place_prefix(&buffer, steps, node);
    core_buf_put_str(&buffer, core_str_from_cstr("lib"));
    core_buf_put_str(&buffer, rulesteps_target_name(steps->ask.graph, node));
    core_buf_put_str(&buffer, core_str_from_cstr(".a"));
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_path_header_arg(rulesteps_words *words, const buildgraph *graph, uint32_t node) {
    core_buf_t buffer = start_buf(words);
    put_package_slash(&buffer, rulesteps_target_package(graph, node));
    core_buf_put_str(&buffer, rulesteps_target_name(graph, node));
    core_buf_put_str(&buffer, core_str_from_cstr(".h"));
    return rulesteps_finish_buf(words, &buffer);
}

core_str_t rulesteps_path_ctest_file(uint32_t file, bool header) {
    if (header) return core_str_from_cstr(file == 0u ? "gate/ctest/ctest.h" : "gate/ctest/sanlog.h");
    return core_str_from_cstr(file == 0u ? "gate/ctest/ctest.c" : "gate/ctest/sanlog.c");
}

core_str_t rulesteps_path_tools_bin(void) {
    return core_str_from_cstr("toolchain/llvm/bin");
}

core_str_t rulesteps_path_bin2c(void) {
    return core_str_from_cstr("gate/gate/rigor_lib/bin2c.py");
}

core_str_t rulesteps_path_needed_check(void) {
    return core_str_from_cstr("gate/toolchains/needed_check.sh");
}

core_str_t rulesteps_path_mbedtls_include(void) {
    return core_str_from_cstr("out/given/mbedtls/include");
}
