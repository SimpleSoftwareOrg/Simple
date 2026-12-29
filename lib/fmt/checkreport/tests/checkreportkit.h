#ifndef LIB_FMT_CHECKREPORT_TESTS_CHECKREPORTKIT_H
#define LIB_FMT_CHECKREPORT_TESTS_CHECKREPORTKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/checkreport/checkreport.h"

enum { CHECKREPORTKIT_ROOM = CHECKREPORT_BYTES + 4096, CHECKREPORTKIT_END_BYTES = 69, CHECKREPORTKIT_INPUT = 0x11 };

typedef struct checkreportkit_text {
    core_buf_t into;
    char bytes[CHECKREPORTKIT_ROOM];
} checkreportkit_text;

void checkreportkit_sample(checkreport *report);
void checkreportkit_hash(uint8_t hash[CHECKREPORT_HASH_BYTES], uint32_t first);
__attribute__((warn_unused_result)) core_str_t checkreportkit_write(checkreportkit_text *text, const checkreport *report);
__attribute__((warn_unused_result)) core_str_t checkreportkit_seal(checkreportkit_text *text, core_str_t body);
__attribute__((warn_unused_result)) core_str_t checkreportkit_body(core_str_t written);
__attribute__((warn_unused_result)) core_str_t checkreportkit_with(checkreportkit_text *text, core_str_t written, const char *old, const char *fresh);
__attribute__((warn_unused_result)) bool checkreportkit_refused(core_str_t text, checkreport_reason reason, uint32_t line);
__attribute__((warn_unused_result)) checkreport_judgement checkreportkit_judge(const checkreport *report);

#endif
