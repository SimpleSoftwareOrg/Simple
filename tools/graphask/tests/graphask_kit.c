#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/graphask/tests/graphask_kit.h"

static int kit_compare(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0u ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? -1 : 1;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

void graphask_kit_clear(graphask_kit_tree *tree) {
    memset(tree, 0, sizeof *tree);
}

void graphask_kit_put(graphask_kit_tree *tree, const char *path, const char *text) {
    core_str_t key = core_str_from_cstr(path);
    core_str_t body = core_str_from_cstr(text);
    uint32_t slot = 0u;
    while (slot < tree->count && kit_compare(core_str_from_cstr(tree->files[slot].path), key) < 0) slot++;
    if (slot < tree->count && strcmp(tree->files[slot].path, path) == 0) {
        tree->files[slot].text = text;
        (void)sha256_of(body.ptr, body.len, tree->entries[slot].content.bytes);
        return;
    }
    if (tree->count >= GRAPHASK_KIT_FILES) return;
    for (uint32_t move = tree->count; move > slot; move--) {
        tree->files[move] = tree->files[move - 1u];
        tree->entries[move] = tree->entries[move - 1u];
    }
    tree->files[slot] = (graphask_kit_file){path, text};
    tree->entries[slot].path = key;
    (void)sha256_of(body.ptr, body.len, tree->entries[slot].content.bytes);
    tree->count++;
}

static void base_first(graphask_kit_tree *tree) {
    graphask_kit_clear(tree);
    graphask_kit_put(tree, "README.md", "words\n");
    graphask_kit_put(tree, "lib/a/README.md", "words of a\n");
    graphask_kit_put(tree, "lib/a/a.h", "int a(void);\n");
    graphask_kit_put(tree, "lib/a/src/a.c", "#include \"lib/a/a.h\"\n");
    graphask_kit_put(tree, "lib/a/tests/a_test.c", "#include \"ctest/ctest.h\"\n#include \"lib/a/a.h\"\n");
    graphask_kit_put(tree, "lib/a/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                     "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"])\n"
                     "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n");
    graphask_kit_put(tree, "lib/a-b/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                     "c_library(name = \"b\", srcs = glob([\"src/*.c\"]), headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                     "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                     "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
}

static void base_second(graphask_kit_tree *tree) {
    graphask_kit_put(tree, "lib/a-b/b.h", "#include \"lib/a/a.h\"\n");
    graphask_kit_put(tree, "lib/a-b/src/b.c", "#include \"../b.h\"\n");
    graphask_kit_put(tree, "lib/a-b/src/more.c", "\n");
    graphask_kit_put(tree, "lib/a-b/tests/b_test.c", "#include \"lib/a-b/b.h\"\n");
    graphask_kit_put(tree, "lib/a-b/tests/b_fuzz.c", "#include \"lib/a-b/b.h\"\n");
    graphask_kit_put(tree, "lib/a/deep/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                     "c_library(name = \"deep\", srcs = [\"deep.c\"], deps = [\"//lib/a-b:b\"])\n"
                     "c_embed(name = \"words\", src = \"words.txt\", symbol = \"words\", max_bytes = 100)\n");
    graphask_kit_put(tree, "lib/a/deep/deep.c", "#include \"lib/a-b/b.h\"\n#include \"lib/a/deep/words.h\"\n");
    graphask_kit_put(tree, "lib/a/deep/words.txt", "ten");
    graphask_kit_put(tree, "lib/a1/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                     "c_binary(name = \"a1\", srcs = [\"main.c\"], deps = [\"//lib/a/deep\"])\n");
    graphask_kit_put(tree, "lib/a1/main.c", "int main(void) { return 0; }\n");
}

void graphask_kit_base(graphask_kit_tree *tree) {
    base_first(tree);
    base_second(tree);
}

static bool kit_read(void *context, core_str_t path, core_str_t *text) {
    const graphask_kit_tree *tree = context;
    for (uint32_t index = 0u; index < tree->count; index++) {
        if (core_str_eq(tree->entries[index].path, path)) {
            *text = core_str_from_cstr(tree->files[index].text);
            return true;
        }
    }
    return false;
}

int graphask_kit_build(graphask_state *state, graphask_kit_tree *tree) {
    buildgraph_source source = {tree->entries, tree->count, {{0}}, tree, kit_read};
    return graphask_build_entries(state, &source);
}

static bool sink_write(void *context, const char *bytes, size_t length) {
    graphask_kit_sink *sink = context;
    core_buf_put(&sink->buffer, bytes, length);
    return !core_buf_overflow(&sink->buffer);
}

void graphask_kit_sink_reset(graphask_kit_sink *sink, graphask_writer *out) {
    (void)core_buf_init(&sink->buffer, sink->bytes, sizeof sink->bytes);
    out->context = sink;
    out->write = sink_write;
}

core_str_t graphask_kit_output(const graphask_kit_sink *sink) {
    return core_buf_str(&sink->buffer);
}

bool graphask_kit_eq(const graphask_kit_sink *sink, const char *expected) {
    return core_str_eq(core_buf_str(&sink->buffer), core_str_from_cstr(expected));
}

static uint64_t kit_temp_seq;

bool graphask_kit_make_temp(char *out, size_t room) {
    const char *base = getenv("TMPDIR");
    core_buf_t buffer;
    if (base == NULL || base[0] == '\0') base = ".";
    for (uint32_t attempt = 0u; attempt < 64u; attempt++) {
        kit_temp_seq++;
        if (!core_buf_init(&buffer, out, room)) return false;
        core_buf_put_str(&buffer, core_str_from_cstr(base));
        if (core_buf_len(&buffer) > 0u && out[core_buf_len(&buffer) - 1u] != '/') core_buf_put_char(&buffer, '/');
        core_buf_put_str(&buffer, core_str_from_cstr("graphask-"));
        core_buf_put_u64(&buffer, (uint64_t)getpid());
        core_buf_put_char(&buffer, '-');
        core_buf_put_u64(&buffer, kit_temp_seq);
        if (!core_buf_overflow(&buffer) && mkdir(out, 0700) == 0) return true;
    }
    return false;
}

static bool join_root(char *out, size_t room, const char *root, const char *rel_path) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, out, room)) return false;
    core_buf_put_str(&buffer, core_str_from_cstr(root));
    core_buf_put_char(&buffer, '/');
    core_buf_put_str(&buffer, core_str_from_cstr(rel_path));
    return !core_buf_overflow(&buffer);
}

static char kit_full_buf[GRAPHASK_KIT_PATH];
static char kit_copy_buf[GRAPHASK_KIT_PATH];

static bool ensure_parents(const char *full_path) {
    size_t len = strlen(full_path);
    if (len >= sizeof kit_copy_buf) return false;
    memcpy(kit_copy_buf, full_path, len + 1u);
    for (size_t index = 1u; index < len; index++) {
        if (kit_copy_buf[index] != '/') continue;
        kit_copy_buf[index] = '\0';
        if (mkdir(kit_copy_buf, 0700) != 0 && errno != EEXIST) return false;
        kit_copy_buf[index] = '/';
    }
    return true;
}

bool graphask_kit_make_dir(const char *root, const char *rel_path) {
    if (!join_root(kit_full_buf, sizeof kit_full_buf, root, rel_path)) return false;
    if (!ensure_parents(kit_full_buf)) return false;
    return mkdir(kit_full_buf, 0700) == 0 || errno == EEXIST;
}

bool graphask_kit_write_bytes(const char *root, const char *rel_path, const char *bytes, size_t length) {
    FILE *handle;
    bool okay;
    if (!join_root(kit_full_buf, sizeof kit_full_buf, root, rel_path) || !ensure_parents(kit_full_buf)) return false;
    handle = fopen(kit_full_buf, "wb");
    if (handle == NULL) return false;
    okay = length == 0u || fwrite(bytes, 1u, length, handle) == length;
    return fclose(handle) == 0 && okay;
}

bool graphask_kit_write_file(const char *root, const char *rel_path, const char *text) {
    return graphask_kit_write_bytes(root, rel_path, text, strlen(text));
}

bool graphask_kit_make_fifo(const char *root, const char *rel_path) {
    if (!join_root(kit_full_buf, sizeof kit_full_buf, root, rel_path) || !ensure_parents(kit_full_buf)) return false;
    return mkfifo(kit_full_buf, 0600) == 0;
}

extern int symlink(const char *target, const char *linkpath);

bool graphask_kit_make_symlink(const char *root, const char *target, const char *rel_path) {
    if (!join_root(kit_full_buf, sizeof kit_full_buf, root, rel_path) || !ensure_parents(kit_full_buf)) return false;
    return symlink(target, kit_full_buf) == 0;
}

void graphask_kit_remove_path(const char *root, const char *rel_path) {
    if (join_root(kit_full_buf, sizeof kit_full_buf, root, rel_path)) (void)unlink(kit_full_buf);
}

static bool is_lower_hex(char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

bool graphask_kit_same_hex64(core_str_t text, bool all_zero) {
    if (text.len != 65u || text.ptr[64] != '\n') return false;
    for (size_t index = 0u; index < 64u; index++) {
        char byte = text.ptr[index];
        if (!is_lower_hex(byte)) return false;
        if (all_zero && byte != '0') return false;
    }
    return true;
}
