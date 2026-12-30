#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_TESTS_MEMBERS_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_TESTS_MEMBERS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"

enum { MEMBERS_BENCH_EMAIL_TEXT = 320 };

typedef struct tally_members_book {
    unsigned char bytes[512];
    uint32_t reserves;
    uint32_t commits;
} tally_members_book;

__attribute__((warn_unused_result)) uint64_t tally_members_conn(void);
__attribute__((warn_unused_result)) bool tally_members_open(void);
__attribute__((warn_unused_result)) evtest_kit *tally_members_kit(void);
__attribute__((warn_unused_result)) const counts_members_book *tally_members_book_state(void);
__attribute__((warn_unused_result)) evtest_rc tally_members_ask(const char *email);
__attribute__((warn_unused_result)) evtest_rc tally_members_ask_bytes(const void *email, uint32_t email_bytes, const char *name);
__attribute__((warn_unused_result)) evtest_rc tally_members_fold_known(uint32_t person, const void *email, uint32_t email_bytes, bool stored);
__attribute__((warn_unused_result)) bool tally_members_admit(const char *email);
__attribute__((warn_unused_result)) bool tally_members_only_known(uint32_t person, const char *email);
__attribute__((warn_unused_result)) bool tally_members_only_refused(const void *email, uint32_t email_bytes, uint8_t reason);
__attribute__((warn_unused_result)) bool tally_members_is_known(uint32_t index, uint64_t conn, uint32_t person, const char *email);
void tally_members_direct(const counts_members_book *book, const void *tail, uint32_t tail_bytes, tally_members_book *out);

#endif
