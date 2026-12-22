#ifndef LIB_FMT_KEYBOOK_TESTS_KEYBOOK_BENCH_H
#define LIB_FMT_KEYBOOK_TESTS_KEYBOOK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/keybook/keybook.h"

enum { KEYBOOK_BENCH_LONG = KEYBOOK_VALUE_MAX + 1 };

keybook *keybook_bench_book(void);
keybook *keybook_bench_other(void);
uint8_t *keybook_bench_file(void);
keybook_by keybook_bench_by(uint64_t person, uint64_t seconds);
keybook_rc keybook_bench_set(const char *name, const char *value);
keybook_rc keybook_bench_back(const char *name);
keybook_rc keybook_bench_remove(const char *name);
core_str_t keybook_bench_run(char letter, size_t len);
bool keybook_bench_value_is(const char *name, const char *want);
const char *keybook_bench_name(uint32_t index);
bool keybook_bench_traces(const keybook *book, char letter);
bool keybook_bench_blank(const keybook *book);
void keybook_bench_reseal(uint8_t *bytes);
keybook_rc keybook_bench_save(void);

#endif
