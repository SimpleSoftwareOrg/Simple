#ifndef SYSTEMS_MONEY_INVOICES_LINES_BOOK_LINES_BOOK_H
#define SYSTEMS_MONEY_INVOICES_LINES_BOOK_LINES_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum { LINES_BOOK_LINES = 2048, LINES_BOOK_SETS = 256 };

typedef struct lines_book_set {
    uint32_t invoice;
    int32_t issued;
    uint32_t first;
    uint16_t count;
    uint8_t parts;
    uint8_t seen;
    char eik[INVOICES_EIK_MAX];
    uint8_t reserved[3];
} lines_book_set;

typedef struct lines_book_line {
    uint32_t invoice;
    uint32_t reserved;
    invoices_line line;
} lines_book_line;

typedef struct lines_book_book {
    lines_book_set sets[LINES_BOOK_SETS];
    lines_book_line lines[LINES_BOOK_LINES];
    uint32_t written;
    uint32_t submitted;
    uint32_t kept;
    uint32_t refused;
} lines_book_book;

typedef struct lines_book_state {
    lines_book_book book;
} lines_book_state;

_Static_assert(sizeof(lines_book_set) == 32, "a set of lines is 32 bytes");
_Static_assert(sizeof(lines_book_line) == 104, "a kept line is 104 bytes");
_Static_assert(sizeof(lines_book_book) == 221200, "the lines book is 221,200 bytes");

extern const ev_module lines_book_module;

__attribute__((warn_unused_result)) const lines_book_set *lines_book_find(const lines_book_book *book, uint32_t invoice);
__attribute__((warn_unused_result)) bool lines_book_kept(const lines_book_book *book, const lines_book_set *set);
__attribute__((warn_unused_result)) const invoices_line *lines_book_line_at(const lines_book_book *book, const lines_book_set *set, uint32_t index);

#endif
