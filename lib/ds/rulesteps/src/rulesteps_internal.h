#ifndef LIB_DS_RULESTEPS_SRC_RULESTEPS_INTERNAL_H
#define LIB_DS_RULESTEPS_SRC_RULESTEPS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/rulesteps.h"

typedef enum rulesteps_flag_place {
    RULESTEPS_FLAG_COMPILE_HEAD = 1,
    RULESTEPS_FLAG_COMPILE_OUTPUT,
    RULESTEPS_FLAG_COMPILE_FIRST,
    RULESTEPS_FLAG_COMPILE_GIVEN,
    RULESTEPS_FLAG_COMPILE_MODE,
    RULESTEPS_FLAG_COMPILE_SEALED,
    RULESTEPS_FLAG_COMPILE_SOURCE,
    RULESTEPS_FLAG_PACK_HEAD,
    RULESTEPS_FLAG_LINK_HEAD,
    RULESTEPS_FLAG_LINK_OUTPUT,
    RULESTEPS_FLAG_LINK_MODE,
    RULESTEPS_FLAG_LINK_THREAD,
    RULESTEPS_FLAG_SHELL_HEAD,
    RULESTEPS_FLAG_MAKE_HEAD,
    RULESTEPS_FLAG_MAKE_SYMBOL,
    RULESTEPS_FLAG_MAKE_MAX_BYTES,
    RULESTEPS_FLAG_MAKE_HEADER,
    RULESTEPS_FLAG_MAKE_SOURCE,
    RULESTEPS_FLAG_MAKE_OUT_HEADER,
    RULESTEPS_FLAG_MAKE_OUT_SOURCE,
    RULESTEPS_FLAG_MAKE_NUL
} rulesteps_flag_place;

typedef struct rulesteps_flag_row {
    uint32_t modes;
    uint32_t kinds;
    uint32_t place;
    const char *text;
} rulesteps_flag_row;

typedef struct rulesteps_reach_stamps {
    uint32_t seen;
    uint32_t marked;
} rulesteps_reach_stamps;

extern const char rulesteps_script_link[];
extern const char rulesteps_script_test[];
extern const char rulesteps_script_fuzz[];

__attribute__((warn_unused_result)) uint32_t rulesteps_outside_of(const buildgraph *graph, const buildgraph_use *use);
__attribute__((warn_unused_result)) bool rulesteps_has_setting(const buildgraph *graph, uint32_t target, const char *name);
__attribute__((warn_unused_result)) const buildgraph_setting *rulesteps_find_setting(const buildgraph *graph, uint32_t target, const char *name);
void rulesteps_why_all(rulesteps *steps);

void rulesteps_ensure_stamps(rulesteps_work *work, uint32_t needed);
void rulesteps_next_stamp(rulesteps_work *work);
void rulesteps_walk(const rulesteps *steps, uint32_t start, bool only_exported, rulesteps_work *work);
__attribute__((warn_unused_result)) bool rulesteps_reach(const rulesteps *steps, uint32_t target, uint32_t file, rulesteps_work *work);
__attribute__((warn_unused_result)) bool rulesteps_nodes_have(const rulesteps_work *work, uint32_t wanted);

__attribute__((warn_unused_result)) core_str_t rulesteps_finish_buf(rulesteps_words *words, const core_buf_t *buffer);
__attribute__((warn_unused_result)) core_str_t rulesteps_save_str(rulesteps_words *words, core_str_t text);
__attribute__((warn_unused_result)) core_str_t rulesteps_save_cstr(rulesteps_words *words, const char *text);
__attribute__((warn_unused_result)) core_str_t rulesteps_save_u64(rulesteps_words *words, uint64_t number);
void rulesteps_push_arg(rulesteps_words *words, core_str_t text);
void rulesteps_push_input(rulesteps_words *words, core_str_t text);
void rulesteps_push_output(rulesteps_words *words, core_str_t text);
void rulesteps_put_flags(const rulesteps *steps, rulesteps_words *words, uint32_t place, uint32_t kind);

__attribute__((warn_unused_result)) core_str_t rulesteps_mode_folder(buildgraph_mode mode);
__attribute__((warn_unused_result)) core_str_t rulesteps_target_package(const buildgraph *graph, uint32_t node);
__attribute__((warn_unused_result)) core_str_t rulesteps_target_name(const buildgraph *graph, uint32_t node);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_place(rulesteps_words *words, const rulesteps *steps, uint32_t node, core_str_t leaf);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_made(rulesteps_words *words, const buildgraph *graph, uint32_t node, const char *suffix);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_object(rulesteps_words *words, const rulesteps *steps, uint32_t node, uint32_t file);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_archive(rulesteps_words *words, const rulesteps *steps, uint32_t node);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_header_arg(rulesteps_words *words, const buildgraph *graph, uint32_t node);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_ctest_file(uint32_t file, bool header);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_tools_bin(void);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_bin2c(void);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_needed_check(void);
__attribute__((warn_unused_result)) core_str_t rulesteps_path_mbedtls_include(void);

__attribute__((warn_unused_result)) uint32_t rulesteps_first_object_step(const rulesteps *steps, uint32_t node);
void rulesteps_spell_line(const rulesteps *steps, uint32_t step, rulesteps_work *work, rulesteps_words *words);

#endif
