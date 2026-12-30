#ifndef LIB_DS_SHREAD_SRC_SHREAD_INTERNAL_H
#define LIB_DS_SHREAD_SRC_SHREAD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shread/shread.h"

enum { SHREAD_FOLDER_SIZE = 4096, SHREAD_DIGITS = 18, SHREAD_FORMAT_SIGN = sizeof "%s" - 1 };

typedef enum shread_found {
    SHREAD_FOUND = 0,
    SHREAD_MISSING,
    SHREAD_NO_FOLDER,
    SHREAD_IS_FOLDER,
    SHREAD_OUTSIDE
} shread_found;

typedef enum shread_letter { SHREAD_NO_LETTER = 0, SHREAD_DIGIT, SHREAD_SMALL, SHREAD_LARGE } shread_letter;

typedef struct shread_word {
    const char *name;
    const char *flags;
    const char *valued;
    bool (*ready)(shread_run *run);
    void (*step)(shread_run *run);
} shread_word;

__attribute__((warn_unused_result)) bool shread_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool shread_begins(core_str_t text, char byte);
__attribute__((warn_unused_result)) core_str_t shread_behind(core_str_t text, size_t bytes);
__attribute__((warn_unused_result)) bool shread_is_before(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) uint8_t shread_byte(core_str_t text, size_t index);
__attribute__((warn_unused_result)) shread_letter shread_letter_of(uint8_t byte);
__attribute__((warn_unused_result)) bool shread_number(core_str_t text, uint64_t *number);

void shread_spend(shread_run *run, size_t bytes);
__attribute__((warn_unused_result)) core_str_t shread_share(shread_run *run, core_str_t text);
void shread_put(shread_run *run, core_str_t text);
void shread_put_word(shread_run *run, const char *text);
void shread_put_number(shread_run *run, uint64_t number, size_t width);
__attribute__((warn_unused_result)) size_t shread_width(uint64_t number);
void shread_say(shread_run *run, const char *before, const char *after, shread_found found);

__attribute__((warn_unused_result)) bool shread_is_option(core_str_t word);
__attribute__((warn_unused_result)) bool shread_options(shread_run *run);
__attribute__((warn_unused_result)) bool shread_operand(const shread_run *run, shread_operands *operands, core_str_t *word);
__attribute__((warn_unused_result)) bool shread_next(shread_run *run, const char *otherwise);

__attribute__((warn_unused_result)) core_str_t shread_path(const shread_spot *spot);
__attribute__((warn_unused_result)) bool shread_add(shread_spot *spot, core_str_t part);
void shread_leave(shread_spot *spot);
__attribute__((warn_unused_result)) bool shread_climb(shread_spot *spot);
__attribute__((warn_unused_result)) bool shread_is_folder(const treerows_row *row);
__attribute__((warn_unused_result)) uint64_t shread_size(const treerows_row *row);
__attribute__((warn_unused_result)) shread_found shread_resolve(const shread_run *run, core_str_t word, bool follow, shread_spot *spot);
__attribute__((warn_unused_result)) shread_found shread_open(shread_run *run);
void shread_advance(shread_run *run, size_t bytes);

void shread_walk_begin(shread_run *run);
__attribute__((warn_unused_result)) bool shread_walk_next(shread_run *run, bool enter);
__attribute__((warn_unused_result)) core_str_t shread_shown(shread_run *run);

__attribute__((warn_unused_result)) bool shread_pattern_ok(core_str_t pattern);
__attribute__((warn_unused_result)) bool shread_match(core_str_t pattern, core_str_t text, bool fold);
__attribute__((warn_unused_result)) core_str_t shread_base(core_str_t name);

__attribute__((warn_unused_result)) bool shread_nl_ready(shread_run *run);
void shread_cat_step(shread_run *run);
void shread_nl_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_head_ready(shread_run *run);
__attribute__((warn_unused_result)) bool shread_tail_ready(shread_run *run);
void shread_ends_step(shread_run *run);
void shread_count_step(shread_run *run);
void shread_list_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_find_ready(shread_run *run);
void shread_find_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_stat_ready(shread_run *run);
void shread_stat_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_base_ready(shread_run *run);
void shread_base_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_folder_ready(shread_run *run);
void shread_folder_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_place_ready(shread_run *run);
void shread_place_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_echo_ready(shread_run *run);
void shread_echo_step(shread_run *run);
__attribute__((warn_unused_result)) bool shread_print_ready(shread_run *run);
void shread_print_step(shread_run *run);
void shread_true_step(shread_run *run);
void shread_false_step(shread_run *run);
void shread_ask_step(shread_run *run);

#endif
