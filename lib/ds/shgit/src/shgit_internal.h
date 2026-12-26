#ifndef LIB_DS_SHGIT_SRC_SHGIT_INTERNAL_H
#define LIB_DS_SHGIT_SRC_SHGIT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shgit/shgit.h"

typedef struct shgit_say_row {
    const char *word;
    const char *verb;
    uint8_t exit_code;
    const char *text;
} shgit_say_row;

bool shgit_is(core_str_t text, const char *word);
bool shgit_begins(core_str_t text, char byte);
core_str_t shgit_behind(core_str_t text, size_t bytes);
void shgit_spend(shgit_run *run, size_t bytes);
void shgit_put(shgit_run *run, core_str_t text);
void shgit_put_word(shgit_run *run, const char *text);
size_t shgit_digits(uint64_t number);
void shgit_put_number(shgit_run *run, uint64_t number, size_t width);
void shgit_put_repeat(shgit_run *run, char byte, size_t count);

const shgit_say_row *shgit_say_find(core_str_t word, core_str_t verb);
void shgit_say_step(shgit_run *run);

bool shgit_is_buck(core_str_t word);
size_t shgit_skip_head(const shgit_call *call);
bool shgit_parse(shgit_run *run);
const char *shgit_verb_name(const shgit_run *run);
bool shgit_path(const shgit_run *run, core_str_t word, core_str_t *out);
bool shgit_next_operand(const shgit_run *run, size_t *index, core_str_t *out, uint32_t *flags);
bool shgit_wanted(const shgit_run *run, core_str_t path);
void shgit_check_step(shgit_run *run);

core_str_t shgit_shown(shgit_run *run, size_t slot, core_str_t prefix, core_str_t path);
core_str_t shgit_shown_tab(shgit_run *run, size_t slot, core_str_t prefix, core_str_t path);
core_str_t shgit_no_tab(core_str_t name);
size_t shgit_letters(core_str_t text);

bool shgit_walk_next(shgit_run *run, const treerows_port *tree);

void shgit_table_work_step(shgit_run *run);
void shgit_table_base_step(shgit_run *run);
void shgit_sort(shgit_memory *memory);
void shgit_too_many(shgit_run *run);
const shgit_file *shgit_file_at(const shgit_run *run, size_t index);
char shgit_status_letter(const shgit_file *file);

void shgit_print_step(shgit_run *run);

void shgit_stat_count_step(shgit_run *run);
void shgit_stat_print_step(shgit_run *run);
void shgit_widths(shgit_sizes *sizes, size_t longest, size_t binary);

void shgit_list_step(shgit_run *run);

void shgit_back_check(shgit_run *run, core_str_t path);
void shgit_back_count_step(shgit_run *run);

#endif
