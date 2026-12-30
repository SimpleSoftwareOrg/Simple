#ifndef LIB_DS_SHGIT_TESTS_SHGIT_KIT_H
#define LIB_DS_SHGIT_TESTS_SHGIT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/shgit/shgit.h"

enum {
    SHGIT_KIT_VERSION = 0,
    SHGIT_KIT_WORK = 1,
    SHGIT_KIT_LATEST = 2,
    SHGIT_KIT_ROOM = 65536,
    SHGIT_KIT_WORDS = 64
};

typedef struct shgit_kit_said {
    shgit_answer answer;
    uint8_t exit_code;
    size_t turns;
    bool over;
    size_t change_count;
    size_t output_length;
    size_t errors_length;
    char output[SHGIT_KIT_ROOM];
    char errors[SHGIT_KIT_ROOM];
} shgit_kit_said;

__attribute__((warn_unused_result)) bool shgit_kit_open(void);
__attribute__((warn_unused_result)) bool shgit_kit_clear(void);
__attribute__((warn_unused_result)) bool shgit_kit_set(size_t side, const char *path, treerows_mode mode, core_str_t text);
__attribute__((warn_unused_result)) bool shgit_kit_set_base(size_t side, const treerows_base *base, core_str_t text);
void shgit_kit_hide_latest(bool hide);
void shgit_kit_hide_bytes(size_t side, bool hide);
__attribute__((warn_unused_result)) const treerows_port *shgit_kit_port(size_t side);
__attribute__((warn_unused_result)) shgit_memory *shgit_kit_memory(void);
void shgit_kit_call(const shgit_call *call, size_t budget, size_t room, shgit_kit_said *said);
void shgit_kit_run(const char *words, size_t budget, size_t room, shgit_kit_said *said);
__attribute__((warn_unused_result)) bool shgit_kit_change(size_t index, shgit_change *change);
__attribute__((warn_unused_result)) bool shgit_kit_apply(core_str_t patch);

#endif
