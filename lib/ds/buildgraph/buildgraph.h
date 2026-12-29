#ifndef LIB_DS_BUILDGRAPH_BUILDGRAPH_H
#define LIB_DS_BUILDGRAPH_BUILDGRAPH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/buckread/buckread.h"
#include "lib/fmt/includes/includes.h"

enum {
    BUILDGRAPH_FORM = 1,
    BUILDGRAPH_DIGEST_BYTES = 32,
    BUILDGRAPH_PATH_MOST = 255,
    BUILDGRAPH_MODES = 3,
    BUILDGRAPH_SUM_BYTES = 65536
};

enum {
    BUILDGRAPH_PACKAGES = 2048,
    BUILDGRAPH_TARGETS = 16384,
    BUILDGRAPH_FILES = 32768,
    BUILDGRAPH_PARTS = 32768,
    BUILDGRAPH_USES = 49152,
    BUILDGRAPH_SETTINGS = 8192,
    BUILDGRAPH_OWNS = 32768,
    BUILDGRAPH_INCLUDES = 114688,
    BUILDGRAPH_TEXT_BYTES = 2097152,
    BUILDGRAPH_BUCKETS = 131072,
    BUILDGRAPH_ITEMS = 16384,
    BUILDGRAPH_ARGUMENTS = 4096,
    BUILDGRAPH_NAMES = 64
};

static const uint32_t BUILDGRAPH_NONE = UINT32_MAX;

typedef enum buildgraph_mode {
    BUILDGRAPH_RELEASE = 1,
    BUILDGRAPH_SANITIZER = 2,
    BUILDGRAPH_FUZZ = 4
} buildgraph_mode;

typedef enum buildgraph_unsure {
    BUILDGRAPH_SURE = 0,
    BUILDGRAPH_UNSAFE_FILE = 1,
    BUILDGRAPH_NAME_MISSING = 2,
    BUILDGRAPH_IN_CIRCLE = 4,
    BUILDGRAPH_UNSURE_BELOW = 8
} buildgraph_unsure;

typedef struct buildgraph_digest {
    uint8_t bytes[BUILDGRAPH_DIGEST_BYTES];
} buildgraph_digest;

typedef struct buildgraph_package {
    uint32_t path;
    uint32_t first_target;
    uint32_t target_count;
} buildgraph_package;

typedef struct buildgraph_target {
    buildgraph_digest declared;
    buildgraph_digest digest;
    uint32_t name;
    uint32_t package;
    uint32_t kind;
    uint32_t unsure;
    uint32_t first_part;
    uint32_t part_count;
    uint32_t first_use;
    uint32_t use_count;
    uint32_t first_setting;
    uint32_t setting_count;
    uint32_t first_own;
    uint32_t own_count;
    uint32_t first_user;
    uint32_t user_count;
} buildgraph_target;

typedef struct buildgraph_part {
    uint32_t text;
    uint32_t glob;
    uint32_t sort;
    uint32_t field;
} buildgraph_part;

typedef struct buildgraph_use {
    uint32_t cell;
    uint32_t package;
    uint32_t name;
    uint32_t exported;
    uint32_t target;
} buildgraph_use;

typedef struct buildgraph_setting {
    uint64_t number;
    uint32_t name;
    uint32_t text;
    uint32_t sort;
    uint32_t zero;
} buildgraph_setting;

typedef struct buildgraph_own {
    uint32_t file;
    uint32_t field;
} buildgraph_own;

typedef struct buildgraph_file {
    buildgraph_digest content;
    uint32_t path;
    uint32_t package;
    uint32_t first_include;
    uint32_t include_count;
    uint32_t unsafe;
} buildgraph_file;

typedef struct buildgraph_include {
    uint32_t name;
    uint32_t kind;
    uint32_t file;
} buildgraph_include;

typedef struct buildgraph {
    uint32_t form;
    uint32_t package_count;
    uint32_t target_count;
    uint32_t file_count;
    uint32_t part_count;
    uint32_t use_count;
    uint32_t user_count;
    uint32_t setting_count;
    uint32_t own_count;
    uint32_t include_count;
    uint32_t text_bytes;
    uint32_t zero;
    buildgraph_digest rules;
    buildgraph_setting settings[BUILDGRAPH_SETTINGS];
    buildgraph_package packages[BUILDGRAPH_PACKAGES];
    buildgraph_target targets[BUILDGRAPH_TARGETS];
    buildgraph_file files[BUILDGRAPH_FILES];
    buildgraph_part parts[BUILDGRAPH_PARTS];
    buildgraph_use uses[BUILDGRAPH_USES];
    uint32_t users[BUILDGRAPH_USES];
    buildgraph_own owns[BUILDGRAPH_OWNS];
    buildgraph_include includes[BUILDGRAPH_INCLUDES];
    char texts[BUILDGRAPH_TEXT_BYTES];
} buildgraph;

_Static_assert(sizeof(buildgraph_target) == 120 && sizeof(buildgraph_file) == 52, "no hidden bytes in the rows");
_Static_assert(sizeof(buildgraph) < 10000000, "the table stays below 10 MB");

typedef struct buildgraph_entry {
    core_str_t path;
    buildgraph_digest content;
} buildgraph_entry;

typedef struct buildgraph_source {
    const buildgraph_entry *files;
    uint32_t file_count;
    buildgraph_digest rules;
    void *context;
    bool (*read)(void *context, core_str_t path, core_str_t *text);
} buildgraph_source;

typedef struct buildgraph_sum {
    size_t length;
    bool failed;
    uint8_t bytes[BUILDGRAPH_SUM_BYTES];
} buildgraph_sum;

typedef struct buildgraph_work {
    uint32_t buckets[BUILDGRAPH_BUCKETS];
    uint32_t owner[BUILDGRAPH_FILES];
    uint32_t seen[BUILDGRAPH_FILES];
    uint32_t line[BUILDGRAPH_FILES];
    uint32_t waits[BUILDGRAPH_TARGETS];
    uint32_t order[BUILDGRAPH_TARGETS];
    uint32_t stamp[BUILDGRAPH_TARGETS];
    buildgraph_digest rows[BUILDGRAPH_FILES];
    buckread_target targets[BUCKREAD_TARGETS];
    buckread_argument arguments[BUILDGRAPH_ARGUMENTS];
    buckread_item items[BUILDGRAPH_ITEMS];
    buckread_named names[BUILDGRAPH_NAMES];
    includes_row includes[INCLUDES_ROWS];
    buildgraph_sum sum;
} buildgraph_work;

typedef enum buildgraph_code {
    BUILDGRAPH_MADE = 0,
    BUILDGRAPH_NOT_SORTED,
    BUILDGRAPH_GONE,
    BUILDGRAPH_BAD_PACKAGE,
    BUILDGRAPH_FULL,
    BUILDGRAPH_NO_HASH
} buildgraph_code;

typedef struct buildgraph_answer {
    core_str_t path;
    buckread_answer said;
    uint32_t read;
    buildgraph_code code;
} buildgraph_answer;

typedef enum buildgraph_wrong {
    BUILDGRAPH_NO_TARGET = 1,
    BUILDGRAPH_NO_FILE,
    BUILDGRAPH_BAD_GLOB
} buildgraph_wrong;

typedef struct buildgraph_fault {
    uint32_t target;
    uint32_t row;
    buildgraph_wrong wrong;
} buildgraph_fault;

typedef struct buildgraph_set {
    uint32_t count;
    uint32_t line[BUILDGRAPH_TARGETS];
    bool has[BUILDGRAPH_TARGETS];
    bool files[BUILDGRAPH_FILES];
} buildgraph_set;

typedef struct buildgraph_list {
    core_buf_t *names;
    core_buf_t *outside;
    buildgraph_digest digest;
    uint32_t name_count;
    uint32_t outside_count;
    uint32_t pairs[BUILDGRAPH_MODES];
} buildgraph_list;

__attribute__((warn_unused_result)) buildgraph_answer buildgraph_make(buildgraph *graph, const buildgraph *old, const buildgraph_source *source,
                                                                      buildgraph_work *work);
__attribute__((warn_unused_result)) bool buildgraph_sound(const buildgraph *graph);
__attribute__((warn_unused_result)) core_str_t buildgraph_text(const buildgraph *graph, uint32_t text);
__attribute__((warn_unused_result)) uint32_t buildgraph_file_at(const buildgraph *graph, core_str_t path);
__attribute__((warn_unused_result)) uint32_t buildgraph_package_at(const buildgraph *graph, core_str_t path);
__attribute__((warn_unused_result)) uint32_t buildgraph_package_of(const buildgraph *graph, core_str_t path);
__attribute__((warn_unused_result)) uint32_t buildgraph_target_at(const buildgraph *graph, core_str_t package, core_str_t name);
__attribute__((warn_unused_result)) uint32_t buildgraph_faults(const buildgraph *graph, buildgraph_fault *faults, uint32_t room);
__attribute__((warn_unused_result)) uint32_t buildgraph_circle(const buildgraph *graph, uint32_t *targets, uint32_t room);
void buildgraph_start(buildgraph_set *set);
void buildgraph_add(buildgraph_set *set, uint32_t target);
void buildgraph_add_package(const buildgraph *graph, uint32_t package, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_add_touched(const buildgraph *graph, core_str_t path, buildgraph_set *set);
void buildgraph_add_parents(const buildgraph *graph, buildgraph_set *set);
void buildgraph_add_users(const buildgraph *graph, buildgraph_set *set);
void buildgraph_add_needs(const buildgraph *graph, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_required(const buildgraph *graph, const buildgraph_set *set, buildgraph_list *list);

#endif
