#ifndef LIB_DRV_SECRETS_TESTS_SECRETS_FUZZ_BOOK_H
#define LIB_DRV_SECRETS_TESTS_SECRETS_FUZZ_BOOK_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/drv/secrets/secrets.h"

enum { FUZZ_BOOK_RULES = 6 };

void fuzz_book_begin(void);
void fuzz_book_close(void);
__attribute__((warn_unused_result)) bool fuzz_book_covers(core_str_t name);
__attribute__((warn_unused_result)) core_str_t fuzz_book_local(core_str_t name);
__attribute__((warn_unused_result)) core_str_t fuzz_book_for_host(core_str_t name, core_str_t host);
__attribute__((warn_unused_result)) core_str_t fuzz_book_at(core_str_t host, size_t *left);
void fuzz_book_step(secrets *store, const unsigned char *operation);
void fuzz_book_scenario(secrets *store);

#endif
