#ifndef LIB_DS_GUARDFILES_SRC_GUARDFILES_INTERNAL_H
#define LIB_DS_GUARDFILES_SRC_GUARDFILES_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"

typedef enum {
    GUARDFILES_LINES_OPEN = 0,
    GUARDFILES_LINES_SHUT,
    GUARDFILES_NUMBERS_MAX,
    GUARDFILES_NUMBERS_MIN,
    GUARDFILES_TOML_LISTS,
    GUARDFILES_JUDGE_ITSELF,
    GUARDFILES_SEALED,
    GUARDFILES_WATCHED,
    GUARDFILES_WAYS
} guardfiles_way;

typedef enum { GUARDFILES_NO_DIRECTION = 0, GUARDFILES_OPEN, GUARDFILES_SHUT, GUARDFILES_FREE } guardfiles_direction;

typedef enum { GUARDFILES_KEY = 0, GUARDFILES_ENTRY, GUARDFILES_VALUE } guardfiles_kind;

typedef struct guardfiles_item {
    const guardfiles_side *side;
    const guardfiles_row *row;
} guardfiles_item;

__attribute__((warn_unused_result)) bool guardfiles_is_text(const char *bytes, uint32_t size);
__attribute__((warn_unused_result)) bool guardfiles_next_line(const char *bytes, uint32_t size, uint32_t *place, guardfiles_row *line);
__attribute__((warn_unused_result)) core_str_t guardfiles_text_of(guardfiles_item item);
__attribute__((warn_unused_result)) int32_t guardfiles_text_order(core_str_t left, core_str_t right);
void guardfiles_push(guardfiles_side *side, guardfiles_row row);

__attribute__((warn_unused_result)) bool guardfiles_read_list(guardfiles_space *space, const guardfiles_file *list);
__attribute__((warn_unused_result)) uint32_t guardfiles_times_in(core_str_t words, core_str_t wanted);
__attribute__((warn_unused_result)) bool guardfiles_covers(core_str_t rule_path, core_str_t path);
__attribute__((warn_unused_result)) bool guardfiles_clean_path(core_str_t path);

__attribute__((warn_unused_result)) bool guardfiles_next_word(core_str_t *rest, core_str_t *word);
__attribute__((warn_unused_result)) bool guardfiles_blank(char byte);
__attribute__((warn_unused_result)) bool guardfiles_digit(char byte);
__attribute__((warn_unused_result)) bool guardfiles_bare(char byte);
__attribute__((warn_unused_result)) bool guardfiles_known_keys(core_str_t keys);
__attribute__((warn_unused_result)) guardfiles_direction guardfiles_direction_of(core_str_t keys, core_str_t table, core_str_t key);

void guardfiles_read_lines(guardfiles_side *side, const guardfiles_rule *rule);
__attribute__((warn_unused_result)) int32_t guardfiles_line_order(const guardfiles_rule *rule, guardfiles_item left, guardfiles_item right);
__attribute__((warn_unused_result)) int32_t guardfiles_line_number_order(const guardfiles_rule *rule, guardfiles_item left, guardfiles_item right);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_new_line(const guardfiles_rule *rule, guardfiles_item item);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_line_pair(const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after);

void guardfiles_read_numbers(guardfiles_side *side);
__attribute__((warn_unused_result)) int32_t guardfiles_name_order(guardfiles_item left, guardfiles_item right);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_number_pair(const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after);

void guardfiles_read_toml(guardfiles_side *side);
__attribute__((warn_unused_result)) int32_t guardfiles_toml_order(guardfiles_item left, guardfiles_item right);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_toml_single(const guardfiles_rule *rule, guardfiles_item item, bool added);

__attribute__((warn_unused_result)) guardfiles_answer guardfiles_compare(guardfiles_space *space, const guardfiles_rule *rule);

#endif
