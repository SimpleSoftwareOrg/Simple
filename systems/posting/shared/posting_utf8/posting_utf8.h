#ifndef SYSTEMS_POSTING_SHARED_POSTING_UTF8_POSTING_UTF8_H
#define SYSTEMS_POSTING_SHARED_POSTING_UTF8_POSTING_UTF8_H

#include <stddef.h>

size_t posting_utf8_prefix(const char *bytes, size_t len, size_t limit);

#endif
