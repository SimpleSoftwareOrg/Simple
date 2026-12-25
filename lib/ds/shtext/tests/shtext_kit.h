#ifndef LIB_DS_SHTEXT_TESTS_SHTEXT_KIT_H
#define LIB_DS_SHTEXT_TESTS_SHTEXT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shtext/shtext.h"

enum {
    SHTEXT_KIT_ROOM = 2097152,
    SHTEXT_KIT_WORDS = 64,
    SHTEXT_KIT_FILES = 8
};

typedef struct shtext_kit_asked {
    const char *words;
    core_str_t input;
    size_t budget;
    size_t room;
} shtext_kit_asked;

typedef struct shtext_kit_said {
    shtext_answer answer;
    uint8_t exit_code;
    size_t turns;
    size_t files;
    shtext_counts counts[SHTEXT_KIT_FILES];
    bool over;
    size_t output_length;
    size_t errors_length;
    char output[SHTEXT_KIT_ROOM];
    char errors[SHTEXT_KIT_ROOM];
} shtext_kit_said;

bool shtext_kit_open(void);
bool shtext_kit_set(const char *path, treerows_mode mode, const char *text);
const treerows_port *shtext_kit_port(void);
shtext_memory *shtext_kit_memory(void);
linematch_memory *shtext_kit_matcher(void);
void shtext_kit_call(const shtext_call *call, size_t budget, size_t room, shtext_kit_said *said);
void shtext_kit_run(const shtext_kit_asked *asked, shtext_kit_said *said);

#endif
