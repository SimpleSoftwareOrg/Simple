#ifndef LIB_DS_SHFIND_SRC_SHFIND_INTERNAL_H
#define LIB_DS_SHFIND_SRC_SHFIND_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shfind/shfind.h"

enum {
    SHFIND_NUMBERS = 1,
    SHFIND_FOLD = 2,
    SHFIND_WITH = 4,
    SHFIND_WITHOUT = 8,
    SHFIND_COUNTS = 16,
    SHFIND_RECURSIVE = 32,
    SHFIND_FOLLOW = 64,
    SHFIND_EXTENDED = 128,
    SHFIND_FIXED = 256,
    SHFIND_WORD = 512,
    SHFIND_LINE = 1024,
    SHFIND_INVERT = 2048,
    SHFIND_ONLY = 4096,
    SHFIND_NO_NAMES = 8192,
    SHFIND_NAMES = 16384,
    SHFIND_QUIET = 32768,
    SHFIND_SILENT = 65536,
    SHFIND_FILES = 131072,
    SHFIND_ASKS_HELP = 262144
};

static const uint64_t shfind_not_given = UINT64_MAX;

typedef enum shfind_found { SHFIND_FOUND = 0, SHFIND_MISSING, SHFIND_NO_FOLDER, SHFIND_IS_FOLDER, SHFIND_OUTSIDE } shfind_found;

typedef enum shfind_token_kind { SHFIND_END = 0, SHFIND_WORD_GIVEN, SHFIND_FLAG, SHFIND_VALUE, SHFIND_UNKNOWN } shfind_token_kind;

typedef struct shfind_token {
    shfind_token_kind kind;
    char letter;
    core_str_t text;
} shfind_token;

typedef enum shfind_sign_kind {
    SHFIND_SIGN_PLAIN = 0,
    SHFIND_SIGN_SET,
    SHFIND_SIGN_EDGE,
    SHFIND_SIGN_OPEN,
    SHFIND_SIGN_CLOSE,
    SHFIND_SIGN_BAR,
    SHFIND_SIGN_REPEAT,
    SHFIND_SIGN_BRACE
} shfind_sign_kind;

typedef enum shfind_use {
    SHFIND_USES_REST = 1,
    SHFIND_USES_SPACES = 2,
    SHFIND_USES_DIGITS = 4,
    SHFIND_USES_WORDS = 8,
    SHFIND_USES_NAMES = 16
} shfind_use;

typedef struct shfind_sign {
    shfind_sign_kind kind;
    uint32_t uses;
    core_str_t text;
} shfind_sign;

__attribute__((warn_unused_result)) bool shfind_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool shfind_one_of(char byte, const char *signs);
__attribute__((warn_unused_result)) core_str_t shfind_behind(core_str_t text, size_t bytes);
__attribute__((warn_unused_result)) core_str_t shfind_part(core_str_t text, size_t begin, size_t end);
__attribute__((warn_unused_result)) uint8_t shfind_byte(core_str_t text, size_t index);
__attribute__((warn_unused_result)) bool shfind_is_rest(core_str_t text, size_t index);
__attribute__((warn_unused_result)) bool shfind_is_letter(uint8_t byte);
__attribute__((warn_unused_result)) bool shfind_is_digit(uint8_t byte);
__attribute__((warn_unused_result)) bool shfind_number(core_str_t text, uint64_t *number);
__attribute__((warn_unused_result)) bool shfind_is_ascii(core_str_t text);
__attribute__((warn_unused_result)) size_t shfind_sign_length(core_str_t text, size_t place);
__attribute__((warn_unused_result)) bool shfind_is_sound(core_str_t text);

__attribute__((warn_unused_result)) bool shfind_has(const shfind_run *run, uint32_t flags);
void shfind_spend(shfind_run *run, size_t bytes);
void shfind_put(shfind_run *run, core_str_t text);
void shfind_put_word(shfind_run *run, const char *text);
void shfind_put_number(shfind_run *run, uint64_t number);
void shfind_complain(shfind_run *run, shfind_found found);
void shfind_help_step(shfind_run *run);

__attribute__((warn_unused_result)) shfind_token shfind_read(const shfind_run *run, shfind_reader *reader);
__attribute__((warn_unused_result)) bool shfind_read_options(shfind_run *run);

__attribute__((warn_unused_result)) shfind_sign shfind_next_sign(core_str_t text, bool extended, size_t *place);
__attribute__((warn_unused_result)) bool shfind_syntax_ok(core_str_t text, bool extended, bool ripgrep);
void shfind_make_keys(shfind_run *run);
__attribute__((warn_unused_result)) bool shfind_make_pattern(shfind_run *run);
void shfind_choose_probes(shfind_key *key);
__attribute__((warn_unused_result)) bool shfind_scan(const shfind_key *key, bool fold, core_str_t text, size_t *place);
__attribute__((warn_unused_result)) bool shfind_is_clear(const shfind_run *run, core_str_t line);
__attribute__((warn_unused_result)) uint64_t shfind_count_lines(core_str_t text);

__attribute__((warn_unused_result)) bool shfind_glob_ok(const shfind_run *run, core_str_t glob);
__attribute__((warn_unused_result)) bool shfind_glob_match(core_str_t glob, core_str_t text);
__attribute__((warn_unused_result)) bool shfind_glob_match_path(core_str_t glob, core_str_t path);
__attribute__((warn_unused_result)) core_str_t shfind_base(core_str_t path);
__attribute__((warn_unused_result)) bool shfind_type_of(core_str_t name, uint32_t *type);
__attribute__((warn_unused_result)) bool shfind_wanted_named(const shfind_run *run, core_str_t name, bool folder);
__attribute__((warn_unused_result)) bool shfind_wanted_below(const shfind_run *run, core_str_t name, bool folder);

__attribute__((warn_unused_result)) core_str_t shfind_path(const shfind_spot *spot);
void shfind_leave(shfind_spot *spot);
__attribute__((warn_unused_result)) bool shfind_climb(shfind_spot *spot);
__attribute__((warn_unused_result)) bool shfind_add(shfind_spot *spot, core_str_t part);
__attribute__((warn_unused_result)) bool shfind_is_folder(const treerows_row *row);
__attribute__((warn_unused_result)) shfind_found shfind_resolve(const shfind_run *run, core_str_t word, shfind_spot *spot);

void shfind_operand_step(shfind_run *run);
void shfind_walk_step(shfind_run *run);
void shfind_open_row(shfind_run *run, const treerows_row *row, bool explicit_name);
void shfind_open_text(shfind_run *run, core_str_t text, bool explicit_name);
void shfind_go_on(shfind_run *run);
void shfind_walk_begin(shfind_run *run, core_str_t start);
void shfind_check_step(shfind_run *run);
void shfind_close_step(shfind_run *run);

void shfind_search_step(shfind_run *run);
void shfind_behind_step(shfind_run *run);
void shfind_lead_step(shfind_run *run);
void shfind_show_step(shfind_run *run);
void shfind_parts_step(shfind_run *run);
__attribute__((warn_unused_result)) bool shfind_shows_names(const shfind_run *run);

#endif
