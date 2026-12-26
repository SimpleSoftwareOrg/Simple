#ifndef LIB_DRV_TREEPUT_TESTS_TREEPUT_REAL_H
#define LIB_DRV_TREEPUT_TESTS_TREEPUT_REAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/treeput/tests/treeput_kit.h"

enum { TREEPUTREAL_NEVER = 1000000 };

typedef struct treeputreal {
    treeput folder;
    uint64_t machine_start;
    int32_t root;
    int32_t slot;
} treeputreal;

extern const treeput_sys treeputstop_sys;

void treeputstop_after(uint32_t calls);
void treeputstop_answer(int error);
bool treeputstop_stopped(void);

bool treeputreal_begin(treeputreal *real);
bool treeputreal_end(treeputreal *real);
treeput_rc treeputreal_to(treeputreal *real, const treeputkit_version *held, const treeputkit_version *wanted);
bool treeputreal_is(const treeputreal *real, const treeputkit_tree *tree);
bool treeputreal_tree_is(const treeputreal *real, const treeputkit_tree *tree);
bool treeputreal_outside_is_untouched(const treeputreal *real);

#endif
