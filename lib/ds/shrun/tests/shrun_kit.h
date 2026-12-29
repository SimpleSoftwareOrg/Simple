#ifndef LIB_DS_SHRUN_TESTS_SHRUN_KIT_H
#define LIB_DS_SHRUN_TESTS_SHRUN_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shrun/shrun.h"

enum {
    SHRUN_KIT_ROOM = 131072,
    SHRUN_KIT_TURNS = 4000000
};

typedef struct shrun_kit_said {
    shrun_answer answer;
    uint8_t exit_code;
    size_t turns;
    bool clean;
    bool tree_same;
    bool zero_changes;
    size_t output_length;
    size_t errors_length;
    size_t changes_length;
    size_t change_count;
    char output[SHRUN_KIT_ROOM];
    char errors[SHRUN_KIT_ROOM];
    char changes[SHRUN_KIT_ROOM];
} shrun_kit_said;

__attribute__((warn_unused_result)) bool shrun_kit_open(void);
__attribute__((warn_unused_result)) bool shrun_kit_set(const char *path, treerows_mode mode, const char *text);
__attribute__((warn_unused_result)) bool shrun_kit_set_bytes(const char *path, treerows_mode mode, core_str_t bytes);
__attribute__((warn_unused_result)) const treerows_port *shrun_kit_port(void);
void shrun_kit_use_extras(bool extras);
void shrun_kit_run(const char *line, size_t budget, shrun_kit_said *said);
void shrun_kit_run_with(const char *line, core_str_t input, size_t budget, shrun_kit_said *said);
void shrun_kit_run_line(const shline *line, const core_str_t *input, size_t budget, shrun_kit_said *said);
void shrun_kit_run_custom(const char *line, const shrun_call *spec, size_t budget, shrun_kit_said *said);
__attribute__((warn_unused_result)) const shrun *shrun_kit_last_run(void);
__attribute__((warn_unused_result)) const shrun_word *shrun_words_table(bool extras, size_t *count);

#endif
