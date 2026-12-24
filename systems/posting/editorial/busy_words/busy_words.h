#ifndef SYSTEMS_POSTING_EDITORIAL_BUSY_WORDS_BUSY_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_BUSY_WORDS_BUSY_WORDS_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "systems/posting/shared/posting_content/posting_content.h"

bool busy_words_refuse(core_buf_t *out, const posting_content_busy *busy, const char *kept);

#endif
