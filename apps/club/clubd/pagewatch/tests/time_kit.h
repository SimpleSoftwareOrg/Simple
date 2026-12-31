#ifndef APPS_CLUB_CLUBD_PAGEWATCH_TESTS_TIME_KIT_H
#define APPS_CLUB_CLUBD_PAGEWATCH_TESTS_TIME_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/tests/till_kit.h"

enum { TIME_KIT_PAGES = 17, TIME_KIT_OWNER = 1, TIME_KIT_WORDS_BYTES = 256, TIME_KIT_SPAN_S = 26 * 3600 };

typedef struct time_kit_page {
    const char *name;
    const char *address;
    bool uses_article;
    bool uses_post;
} time_kit_page;

typedef struct time_kit_state {
    clubd_pagewatch watch;
    int64_t start;
    int64_t now;
    bool failed;
    char first_fail[TIME_KIT_WORDS_BYTES];
} time_kit_state;

extern time_kit_state time_kit;
extern const time_kit_page time_kit_pages[TIME_KIT_PAGES];

__attribute__((warn_unused_result)) bool time_kit_setup(void);
__attribute__((warn_unused_result)) clubd_pagewatch_world time_kit_world(void);
__attribute__((warn_unused_result)) const char *time_kit_address_of(const time_kit_page *page);
__attribute__((warn_unused_result)) bool time_kit_draw(const char *address, char out[PAGE_KIT_REPLY_BYTES]);
__attribute__((warn_unused_result)) int64_t time_kit_next_step(int64_t current);

#endif
