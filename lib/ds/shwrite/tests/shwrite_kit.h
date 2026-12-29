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
__attribute__((warn_unused_result)) bool shwrite_kit_usual(void);
__attribute__((warn_unused_result)) bool shwrite_kit_set(const char *path, treerows_mode mode, const char *text);
__attribute__((warn_unused_result)) bool shwrite_kit_folder(const char *path);
void shwrite_kit_hide_contents(void);
__attribute__((warn_unused_result)) const treerows_port *shwrite_kit_port(void);
__attribute__((warn_unused_result)) const shwrite_kit_state *shwrite_kit_ask(const char *words, const char *input);
__attribute__((warn_unused_result)) const shwrite_kit_state *shwrite_kit_ask_str(const char *words, core_str_t input);
__attribute__((warn_unused_result)) const shwrite_kit_state *shwrite_kit_store(const char *word, const shwrite_save *save);
__attribute__((warn_unused_result)) const shwrite_change *shwrite_kit_find(const char *path);
__attribute__((warn_unused_result)) bool shwrite_kit_after(const char *path, core_str_t *out, treerows_mode *mode);
__attribute__((warn_unused_result)) shwrite_list *shwrite_kit_list(void);

#endif
