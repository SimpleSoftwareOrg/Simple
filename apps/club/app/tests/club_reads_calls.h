#ifndef APPS_CLUB_APP_TESTS_CLUB_READS_CALLS_H
#define APPS_CLUB_APP_TESTS_CLUB_READS_CALLS_H

#include <stdbool.h>

enum { CLUB_READS_ROW_COUNT = 34 };

typedef struct club_reads_row {
    const char *family;
    const char *arguments;
    bool erased;
} club_reads_row;

extern const club_reads_row club_reads_rows[CLUB_READS_ROW_COUNT];

#endif
