#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/buildgraph/tests/buildgraph_kit.h"
#include "lib/fmt/sha256/sha256.h"

const char buildgraph_kit_load[] =
    "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n";

static int compare_str(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? -1 : 1;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

static void refresh_entry(buildgraph_kit_tree *tree, uint32_t index) {
    const buildgraph_kit_file *file = &tree->files[index];
    tree->entries[index].path = file->path;
    if (!sha256_of(file->text.ptr, file->text.len, tree->entries[index].content.bytes)) abort();
}

static void put_entry(buildgraph_kit_tree *tree, core_str_t path, core_str_t text) {
    uint32_t index = 0;
    while (index < tree->count && compare_str(tree->files[index].path, path) < 0) index++;
    if (index < tree->count && core_str_eq(tree->files[index].path, path)) {
        tree->files[index].text = text;
        refresh_entry(tree, index);
        return;
    }
    if (tree->count >= BUILDGRAPH_KIT_FILES) return;
    for (uint32_t move = tree->count; move > index; move--) {
        tree->files[move] = tree->files[move - 1u];
        tree->entries[move] = tree->entries[move - 1u];
    }
    tree->files[index].path = path;
    tree->files[index].text = text;
    tree->count++;
    refresh_entry(tree, index);
}

void buildgraph_kit_clear(buildgraph_kit_tree *tree) {
    memset(tree, 0, sizeof *tree);
}

void buildgraph_kit_set(buildgraph_kit_tree *tree, const char *path, const char *text) {
    put_entry(tree, core_str_from_cstr(path), core_str_from_cstr(text));
}

bool buildgraph_kit_write(buildgraph_kit_tree *tree, const char *path, core_str_t text) {
    char *place;
    if (text.len > BUILDGRAPH_KIT_STORAGE - tree->used) return false;
    place = tree->storage + tree->used;
    if (text.len > 0u) memcpy(place, text.ptr, text.len);
    tree->used += text.len;
    put_entry(tree, core_str_from_cstr(path), (core_str_t){place, text.len});
    return true;
}

bool buildgraph_kit_drop(buildgraph_kit_tree *tree, const char *path) {
    core_str_t key = core_str_from_cstr(path);
    for (uint32_t index = 0; index < tree->count; index++) {
        if (!core_str_eq(tree->files[index].path, key)) continue;
        for (uint32_t move = index; move + 1u < tree->count; move++) {
            tree->files[move] = tree->files[move + 1u];
            tree->entries[move] = tree->entries[move + 1u];
        }
        tree->count--;
        return true;
    }
    return false;
}

static void base_part_one(buildgraph_kit_tree *tree) {
    buildgraph_kit_clear(tree);
    buildgraph_kit_set(tree, "README.md", "words\n");
    buildgraph_kit_set(tree, "lib/a/README.md", "words of a\n");
    buildgraph_kit_set(tree, "lib/a/a.h", "int a(void);\n");
    buildgraph_kit_set(tree, "lib/a/src/a.c", "#include \"lib/a/a.h\"\n");
    buildgraph_kit_set(tree, "lib/a/tests/a_test.c", "#include \"ctest/ctest.h\"\n#include \"lib/a/a.h\"\n");
    buildgraph_kit_set(tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"])\n"
                       "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n");
    buildgraph_kit_set(tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"b\", srcs = glob([\"src/*.c\"]), headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                       "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                       "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
}

static void base_part_two(buildgraph_kit_tree *tree) {
    buildgraph_kit_set(tree, "lib/a-b/b.h", "#include \"lib/a/a.h\"\n");
    buildgraph_kit_set(tree, "lib/a-b/src/b.c", "#include \"../b.h\"\n");
    buildgraph_kit_set(tree, "lib/a-b/src/more.c", "\n");
    buildgraph_kit_set(tree, "lib/a-b/tests/b_test.c", "#include \"lib/a-b/b.h\"\n");
    buildgraph_kit_set(tree, "lib/a-b/tests/b_fuzz.c", "#include \"lib/a-b/b.h\"\n");
    buildgraph_kit_set(tree, "lib/a/deep/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"deep\", srcs = [\"deep.c\"], deps = [\"//lib/a-b:b\"])\n"
                       "c_embed(name = \"words\", src = \"words.txt\", symbol = \"words\", max_bytes = 100)\n");
    buildgraph_kit_set(tree, "lib/a/deep/deep.c", "#include \"lib/a-b/b.h\"\n#include \"lib/a/deep/words.h\"\n");
    buildgraph_kit_set(tree, "lib/a/deep/words.txt", "ten");
    buildgraph_kit_set(tree, "lib/a1/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_binary(name = \"a1\", srcs = [\"main.c\"], deps = [\"//lib/a/deep\"])\n");
    buildgraph_kit_set(tree, "lib/a1/main.c", "int main(void) { return 0; }\n");
}

void buildgraph_kit_base(buildgraph_kit_tree *tree) {
    base_part_one(tree);
    base_part_two(tree);
}

bool buildgraph_kit_read(void *context, core_str_t path, core_str_t *text) {
    const buildgraph_kit_tree *tree = context;
    for (uint32_t index = 0; index < tree->count; index++) {
        if (core_str_eq(tree->files[index].path, path)) {
            *text = tree->files[index].text;
            return true;
        }
    }
    return false;
}

buildgraph_answer buildgraph_kit_make(buildgraph *graph, const buildgraph *old, buildgraph_kit_tree *tree,
                                      buildgraph_work *work) {
    buildgraph_source source = {tree->entries, tree->count, {0}, tree, buildgraph_kit_read};
    return buildgraph_make(graph, old, &source, work);
}

uint32_t buildgraph_kit_package(const buildgraph *graph, const char *package) {
    return buildgraph_package_at(graph, core_str_from_cstr(package));
}

uint32_t buildgraph_kit_target(const buildgraph *graph, const char *package, const char *name) {
    return buildgraph_target_at(graph, core_str_from_cstr(package), core_str_from_cstr(name));
}

size_t buildgraph_kit_label(const buildgraph *graph, uint32_t target, char *out, size_t room) {
    core_buf_t buffer;
    const buildgraph_target *row = &graph->targets[target];
    if (!core_buf_init(&buffer, out, room)) return 0u;
    core_buf_put_str(&buffer, core_str_from_cstr("//"));
    core_buf_put_str(&buffer, buildgraph_text(graph, graph->packages[row->package].path));
    core_buf_put_char(&buffer, ':');
    core_buf_put_str(&buffer, buildgraph_text(graph, row->name));
    return core_buf_overflow(&buffer) ? 0u : core_buf_len(&buffer);
}

bool buildgraph_kit_same_label(const buildgraph *graph, uint32_t target, const char *expected) {
    char bytes[300];
    size_t length = buildgraph_kit_label(graph, target, bytes, sizeof bytes);
    return length > 0u && core_str_eq((core_str_t){bytes, length}, core_str_from_cstr(expected));
}

bool buildgraph_kit_has_label(const buildgraph *graph, const buildgraph_set *set, const char *expected) {
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if (set->has[index] && buildgraph_kit_same_label(graph, index, expected)) return true;
    }
    return false;
}

static void digest_hex(const buildgraph_digest *digest, char out[65]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < BUILDGRAPH_DIGEST_BYTES; index++) {
        out[index * 2u] = digits[(digest->bytes[index] >> 4u) & 0xfu];
        out[index * 2u + 1u] = digits[digest->bytes[index] & 0xfu];
    }
    out[64] = '\0';
}

bool buildgraph_kit_same_digest(const buildgraph_digest *digest, const char *hex) {
    char out[65];
    digest_hex(digest, out);
    return strcmp(out, hex) == 0;
}

bool buildgraph_kit_digest_starts(const buildgraph_digest *digest, const char *prefix) {
    char out[65];
    size_t length = strlen(prefix);
    digest_hex(digest, out);
    return length <= 64u && memcmp(out, prefix, length) == 0;
}

bool buildgraph_kit_zero_digest(const buildgraph_digest *digest) {
    uint8_t zeros[BUILDGRAPH_DIGEST_BYTES] = {0};
    return memcmp(digest->bytes, zeros, sizeof zeros) == 0;
}

bool buildgraph_kit_only_labels(const buildgraph *graph, const buildgraph_set *set, const char *const *labels,
                                uint32_t count) {
    if (set->count != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!buildgraph_kit_has_label(graph, set, labels[index])) return false;
    }
    return true;
}

uint32_t buildgraph_kit_changed_digests(const buildgraph *before, const buildgraph *after, uint32_t *out, uint32_t room) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < after->target_count; index++) {
        const buildgraph_target *row = &after->targets[index];
        core_str_t package = buildgraph_text(after, after->packages[row->package].path);
        core_str_t name = buildgraph_text(after, row->name);
        uint32_t earlier = buildgraph_target_at(before, package, name);
        if (earlier != BUILDGRAPH_NONE &&
            memcmp(before->targets[earlier].digest.bytes, row->digest.bytes, BUILDGRAPH_DIGEST_BYTES) == 0) {
            continue;
        }
        if (out != NULL && count < room) out[count] = index;
        count++;
    }
    return count;
}

static bool digest_changed_at(const buildgraph *before, const buildgraph *after, uint32_t index) {
    const buildgraph_target *row = &after->targets[index];
    core_str_t package = buildgraph_text(after, after->packages[row->package].path);
    core_str_t name = buildgraph_text(after, row->name);
    uint32_t earlier = buildgraph_target_at(before, package, name);
    return earlier == BUILDGRAPH_NONE ||
           memcmp(before->targets[earlier].digest.bytes, row->digest.bytes, BUILDGRAPH_DIGEST_BYTES) != 0;
}

bool buildgraph_kit_same_changed(const buildgraph *before, const buildgraph *after, const char *const *labels,
                                 uint32_t count) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < after->target_count; index++) {
        if (!digest_changed_at(before, after, index)) continue;
        if (seen >= count || !buildgraph_kit_same_label(after, index, labels[seen])) return false;
        seen++;
    }
    return seen == count;
}

void buildgraph_kit_add_package(const buildgraph *graph, const char *package, buildgraph_set *set) {
    buildgraph_add_package(graph, buildgraph_kit_package(graph, package), set);
}

bool buildgraph_kit_owns_only(const buildgraph *graph, uint32_t target, const char *const *paths, uint32_t count) {
    const buildgraph_target *row = &graph->targets[target];
    if (row->own_count != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t file_index = graph->owns[row->first_own + index].file;
        core_str_t path = buildgraph_text(graph, graph->files[file_index].path);
        if (!core_str_eq(path, core_str_from_cstr(paths[index]))) return false;
    }
    return true;
}

bool buildgraph_kit_same_circle(const buildgraph *graph, const char *const *labels, uint32_t count) {
    uint32_t found[16];
    uint32_t length = buildgraph_circle(graph, found, 16u);
    if (length != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!buildgraph_kit_same_label(graph, found[index], labels[index])) return false;
    }
    return true;
}
