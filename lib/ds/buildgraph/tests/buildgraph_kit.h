#ifndef LIB_DS_BUILDGRAPH_TESTS_BUILDGRAPH_KIT_H
#define LIB_DS_BUILDGRAPH_TESTS_BUILDGRAPH_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/buildgraph/buildgraph.h"

enum { BUILDGRAPH_KIT_FILES = 64, BUILDGRAPH_KIT_STORAGE = 32768 };

typedef struct buildgraph_kit_file {
    core_str_t path;
    core_str_t text;
} buildgraph_kit_file;

typedef struct buildgraph_kit_tree {
    buildgraph_kit_file files[BUILDGRAPH_KIT_FILES];
    buildgraph_entry entries[BUILDGRAPH_KIT_FILES];
    uint32_t count;
    size_t used;
    char storage[BUILDGRAPH_KIT_STORAGE];
} buildgraph_kit_tree;

extern const char buildgraph_kit_load[];

void buildgraph_kit_clear(buildgraph_kit_tree *tree);
void buildgraph_kit_base(buildgraph_kit_tree *tree);
void buildgraph_kit_set(buildgraph_kit_tree *tree, const char *path, const char *text);
__attribute__((warn_unused_result)) bool buildgraph_kit_write(buildgraph_kit_tree *tree, const char *path, core_str_t text);
__attribute__((warn_unused_result)) bool buildgraph_kit_drop(buildgraph_kit_tree *tree, const char *path);
__attribute__((warn_unused_result)) bool buildgraph_kit_read(void *context, core_str_t path, core_str_t *text);
__attribute__((warn_unused_result)) buildgraph_answer buildgraph_kit_make(buildgraph *graph, const buildgraph *old, buildgraph_kit_tree *tree,
                                                                          buildgraph_work *work);
__attribute__((warn_unused_result)) uint32_t buildgraph_kit_package(const buildgraph *graph, const char *package);
__attribute__((warn_unused_result)) uint32_t buildgraph_kit_target(const buildgraph *graph, const char *package, const char *name);
__attribute__((warn_unused_result)) size_t buildgraph_kit_label(const buildgraph *graph, uint32_t target, char *out, size_t room);
__attribute__((warn_unused_result)) bool buildgraph_kit_same_label(const buildgraph *graph, uint32_t target, const char *expected);
__attribute__((warn_unused_result)) bool buildgraph_kit_has_label(const buildgraph *graph, const buildgraph_set *set, const char *expected);
__attribute__((warn_unused_result)) bool buildgraph_kit_same_digest(const buildgraph_digest *digest, const char *hex);
__attribute__((warn_unused_result)) bool buildgraph_kit_digest_starts(const buildgraph_digest *digest, const char *prefix);
__attribute__((warn_unused_result)) bool buildgraph_kit_zero_digest(const buildgraph_digest *digest);
__attribute__((warn_unused_result)) bool buildgraph_kit_only_labels(const buildgraph *graph, const buildgraph_set *set, const char *const *labels,
                                                                    uint32_t count);
__attribute__((warn_unused_result)) uint32_t buildgraph_kit_changed_digests(const buildgraph *before, const buildgraph *after, uint32_t *out, uint32_t room);
__attribute__((warn_unused_result)) bool buildgraph_kit_same_changed(const buildgraph *before, const buildgraph *after, const char *const *labels,
                                                                     uint32_t count);
void buildgraph_kit_add_package(const buildgraph *graph, const char *package, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_kit_owns_only(const buildgraph *graph, uint32_t target, const char *const *paths, uint32_t count);
__attribute__((warn_unused_result)) bool buildgraph_kit_same_circle(const buildgraph *graph, const char *const *labels, uint32_t count);

#endif
