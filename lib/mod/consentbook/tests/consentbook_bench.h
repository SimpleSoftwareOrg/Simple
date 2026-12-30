#ifndef LIB_MOD_CONSENTBOOK_TESTS_CONSENTBOOK_BENCH_H
#define LIB_MOD_CONSENTBOOK_TESTS_CONSENTBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/consentbook/consentbook.h"
#include "lib/mod/consentbook/consentgiven/consentgiven.h"
#include "lib/rt/evtest/evtest.h"

enum { CONSENTBOOK_BENCH_WANTED = 4096, CONSENTBOOK_BENCH_ANSWERED, CONSENTBOOK_BENCH_REFUSED, CONSENTBOOK_BENCH_SWITCHED,
       CONSENTBOOK_BENCH_FORGOTTEN };

enum { CONSENTBOOK_BENCH_NOTHING = 255, CONSENTBOOK_BENCH_FIRST_TEXT = 0x11, CONSENTBOOK_BENCH_SECOND_TEXT = 0x22 };

enum { CONSENTBOOK_BENCH_LINE_BYTES = 68, CONSENTBOOK_BENCH_SHEET_BYTES = 5 * CONSENTBOOK_BENCH_LINE_BYTES };

typedef struct consentbook_bench_sheet {
    char signs[CONSENTBOOK_BENCH_SHEET_BYTES];
    uint32_t length;
    uint8_t digest[CONSENTBOOK_DIGEST_BYTES];
} consentbook_bench_sheet;

extern const int64_t consentbook_bench_t0;
extern const consentbook_person consentbook_bench_waiter;
extern const consentbook_person consentbook_bench_visitor;
extern const consentbook_lists consentbook_bench_no_lists;

__attribute__((warn_unused_result)) consentbook_settings consentbook_bench_settings(uint8_t word, uint8_t text);
__attribute__((warn_unused_result)) bool consentbook_bench_open(const consentbook_settings *settings);
__attribute__((warn_unused_result)) bool consentbook_bench_restart(const consentbook_settings *settings);
__attribute__((warn_unused_result)) bool consentbook_bench_resume(const consentbook_settings *settings, const consentbook_book *saved);
__attribute__((warn_unused_result)) evtest_kit *consentbook_bench_kit(void);
__attribute__((warn_unused_result)) const consentbook_book *consentbook_bench_book(void);

__attribute__((warn_unused_result)) consentbook_wanted consentbook_bench_asked(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text);
__attribute__((warn_unused_result)) uint8_t consentbook_bench_send(const consentbook_wanted *event, int64_t time_us);
__attribute__((warn_unused_result)) uint8_t consentbook_bench_say(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text);
__attribute__((warn_unused_result)) uint8_t consentbook_bench_word(const consentbook_person *person, uint8_t sort);
__attribute__((warn_unused_result)) uint8_t consentbook_bench_word_with(const consentbook_person *person, uint8_t sort, const consentbook_lists *lists);
__attribute__((warn_unused_result)) uint32_t consentbook_bench_switched(void);
__attribute__((warn_unused_result)) bool consentbook_bench_forget(const consentbook_person *person);

void consentbook_bench_add_line(consentbook_bench_sheet *sheet, const char *language, char digit);
void consentbook_bench_seal(consentbook_bench_sheet *sheet);
__attribute__((warn_unused_result)) core_str_t consentbook_bench_list(const consentbook_bench_sheet *sheet);

#endif
