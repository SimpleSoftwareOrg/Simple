#ifndef APPS_CLUB_CLUBD_TESTS_PAGE_KIT_H
#define APPS_CLUB_CLUBD_TESTS_PAGE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/tests/keys_kit.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/fmt/sha256/sha256.h"

enum { PAGE_KIT_REPLY_BYTES = PAGESERVE_TEXT_BYTES + 8192, PAGE_KIT_SETTLE_MS = 200, PAGE_KIT_SYSTEMS = 9 };

typedef struct page_kit_record {
    uint64_t next_seq[PAGE_KIT_SYSTEMS];
    uint8_t log[SHA256_BYTES];
    uint8_t states[SHA256_BYTES];
    uint64_t log_bytes;
    uint32_t state_count;
    uint32_t reserved;
} page_kit_record;

extern const char page_kit_lines[];
extern const char page_kit_first[];
extern char page_kit_reply[PAGE_KIT_REPLY_BYTES];

__attribute__((warn_unused_result)) bool page_kit_start(const char *more);
__attribute__((warn_unused_result)) bool page_kit_start_root(const root_config *root, const char *more);
__attribute__((warn_unused_result)) bool page_kit_start_without_owner(void);
__attribute__((warn_unused_result)) bool page_kit_club(void);
__attribute__((warn_unused_result)) uint32_t page_kit_ask(const char *target, const char *token_name);
__attribute__((warn_unused_result)) uint32_t page_kit_ask_host(const char *target, const char *token_name, const char *host);
__attribute__((warn_unused_result)) bool page_kit_wait(void);
__attribute__((warn_unused_result)) uint16_t page_kit_status(uint32_t client);
__attribute__((warn_unused_result)) uint16_t page_kit_get(const char *target, const char *token_name);
__attribute__((warn_unused_result)) bool page_kit_says(const char *text);
__attribute__((warn_unused_result)) bool page_kit_sent(uint32_t client, const char *text);
__attribute__((warn_unused_result)) uint32_t page_kit_open(void);
__attribute__((warn_unused_result)) uint32_t page_kit_people_known(void);
__attribute__((warn_unused_result)) bool page_kit_stop(page_kit_record *record);

#endif
