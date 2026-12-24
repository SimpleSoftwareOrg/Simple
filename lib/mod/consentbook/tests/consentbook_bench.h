#ifndef LIB_MOD_CONSENTBOOK_TESTS_CONSENTBOOK_BENCH_H
#define LIB_MOD_CONSENTBOOK_TESTS_CONSENTBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/consentbook/consentbook.h"
#include "lib/mod/consentbook/consentgiven/consentgiven.h"
#include "lib/rt/evtest/evtest.h"

enum { CONSENTBOOK_BENCH_WANTED = 4096, CONSENTBOOK_BENCH_ANSWERED, CONSENTBOOK_BENCH_REFUSED, CONSENTBOOK_BENCH_SWITCHED };

enum { CONSENTBOOK_BENCH_NOTHING = 255, CONSENTBOOK_BENCH_FIRST_TEXT = 0x11, CONSENTBOOK_BENCH_SECOND_TEXT = 0x22 };

extern const int64_t consentbook_bench_t0;
extern const consentbook_person consentbook_bench_waiter;
extern const consentbook_person consentbook_bench_visitor;

consentbook_settings consentbook_bench_settings(uint8_t word, uint8_t text);
bool consentbook_bench_open(const consentbook_settings *settings);
bool consentbook_bench_restart(const consentbook_settings *settings);
evtest_kit *consentbook_bench_kit(void);
const consentbook_book *consentbook_bench_book(void);

consentbook_wanted consentbook_bench_asked(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text);
uint8_t consentbook_bench_send(const consentbook_wanted *event, int64_t time_us);
uint8_t consentbook_bench_say(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text);
uint8_t consentbook_bench_word(const consentbook_person *person, uint8_t sort);
uint32_t consentbook_bench_switched(void);

#endif
