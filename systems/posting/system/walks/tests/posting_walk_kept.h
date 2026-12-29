#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_WALK_KEPT_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_WALK_KEPT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The memory of a story after each of its acts, page by page, so that the next story with the same beginning goes on from there.
   Every byte a story can leave behind belongs to a part; walk_kept_also names one that is not of the kit. */
void walk_kept_also(void *bytes, size_t size);
void walk_kept_add(const char *story, size_t start);
bool walk_kept_back(const char *story, size_t start, size_t *played);
void walk_kept_drop(void);
uint64_t walk_kept_sum(void);

#endif
