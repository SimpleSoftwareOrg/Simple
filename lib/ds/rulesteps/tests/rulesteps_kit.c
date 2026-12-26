#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/rulesteps/tests/rulesteps_kit.h"
#include "lib/fmt/sha256/sha256.h"

static rulesteps_work g_kit_work;

static int compare_str(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0u ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? -1 : 1;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

static void refresh_entry(rulesteps_kit_tree *tree, uint32_t index) {
    const rulesteps_kit_file *file = &tree->files[index];
    tree->entries[index].path = file->path;
    (void)sha256_of(file->text.ptr, file->text.len, tree->entries[index].content.bytes);
}

static void put_entry(rulesteps_kit_tree *tree, core_str_t path, core_str_t text) {
    uint32_t index = 0u;
    while (index < tree->count && compare_str(tree->files[index].path, path) < 0) index++;
    if (index < tree->count && core_str_eq(tree->files[index].path, path)) {
        tree->files[index].text = text;
        refresh_entry(tree, index);
        return;
    }
    if (tree->count >= RULESTEPS_KIT_FILES) return;
    for (uint32_t move = tree->count; move > index; move--) {
        tree->files[move] = tree->files[move - 1u];
        tree->entries[move] = tree->entries[move - 1u];
    }
    tree->files[index].path = path;
    tree->files[index].text = text;
    tree->count++;
    refresh_entry(tree, index);
}

void rulesteps_kit_clear(rulesteps_kit_tree *tree) {
    memset(tree, 0, sizeof *tree);
}

void rulesteps_kit_set(rulesteps_kit_tree *tree, const char *path, const char *text) {
    put_entry(tree, core_str_from_cstr(path), core_str_from_cstr(text));
}

bool rulesteps_kit_write(rulesteps_kit_tree *tree, const char *path, core_str_t text) {
    char *place;
    if (text.len > RULESTEPS_KIT_STORAGE - tree->used) return false;
    place = tree->storage + tree->used;
    if (text.len > 0u) memcpy(place, text.ptr, text.len);
    tree->used += text.len;
    put_entry(tree, core_str_from_cstr(path), (core_str_t){place, text.len});
    return true;
}

static void base_part_one(rulesteps_kit_tree *tree) {
    rulesteps_kit_clear(tree);
    rulesteps_kit_set(tree, "lib/low/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_library(name = \"low\", srcs = [\"src/low.c\", \"src/more.c\"], "
                      "headers = [\"low.h\", \"src/inner.h\"], system_libs = [\"pthread\"])\n"
                      "c_library(name = \"kit\", srcs = [\"tests/kit.c\"], "
                      "headers = [\"tests/kit.h\"], exported_deps = [\":low\"])\n"
                      "c_test(name = \"low_test\", srcs = [\"tests/low_test.c\"], deps = [\":kit\"])\n"
                      "c_fuzz(name = \"low_fuzz\", srcs = [\"tests/low_fuzz.c\"], deps = [\":kit\"])\n");
    rulesteps_kit_set(tree, "lib/low/low.h", "#include \"lib/shape/shape.h\"\n");
    rulesteps_kit_set(tree, "lib/low/src/inner.h", "\n");
    rulesteps_kit_set(tree, "lib/low/src/low.c", "#include \"inner.h\"\n#include \"lib/low/low.h\"\n");
    rulesteps_kit_set(tree, "lib/low/src/more.c", "#include <stdint.h>\n");
    rulesteps_kit_set(tree, "lib/low/tests/kit.h", "#include \"lib/low/low.h\"\n");
    rulesteps_kit_set(tree, "lib/low/tests/kit.c", "#include \"kit.h\"\n");
    rulesteps_kit_set(tree, "lib/low/tests/low_test.c",
                      "#include \"ctest/ctest.h\"\n#include \"lib/low/tests/kit.h\"\n");
    rulesteps_kit_set(tree, "lib/low/tests/low_fuzz.c", "#include \"lib/low/tests/kit.h\"\n");
}

static void base_part_two(rulesteps_kit_tree *tree) {
    rulesteps_kit_set(tree, "lib/shape/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_library(name = \"shape\", headers = [\"shape.h\"])\n");
    rulesteps_kit_set(tree, "lib/shape/shape.h", "\n");
    rulesteps_kit_set(tree, "lib/words/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_embed(name = \"words\", src = \"words.txt\", symbol = \"words\", "
                      "max_bytes = 100, nul = True)\n"
                      "c_embed(name = \"plain\", src = \"words.txt\", symbol = \"plain\")\n");
    rulesteps_kit_set(tree, "lib/words/words.txt", "ten");
}

static void base_part_three(rulesteps_kit_tree *tree) {
    rulesteps_kit_set(tree, "lib/net/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_library(name = \"net\", srcs = [\"net.c\"], headers = [\"net.h\"], "
                      "deps = [\"//lib/low\", \"//lib/words\", \"gate//third_party/mbedtls:mbedtls\"])\n");
    rulesteps_kit_set(tree, "lib/net/net.h", "\n");
    rulesteps_kit_set(tree, "lib/net/net.c",
                      "#include \"lib/net/net.h\"\n#include \"lib/words/words.h\"\n#include \"mbedtls/ssl.h\"\n");
    rulesteps_kit_set(tree, "app/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_binary(name = \"app\", srcs = [\"main.c\"], deps = [\"//lib/net\", \"//lib/shape\"])\n");
    rulesteps_kit_set(tree, "app/main.c",
                      "#include \"lib/net/net.h\"\n#include \"lib/words/words.h\"\n#include \"lib/low/low.h\"\n");
}

void rulesteps_kit_base(rulesteps_kit_tree *tree) {
    base_part_one(tree);
    base_part_two(tree);
    base_part_three(tree);
}

static bool kit_read(void *context, core_str_t path, core_str_t *text) {
    const rulesteps_kit_tree *tree = context;
    for (uint32_t index = 0u; index < tree->count; index++) {
        if (!core_str_eq(tree->files[index].path, path)) continue;
        *text = tree->files[index].text;
        return true;
    }
    return false;
}

buildgraph_answer rulesteps_kit_make(buildgraph *graph, rulesteps_kit_tree *tree, buildgraph_work *work) {
    buildgraph_source source = {tree->entries, tree->count, {0}, tree, kit_read};
    return buildgraph_make(graph, NULL, &source, work);
}

void rulesteps_kit_close(const buildgraph *graph, buildgraph_mode mode, buildgraph_set *set) {
    buildgraph_start(set);
    for (uint32_t target = 0u; target < graph->target_count; target++) {
        if (mode == BUILDGRAPH_FUZZ && graph->targets[target].kind != BUCKREAD_FUZZ) continue;
        buildgraph_add(set, target);
    }
    buildgraph_add_needs(graph, set);
}

rulesteps_code rulesteps_kit_steps(rulesteps *steps, const buildgraph *graph, const buildgraph_set *set,
                                   buildgraph_mode mode) {
    rulesteps_ask ask = {graph, set, mode, RULESTEPS_RUNS};
    return rulesteps_make(steps, &ask, &g_kit_work);
}

core_str_t rulesteps_kit_label(const buildgraph *graph, uint32_t node, core_buf_t *buffer) {
    core_str_t package;
    core_str_t name;
    if (node == RULESTEPS_CTEST) {
        core_buf_put_str(buffer, core_str_from_cstr("ctest"));
        return core_buf_str(buffer);
    }
    package = buildgraph_text(graph, graph->packages[graph->targets[node].package].path);
    name = buildgraph_text(graph, graph->targets[node].name);
    core_buf_put_str(buffer, core_str_from_cstr("//"));
    core_buf_put_str(buffer, package);
    core_buf_put_char(buffer, ':');
    core_buf_put_str(buffer, name);
    return core_buf_str(buffer);
}

static const char *kind_name(uint32_t kind) {
    static const char *const names[] = {"", "make", "compile", "pack", "link", "test", "fuzz"};
    return kind < 7u ? names[kind] : "";
}

static void print_list(core_buf_t *out, const char *prefix, const core_str_t *list, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        core_buf_put_str(out, core_str_from_cstr(prefix));
        core_buf_put_str(out, list[index]);
        core_buf_put_char(out, '\n');
    }
}

static void print_step_head(core_buf_t *out, const rulesteps *steps, uint32_t index) {
    char label_bytes[256];
    core_buf_t label_buf = {0};
    (void)core_buf_init(&label_buf, label_bytes, sizeof label_bytes);
    core_buf_put_str(out, core_str_from_cstr("step "));
    core_buf_put_u64(out, index);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(kind_name(steps->steps[index].kind)));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, rulesteps_kit_label(steps->ask.graph, steps->steps[index].target, &label_buf));
    core_buf_put_char(out, '\n');
}

static void print_befores(core_buf_t *out, const rulesteps *steps, const rulesteps_step *row) {
    for (uint32_t offset = 0u; offset < row->before_count; offset++) {
        core_buf_put_str(out, core_str_from_cstr("before "));
        core_buf_put_u64(out, steps->befores[row->first_before + offset]);
        core_buf_put_char(out, '\n');
    }
}

bool rulesteps_kit_print(const rulesteps *steps, rulesteps_work *work, rulesteps_words *words, core_buf_t *out) {
    for (uint32_t index = 0u; index < steps->step_count; index++) {
        if (!rulesteps_spell(steps, index, work, words)) return false;
        print_step_head(out, steps, index);
        print_list(out, "argument ", words->arguments, words->argument_count);
        print_list(out, "input ", words->inputs, words->input_count);
        print_list(out, "output ", words->outputs, words->output_count);
        print_befores(out, steps, &steps->steps[index]);
    }
    return !core_buf_overflow(out);
}

void rulesteps_kit_sha256(core_str_t text, char hex[65]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    (void)sha256_of(text.ptr, text.len, digest);
    for (size_t index = 0u; index < SHA256_BYTES; index++) {
        hex[index * 2u] = digits[(digest[index] >> 4u) & 0x0fu];
        hex[index * 2u + 1u] = digits[digest[index] & 0x0fu];
    }
    hex[64] = '\0';
}

uint32_t rulesteps_kit_find_arg(const rulesteps_words *words, const char *wanted) {
    core_str_t needle = core_str_from_cstr(wanted);
    for (uint32_t index = 0u; index < words->argument_count; index++) {
        if (core_str_eq(words->arguments[index], needle)) return index;
    }
    return UINT32_MAX;
}

bool rulesteps_kit_has_str(const core_str_t *list, uint32_t count, const char *wanted) {
    core_str_t needle = core_str_from_cstr(wanted);
    for (uint32_t index = 0u; index < count; index++) {
        if (core_str_eq(list[index], needle)) return true;
    }
    return false;
}

bool rulesteps_kit_same_label(const buildgraph *graph, uint32_t node, const char *wanted) {
    char bytes[256];
    core_buf_t buffer = {0};
    (void)core_buf_init(&buffer, bytes, sizeof bytes);
    return core_str_eq(rulesteps_kit_label(graph, node, &buffer), core_str_from_cstr(wanted));
}

uint32_t rulesteps_kit_step_of(const rulesteps *steps, uint32_t kind, const char *label) {
    for (uint32_t index = 0u; index < steps->step_count; index++) {
        if (steps->steps[index].kind != kind) continue;
        if (rulesteps_kit_same_label(steps->ask.graph, steps->steps[index].target, label)) return index;
    }
    return UINT32_MAX;
}
