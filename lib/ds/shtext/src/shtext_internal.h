#ifndef LIB_DS_SHTEXT_SRC_SHTEXT_INTERNAL_H
#define LIB_DS_SHTEXT_SRC_SHTEXT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shtext/shtext.h"

enum {
    SHTEXT_DIGITS = 18,
    SHTEXT_TEN = 10,
    SHTEXT_ASCII = 128,
    SHTEXT_COUNT_WIDTH = 7,
    SHTEXT_STEP_PRICE = 16,
    SHTEXT_TR_STEP = 4096,
    SHTEXT_CLASS_OPEN = sizeof "[:" - 1,
    SHTEXT_CLASS_CLOSE = sizeof ":]" - 1
};

enum {
    SHTEXT_PASTE_SERIAL = 1u << 0,
    SHTEXT_SED_QUIET = 1u << 0,
    SHTEXT_SED_EXTENDED = 1u << 1,
    SHTEXT_SED_REGEXP = 1u << 2,
    SHTEXT_SED_INPLACE = 1u << 3,
    SHTEXT_SORT_NUMERIC = 1u << 0,
    SHTEXT_SORT_REVERSE = 1u << 1,
    SHTEXT_SORT_UNIQUE = 1u << 2,
    SHTEXT_SORT_HUMAN = 1u << 3,
    SHTEXT_TR_COMPLEMENT = 1u << 0,
    SHTEXT_TR_DELETE = 1u << 1,
    SHTEXT_TR_SQUEEZE = 1u << 2,
    SHTEXT_UNIQ_COUNT = 1u << 0,
    SHTEXT_UNIQ_REPEATED = 1u << 1,
    SHTEXT_UNIQ_UNIQUE = 1u << 2
};

typedef struct shtext_word {
    const char *name;
    const char *flags;
    const char *valued;
    bool (*take)(shtext_run *run, char letter, core_str_t value);
    bool (*ready)(shtext_run *run);
    void (*step)(shtext_run *run);
} shtext_word;

typedef struct shtext_number {
    int32_t sign;
    core_str_t whole;
    core_str_t part;
    uint8_t unit;
} shtext_number;

typedef struct shtext_slice {
    const char *ptr;
    size_t most;
    size_t place;
} shtext_slice;

typedef struct shtext_regexp {
    char *text;
    size_t length;
    char delim;
    bool fold;
    bool slashed;
} shtext_regexp;

__attribute__((warn_unused_result)) bool shtext_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool shtext_has(const shtext_run *run, uint32_t flag);
__attribute__((warn_unused_result)) bool shtext_is_digit(uint8_t byte);
__attribute__((warn_unused_result)) bool shtext_is_blank(uint8_t byte);
__attribute__((warn_unused_result)) core_str_t shtext_behind(core_str_t text, size_t bytes);
__attribute__((warn_unused_result)) core_str_t shtext_part(core_str_t text, size_t begin, size_t end);
__attribute__((warn_unused_result)) uint8_t shtext_byte(core_str_t text, size_t index);
__attribute__((warn_unused_result)) int32_t shtext_compare_bytes(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool shtext_parse_number(core_str_t text, uint64_t *number);

void shtext_spend(shtext_run *run, size_t bytes);
__attribute__((warn_unused_result)) core_str_t shtext_share(shtext_run *run, core_str_t text);
void shtext_put(shtext_run *run, core_str_t text);
void shtext_put_word(shtext_run *run, const char *text);
void shtext_put_number(shtext_run *run, uint64_t number, size_t width);
__attribute__((warn_unused_result)) size_t shtext_number_width(uint64_t number);

__attribute__((warn_unused_result)) bool shtext_options(shtext_run *run);
void shtext_input_for_none(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_is_plain_files(shtext_run *run);
__attribute__((warn_unused_result)) core_str_t shtext_norm_path(core_str_t place, core_str_t path);
void shtext_open_file(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_line(shtext_run *run, core_str_t *line);
__attribute__((warn_unused_result)) bool shtext_valid_utf8(core_str_t text);

__attribute__((warn_unused_result)) bool shtext_uniq_ready(shtext_run *run);
void shtext_uniq_step(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_tac_ready(shtext_run *run);
void shtext_tac_step(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_rev_ready(shtext_run *run);
void shtext_rev_step(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_paste_take(shtext_run *run, char letter, core_str_t value);
__attribute__((warn_unused_result)) bool shtext_paste_ready(shtext_run *run);
void shtext_paste_step(shtext_run *run);

__attribute__((warn_unused_result)) bool shtext_cut_take(shtext_run *run, char letter, core_str_t value);
__attribute__((warn_unused_result)) bool shtext_cut_ready(shtext_run *run);
void shtext_cut_step(shtext_run *run);

__attribute__((warn_unused_result)) bool shtext_tr_ready(shtext_run *run);
void shtext_tr_step(shtext_run *run);

__attribute__((warn_unused_result)) bool shtext_sort_take(shtext_run *run, char letter, core_str_t value);
__attribute__((warn_unused_result)) bool shtext_sort_ready(shtext_run *run);
void shtext_sort_step(shtext_run *run);
__attribute__((warn_unused_result)) core_str_t shtext_key_slice(core_str_t line, const shtext_key *key, bool has_sign, char sign);
__attribute__((warn_unused_result)) int32_t shtext_compare_key(core_str_t left, core_str_t right, const shtext_key *key);
__attribute__((warn_unused_result)) int32_t shtext_compare_lines(const shtext_run *run, core_str_t left, core_str_t right);

__attribute__((warn_unused_result)) bool shtext_sed_take(shtext_run *run, char letter, core_str_t value);
__attribute__((warn_unused_result)) bool shtext_sed_ready(shtext_run *run);
void shtext_sed_step(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_parse_script(shtext_run *run);
__attribute__((warn_unused_result)) bool shtext_drop_separators(shtext_regexp *regexp);
__attribute__((warn_unused_result)) bool shtext_scan_pattern(core_str_t pattern, bool extended, shtext_pattern *facts);
__attribute__((warn_unused_result)) bool shtext_fits(shtext_run *run, uint32_t pattern_index);
__attribute__((warn_unused_result)) bool shtext_swap(shtext_run *run, shtext_command *command);

#endif
