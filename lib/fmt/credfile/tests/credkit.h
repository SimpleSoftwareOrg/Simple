#ifndef LIB_FMT_CREDFILE_TESTS_CREDKIT_H
#define LIB_FMT_CREDFILE_TESTS_CREDKIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/credfile/credfile.h"

enum { CREDKIT_ROOM = CREDFILE_BYTES + 64, CREDKIT_WHY_BYTES = 512 };

typedef struct credkit_refusal {
    const char *text;
    const char *why;
    const char *hidden;
} credkit_refusal;

__attribute__((warn_unused_result)) credfile_rc credkit_load_bytes(const char *bytes, size_t len);
__attribute__((warn_unused_result)) credfile_rc credkit_load(const char *text);
__attribute__((warn_unused_result)) char *credkit_room(void);
__attribute__((warn_unused_result)) const credfile *credkit_file(void);
__attribute__((warn_unused_result)) credfile *credkit_file_to_change(void);
__attribute__((warn_unused_result)) core_buf_t *credkit_why(void);
__attribute__((warn_unused_result)) core_str_t credkit_value(const char *name);
__attribute__((warn_unused_result)) bool credkit_value_is(const char *name, const char *want);
__attribute__((warn_unused_result)) bool credkit_missing(const char *name);
__attribute__((warn_unused_result)) bool credkit_why_is(const char *want);
__attribute__((warn_unused_result)) bool credkit_why_hides(const char *secret);
__attribute__((warn_unused_result)) bool credkit_why_printable(void);
__attribute__((warn_unused_result)) credfile_hosts credkit_hosts(const char *name);
__attribute__((warn_unused_result)) bool credkit_hosts_are(const char *name, const char *joined);
__attribute__((warn_unused_result)) bool credkit_passage_is(uint32_t position, const char *joined);
__attribute__((warn_unused_result)) const char *credkit_refusal_fault(const credkit_refusal *refusal);
__attribute__((warn_unused_result)) size_t credkit_put_keys(char *room, size_t count, const char *line_tail);

#endif
