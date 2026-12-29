#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_ASK_TESTS_SCREENS_ASK_BENCH_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_ASK_TESTS_SCREENS_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/screens/book/catalog/screens_catalog.h"

enum { BENCH_OWNER = 1, BENCH_STAFF = 2, BENCH_OTHER_OWNER = 3, BENCH_NOBODY = 9 };

typedef struct screens_bench_call {
    uint64_t conn;
    const char *arguments;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
} screens_bench_call;

__attribute__((warn_unused_result)) bool screens_bench_reset(void);
__attribute__((warn_unused_result)) const screenbook_book *screens_bench_book(void);
__attribute__((warn_unused_result)) evtest_rc screens_bench_send(const screens_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc screens_bench_raw(const call_request *call, const void *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) uint32_t screens_bench_outputs(void);
__attribute__((warn_unused_result)) const char *screens_bench_reply(bool *failed);

__attribute__((warn_unused_result)) const char *screens_bench_ask(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) const char *screens_bench_press(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) const char *screens_bench_ask_as(uint32_t person, uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) bool screens_bench_failed(void);
__attribute__((warn_unused_result)) bool screens_bench_done(uint16_t tool, const char *arguments, const char *words);
__attribute__((warn_unused_result)) bool screens_bench_refused(uint16_t tool, const char *arguments, const char *words);
__attribute__((warn_unused_result)) uint32_t screens_bench_current(uint8_t kind, const char *name);
__attribute__((warn_unused_result)) bool screens_bench_says(const char *reply, const char *words);

#endif
