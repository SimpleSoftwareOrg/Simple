#ifndef APPS_CLUB_CLUBD_TESTS_PAGE_SCREENS_KIT_H
#define APPS_CLUB_CLUBD_TESTS_PAGE_SCREENS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

typedef struct page_screens_look_case {
    const char *address;
    const char *token;
    const char *shown;
    const char *hidden;
} page_screens_look_case;

__attribute__((warn_unused_result)) bool page_screens_start(void);
__attribute__((warn_unused_result)) bool page_screens_call(const char *arguments);
__attribute__((warn_unused_result)) bool page_screens_change(const char *kind, const char *name, const char *document, uint32_t made_from);
__attribute__((warn_unused_result)) bool page_screens_try(const char *kind, const char *name, const char *document);
__attribute__((warn_unused_result)) bool page_screens_try_nights(const char *name, const char *title, const char *need);
__attribute__((warn_unused_result)) bool page_screens_keep(uint32_t number);
__attribute__((warn_unused_result)) bool page_screens_kept_nights(const char *blocks, uint32_t number, uint32_t made_from);
__attribute__((warn_unused_result)) bool page_screens_shows(const char *address, const char *token, const char *words);
__attribute__((warn_unused_result)) bool page_screens_spoil(uint8_t kind, const char *name, const char *word);
void page_screens_all(ctest_t *test, const page_screens_look_case *looks, size_t count);

#endif
