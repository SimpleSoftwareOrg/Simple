#ifndef LIB_DRV_VERSTORE_SRC_VERSTORE_PARTS_H
#define LIB_DRV_VERSTORE_SRC_VERSTORE_PARTS_H

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/drv/verstore/verstore.h"

enum { VERSTORE_HEX = 2 * SHA256_BYTES, VERSTORE_HEX_BYTES = VERSTORE_HEX + 1 };

__attribute__((warn_unused_result)) core_str_t verstore_hex(char text[VERSTORE_HEX_BYTES], const uint8_t digest[SHA256_BYTES]);
__attribute__((warn_unused_result)) bool verstore_unhex(uint8_t digest[SHA256_BYTES], core_str_t text);
__attribute__((warn_unused_result)) size_t verstore_line(char line[VERSTORE_LINE_BYTES], uint64_t number, const verstore_note *note, verstore_rc result);
__attribute__((warn_unused_result)) bool verstore_knows(verstore_act act);

__attribute__((warn_unused_result)) verstore_rc verstore_said(ports_kfs_err_t said);
__attribute__((warn_unused_result)) core_str_t verstore_book_name(void);
__attribute__((warn_unused_result)) verstore_rc verstore_book_read(verstore *store);
void verstore_book_write(verstore *store, core_str_t text);
void verstore_book_adopt(verstore *store);
void verstore_book_look(verstore *store);
__attribute__((warn_unused_result)) bool verstore_book_stands(verstore *store);
__attribute__((warn_unused_result)) verstore_rc verstore_book_store(verstore *store, const char *bytes, size_t count);
__attribute__((warn_unused_result)) size_t verstore_book_currents(const verstore_book *book);
__attribute__((warn_unused_result)) const verstore_version *verstore_book_find(const verstore_book *book, const uint8_t digest[SHA256_BYTES]);

void verstore_check(verstore *store, verstore_version *version);

__attribute__((warn_unused_result)) verstore_rc verstore_settle(verstore *store);
__attribute__((warn_unused_result)) verstore_rc verstore_append(verstore *store, const char *line, size_t count);

#endif
