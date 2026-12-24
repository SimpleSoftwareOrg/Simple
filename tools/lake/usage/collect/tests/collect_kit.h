#ifndef TOOLS_LAKE_USAGE_COLLECT_TESTS_COLLECT_KIT_H
#define TOOLS_LAKE_USAGE_COLLECT_TESTS_COLLECT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/lake/usage/collect/usage_collect.h"

enum { COLLECT_KIT_WINDOW_BYTES = 700, COLLECT_KIT_BLOCK_BYTES = 160, COLLECT_KIT_IDS = 700 };

bool collect_kit_start(void);
simfs_t *collect_kit_state(void);
usage_collect *collect_kit_now(void);

void collect_kit_file(const char *path, const char *text);
void collect_kit_answer(const char *path, const char *answer_id, uint64_t output);
void collect_kit_kind(const char *path, const char *word, const char *names);
void collect_kit_refusal(const char *path);
void collect_kit_text(const char *path, const char *text);
void collect_kit_long_line(const char *path, size_t bytes);
void collect_kit_growth(const char *path, uint64_t bytes);
void collect_kit_new_inode(const char *path);
void collect_kit_list_only(uint32_t files);
uint32_t collect_kit_opens(void);

usage_collect_rc collect_kit_run(void);
const char *collect_kit_table(const char *name);
bool collect_kit_put_table(const char *name, const char *text);
void collect_kit_drop_table(const char *name);
uint32_t collect_kit_rows(const char *name);
const char *collect_kit_row(const char *answer_id, uint64_t output);

#endif
