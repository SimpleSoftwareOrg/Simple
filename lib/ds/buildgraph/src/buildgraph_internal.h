#ifndef LIB_DS_BUILDGRAPH_SRC_BUILDGRAPH_INTERNAL_H
#define LIB_DS_BUILDGRAPH_SRC_BUILDGRAPH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/buildgraph/buildgraph.h"

enum { BUILDGRAPH_TEXTS_MOST = 100000 };

typedef enum buildgraph_cmp {
    BUILDGRAPH_BEFORE = -1,
    BUILDGRAPH_SAME = 0,
    BUILDGRAPH_BEHIND = 1
} buildgraph_cmp;

typedef struct buildgraph_maker {
    buildgraph *graph;
    const buildgraph *old;
    const buildgraph_source *source;
    buildgraph_work *work;
    buildgraph_answer answer;
    uint32_t text_count;
} buildgraph_maker;

void buildgraph_sum_start(buildgraph_sum *sum);
void buildgraph_sum_bytes(buildgraph_sum *sum, const void *data, size_t length);
void buildgraph_sum_number(buildgraph_sum *sum, uint64_t value);
void buildgraph_sum_text(buildgraph_sum *sum, core_str_t text);
bool buildgraph_sum_end(buildgraph_sum *sum, buildgraph_digest *digest);

buildgraph_cmp buildgraph_compare(core_str_t left, core_str_t right);
buildgraph_cmp buildgraph_label_order(core_str_t left, core_str_t right);
uint32_t buildgraph_put_text(buildgraph_maker *maker, core_str_t text);
bool buildgraph_text_ok(const buildgraph *graph, uint32_t text);
bool buildgraph_is_buck(core_str_t path);
core_str_t buildgraph_folder_of(core_str_t path);
bool buildgraph_bad_name(core_str_t text);

bool buildgraph_refuse(buildgraph_maker *maker, buildgraph_code code, core_str_t path);
bool buildgraph_declare_target(buildgraph_maker *maker, buildgraph_target *target);
bool buildgraph_read_files(buildgraph_maker *maker);
bool buildgraph_read_packages(buildgraph_maker *maker);
bool buildgraph_keep_package(buildgraph_maker *maker, uint32_t old_package, uint32_t new_package);

bool buildgraph_fits(core_str_t pattern, core_str_t name);
bool buildgraph_pattern_bad(const buildgraph *graph, const buildgraph_target *target, const buildgraph_part *part);
uint32_t buildgraph_part_file(const buildgraph *graph, uint32_t target_index, uint32_t part_index);
bool buildgraph_link(buildgraph_maker *maker);
void buildgraph_order(buildgraph_maker *maker, uint32_t *order_count);
bool buildgraph_digests(buildgraph_maker *maker, uint32_t order_count);

#endif
