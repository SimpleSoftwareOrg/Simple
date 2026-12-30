#ifndef APPS_CLUB_READS_CLUB_READS_BOOK_H
#define APPS_CLUB_READS_CLUB_READS_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/reads/club_reads.h"

typedef struct club_reads_call {
    core_str_t person;
    core_str_t name;
    uint32_t first;
    uint32_t count;
    bool erased;
    bool error;
    bool answered;
    uint8_t reserved[5];
} club_reads_call;

typedef struct club_reads_word {
    core_str_t text;
    bool hidden;
    uint8_t reserved[7];
} club_reads_word;

typedef struct club_reads_book {
    core_str_t rows[CLUB_READS_ROWS];
    club_reads_call calls[CLUB_READS_CALLS];
    club_reads_word words[CLUB_READS_WORDS];
    uint32_t row_count;
    uint32_t call_count;
    uint32_t word_count;
    uint32_t reserved;
} club_reads_book;

__attribute__((warn_unused_result)) bool club_reads_fill(club_reads_book *book, core_str_t text);
__attribute__((warn_unused_result)) const club_reads_call *club_reads_find(const club_reads_book *book, const club_reads_call *wanted);
__attribute__((warn_unused_result)) bool club_reads_has_person(const club_reads_book *book, core_str_t person);
__attribute__((warn_unused_result)) bool club_reads_row_covers(core_str_t before, core_str_t after);

#endif
