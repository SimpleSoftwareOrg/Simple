#ifndef LIB_DS_SHFIND_TESTS_SHFIND_KIT_H
#define LIB_DS_SHFIND_TESTS_SHFIND_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shfind/shfind.h"

enum { SHFIND_KIT_ROOM = 65536, SHFIND_KIT_WORDS = 64, SHFIND_KIT_WHOLE = 1 << 30 };

typedef struct shfind_kit_row {
    const char *words;
    const char *output;
} shfind_kit_row;

typedef struct shfind_kit_asked {
    const char *words;
    core_str_t input;
    bool has_input;
    size_t budget;
    size_t room;
} shfind_kit_asked;

typedef struct shfind_kit_said {
    shfind_answer answer;
    uint8_t exit_code;
    size_t turns;
    bool over;
    size_t output_length;
    size_t errors_length;
    char output[SHFIND_KIT_ROOM];
    char errors[SHFIND_KIT_ROOM];
} shfind_kit_said;

__attribute__((warn_unused_result)) bool shfind_kit_open(void);
__attribute__((warn_unused_result)) bool shfind_kit_set(const char *path, treerows_mode mode, core_str_t text);
void shfind_kit_hide_contents(void);
__attribute__((warn_unused_result)) const treerows_port *shfind_kit_port(void);
void shfind_kit_split(const char *line, core_str_t *words, shfind_call *call);
void shfind_kit_call(const shfind_call *call, size_t budget, size_t room, shfind_kit_said *said);
void shfind_kit_run(const shfind_kit_asked *asked, shfind_kit_said *said);
void shfind_kit_tree(const char *words, shfind_kit_said *said);
void shfind_kit_pipe(const char *words, core_str_t input, shfind_kit_said *said);

#endif
