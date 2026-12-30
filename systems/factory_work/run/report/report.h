#ifndef SYSTEMS_FACTORY_WORK_RUN_REPORT_REPORT_H
#define SYSTEMS_FACTORY_WORK_RUN_REPORT_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jpull/jpull.h"

enum { REPORT_CHECKS = 8, REPORT_COMMAND = 62, REPORT_BYTES_MAX = 16384, REPORT_DEPTH = 4, REPORT_LINE = 96 };

enum { REPORT_DONE_ITEMS = 20, REPORT_ITEM = 100, REPORT_NOTE = 800, REPORT_DONE_BYTES = 5600, REPORT_DONE_LINE = 960 };

enum { REPORT_PASSED = 1, REPORT_FAILED = 2, REPORT_OTHER = 3 };

enum { REPORT_NOT_CHECKED = 0, REPORT_MET = 1, REPORT_NOT_MET = 2 };

typedef struct report_check {
    uint8_t result;
    uint8_t len;
    char command[REPORT_COMMAND];
} report_check;

_Static_assert(sizeof(report_check) == 64, "report check layout");

typedef struct report {
    uint32_t checks;
    uint32_t passed;
    uint32_t failed;
    uint32_t questions;
    uint32_t met;
    uint32_t not_met;
    uint32_t not_checked;
    uint32_t reserved;
    report_check rows[REPORT_CHECKS];
    uint32_t done_all;
    uint32_t done_shown;
    uint32_t done_bytes;
    uint32_t done_notes;
    char done[REPORT_DONE_BYTES];
} report;

_Static_assert(sizeof(report) == 6160, "report layout");

typedef struct report_reader {
    jpull_t parser;
    uint32_t depth;
    uint32_t field;
    uint32_t item;
    uint32_t answer;
    report_check current;
    uint32_t item_bytes;
    uint32_t note_bytes;
    char done_item[REPORT_ITEM];
    char done_note[REPORT_NOTE];
    char done_line[REPORT_DONE_LINE];
    char scratch[REPORT_BYTES_MAX];
} report_reader;

__attribute__((warn_unused_result)) bool report_read(report_reader *reader, const unsigned char *bytes, size_t len, report *into);
__attribute__((warn_unused_result)) size_t report_line(const report *from, char *text, size_t cap);

#endif
