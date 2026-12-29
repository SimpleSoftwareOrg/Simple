#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_TESTS_ICASH_LINES_DOC_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_TESTS_ICASH_LINES_DOC_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_lines/icash_lines.h"

typedef struct doc_line {
    const char *status;
    const char *inventory;
    const char *quantity;
    const char *price;
} doc_line;

typedef struct doc_receipt {
    const char *operation;
    const char *status;
    const char *type;
    const char *complete;
    const char *cash_register;
    const char *price;
    const char *extra;
} doc_receipt;

void doc_begin(void);
void doc_put(const char *text);
void doc_put_line(const doc_line *line, bool first);
void doc_put_lines(const doc_line *line, uint32_t count);
__attribute__((warn_unused_result)) doc_line doc_plain_line(void);
__attribute__((warn_unused_result)) doc_receipt doc_plain_receipt(void);
void doc_receipt_open(const doc_receipt *receipt);
void doc_receipt_close(void);
void doc_whole(const doc_receipt *receipt, const doc_line *lines, uint32_t count);
__attribute__((warn_unused_result)) const unsigned char *doc_body(void);
__attribute__((warn_unused_result)) uint32_t doc_bytes(void);
void doc_pad_to(uint32_t bytes);
__attribute__((warn_unused_result)) icash_lines_rc doc_parse(icash_lines_receipt *receipt);
__attribute__((warn_unused_result)) bool doc_all_zero(const icash_lines_receipt *receipt);

#endif
