#ifndef LIB_DS_SHWRITE_TESTS_SHWRITE_KIT_H
#define LIB_DS_SHWRITE_TESTS_SHWRITE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shwrite/shwrite.h"

enum { SHWRITE_KIT_WORDS = 64 };

typedef struct shwrite_kit_state {
    shwrite_answer answer;
    bool sound;
    shwrite_said said;
    const shwrite_list *list;
} shwrite_kit_state;

void shwrite_kit_open(void);
bool shwrite_kit_usual(void);
bool shwrite_kit_set(const char *path, treerows_mode mode, const char *text);
bool shwrite_kit_folder(const char *path);
void shwrite_kit_hide_contents(void);
const treerows_port *shwrite_kit_port(void);
const shwrite_kit_state *shwrite_kit_ask(const char *words, const char *input);
const shwrite_kit_state *shwrite_kit_ask_str(const char *words, core_str_t input);
const shwrite_kit_state *shwrite_kit_store(const char *word, const shwrite_save *save);
const shwrite_change *shwrite_kit_find(const char *path);
bool shwrite_kit_after(const char *path, core_str_t *out, treerows_mode *mode);
shwrite_list *shwrite_kit_list(void);

#endif
