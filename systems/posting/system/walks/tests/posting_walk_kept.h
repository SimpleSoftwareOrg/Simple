#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_WALK_KEPT_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_WALK_KEPT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void walk_kept_also(void *bytes, size_t size);
void walk_kept_add(const char *story, size_t start);
__attribute__((warn_unused_result)) bool walk_kept_back(const char *story, size_t start, size_t *played);
void walk_kept_drop(void);
__attribute__((warn_unused_result)) uint64_t walk_kept_sum(void);

#endif
