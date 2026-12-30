#ifndef LIB_FMT_DESKSITE_TESTS_DESKSITE_FIXTURE_H
#define LIB_FMT_DESKSITE_TESTS_DESKSITE_FIXTURE_H

#include <stddef.h>

#include "lib/fmt/desksite/desksite.h"

enum { DESKSITE_FIXTURE_CAP = DESKSITE_FILE_MAX + 2 };

typedef struct desksite_fixture_t {
    size_t len;
    char bytes[DESKSITE_FIXTURE_CAP];
} desksite_fixture_t;

extern const char desksite_example_text[];
extern const char desksite_plan_text[];

__attribute__((warn_unused_result)) core_str_t desksite_fixture_example(void);
__attribute__((warn_unused_result)) core_str_t desksite_fixture_swap(desksite_fixture_t *room, core_str_t base, const char *from, const char *into);
void desksite_fixture_add(desksite_fixture_t *room, const char *text);
__attribute__((warn_unused_result)) core_str_t desksite_fixture_str(const desksite_fixture_t *room);

#endif
