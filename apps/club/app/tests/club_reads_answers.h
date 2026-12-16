#ifndef APPS_CLUB_APP_TESTS_CLUB_READS_ANSWERS_H
#define APPS_CLUB_APP_TESTS_CLUB_READS_ANSWERS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

enum { CLUB_READS_FILES = 7, CLUB_READS_FILE_BYTES = 65536 };

extern const char *const club_reads_files[CLUB_READS_FILES];

bool club_reads_write(uint32_t file, core_buf_t *out);
bool club_reads_asked(const char *family, const char *action);

#endif
