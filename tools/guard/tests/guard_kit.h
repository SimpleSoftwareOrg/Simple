#ifndef TOOLS_GUARD_TESTS_GUARD_KIT_H
#define TOOLS_GUARD_TESTS_GUARD_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/guard/guard.h"

extern const char guard_kit_list[];

typedef enum guard_kit_side { GUARD_KIT_OLD = 0, GUARD_KIT_NEW, GUARD_KIT_SIDES } guard_kit_side;

typedef struct guard_kit_edit {
    const char *path;
    const char *text;
    const char *from;
    const char *into;
} guard_kit_edit;

bool guard_kit_begin(const char *list);
const char *guard_kit_place(guard_kit_side side, const char *path);
bool guard_kit_put(guard_kit_side side, const char *path, const char *text);
bool guard_kit_both(const char *path, const char *before, const char *after);
int32_t guard_kit_words(int32_t count, char *const *words);
int32_t guard_kit_run(const char *paths);
int32_t guard_kit_edited(const guard_kit_edit *edit);
void guard_kit_deaf(bool deaf);
guard_work *guard_kit_work(void);
const char *guard_kit_named(const char *list, const char *ending);
bool guard_kit_out(const char *text);
bool guard_kit_err(const char *text);

#endif
