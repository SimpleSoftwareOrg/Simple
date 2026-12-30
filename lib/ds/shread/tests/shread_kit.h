#ifndef LIB_DS_SHREAD_TESTS_SHREAD_KIT_H
#define LIB_DS_SHREAD_TESTS_SHREAD_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shread/shread.h"

enum { SHREAD_KIT_ROOM = 65536, SHREAD_KIT_WORDS = 64 };

typedef struct shread_kit_row {
    const char *words;
    const char *output;
} shread_kit_row;

typedef struct shread_kit_asked {
    const char *words;
    core_str_t input;
    bool input_is_file;
    size_t budget;
    size_t room;
} shread_kit_asked;

typedef struct shread_kit_said {
    shread_answer answer;
    uint8_t exit_code;
    size_t turns;
    bool over;
    size_t output_length;
    size_t errors_length;
    char output[SHREAD_KIT_ROOM];
    char errors[SHREAD_KIT_ROOM];
} shread_kit_said;

__attribute__((warn_unused_result)) bool shread_kit_open(void);
__attribute__((warn_unused_result)) bool shread_kit_set(const char *path, treerows_mode mode, const char *text);
void shread_kit_hide_contents(void);
__attribute__((warn_unused_result)) const treerows_port *shread_kit_port(void);
void shread_kit_call(const shread_call *call, size_t budget, size_t room, shread_kit_said *said);
void shread_kit_run(const shread_kit_asked *asked, shread_kit_said *said);

#endif
