#ifndef APPS_CLUB_APP_TESTS_CLUB_READS_LOG_H
#define APPS_CLUB_APP_TESTS_CLUB_READS_LOG_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { CLUB_READS_PEOPLE = 5, CLUB_READS_NEVER_WORDS = 5 };

typedef struct club_reads_person {
    const char *name;
    const char *token;
} club_reads_person;

extern const club_reads_person club_reads_people[CLUB_READS_PEOPLE];
extern const char *const club_reads_never_words[CLUB_READS_NEVER_WORDS];

bool club_reads_log_made(void);
core_str_t club_reads_ask(uint32_t person, const char *family, const char *arguments);
void club_reads_put_named(core_buf_t *out, core_str_t text);

#endif
